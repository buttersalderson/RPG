/*
    OverworldScene.cpp
    Implements updated Nepal-inspired overworld flow, curated NPCs,
    atmospheric cloud animation and better map dressing.

    Placement fix notes:
    - All SpritePlacement pixelOffset values are now calibrated per sprite category:
        Buildings  : large negative Y to anchor base at ground level, negative X to center
        Tall props : moderate negative Y (trees, poles, stupa, cave)
        Short props: small negative Y (rocks, bushes, flowers, well, signpost)
    - Tile positions are spread across the full map width/depth to avoid clustering
    - sizeTiles matches the visual bounding box, not an inflated guess
    - Cloud scroll rates per row are now distinct primes so layers never sync
*/

#include "OverworldScene.h"
#include "BossCatalog.h"
#include "GameState.h"

#include <QDebug>
#include <QDir>
#include <QFont>
#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPen>
#include <QQueue>
#include <QRadialGradient>
#include <QSet>
#include <QtMath>
#include <QtGlobal>

#include <algorithm>

namespace
{
const QString TempleOfferingQuestId = QStringLiteral("area1_temple_offering");
const QString TempleOfferingItem = QStringLiteral("Recovered Temple Offering");
const QString TempleRewardItem = QStringLiteral("Ganesh's Protective Thread");

QStringList prepended(const QStringList &prefix, const QStringList &body)
{
    QStringList lines = prefix;
    lines << body;
    return lines;
}

bool isFlatWhiteBackgroundPixel(const QColor &c)
{
    if (c.alpha() == 0) return false;
    const int maxChannel = qMax(c.red(), qMax(c.green(), c.blue()));
    const int minChannel = qMin(c.red(), qMin(c.green(), c.blue()));
    return c.red() >= 225 && c.green() >= 225 && c.blue() >= 225 && (maxChannel - minChannel) <= 35;
}

bool imageLooksLikeWhiteBackground(const QImage &image)
{
    if (image.isNull()) return false;
    const QVector<QPoint> samples{
        QPoint(0, 0), QPoint(image.width() - 1, 0),
        QPoint(0, image.height() - 1), QPoint(image.width() - 1, image.height() - 1),
        QPoint(image.width() / 2, 0), QPoint(image.width() / 2, image.height() - 1)
    };

    int whiteSamples = 0;
    for (const QPoint &p : samples) {
        if (isFlatWhiteBackgroundPixel(QColor::fromRgba(image.pixel(p.x(), p.y())))) {
            ++whiteSamples;
        }
    }
    return whiteSamples >= 2;
}

QPixmap removeWhiteBackgroundIfNeeded(const QPixmap &pixmap)
{
    if (pixmap.isNull()) return pixmap;
    QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
    if (!imageLooksLikeWhiteBackground(image)) return pixmap;

    for (int y = 0; y < image.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const QColor c = QColor::fromRgba(line[x]);
            if (isFlatWhiteBackgroundPixel(c)) {
                line[x] = qRgba(c.red(), c.green(), c.blue(), 0);
            }
        }
    }
    return QPixmap::fromImage(image);
}

QPixmap trimTransparentBorder(const QPixmap &pixmap)
{
    if (pixmap.isNull()) return pixmap;
    const QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
    int left = image.width();
    int right = -1;
    int top = image.height();
    int bottom = -1;

    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(image.pixel(x, y)) > 10) {
                left = qMin(left, x);
                right = qMax(right, x);
                top = qMin(top, y);
                bottom = qMax(bottom, y);
            }
        }
    }

    if (right < left || bottom < top) return pixmap;
    return QPixmap::fromImage(image.copy(QRect(QPoint(left, top), QPoint(right, bottom))));
}

bool placementShouldBlock(const QString &key)
{
    return key.contains(QStringLiteral("house")) || key.contains(QStringLiteral("hut")) ||
           key.contains(QStringLiteral("lodge")) || key.contains(QStringLiteral("granary")) ||
           key.contains(QStringLiteral("temple")) || key.contains(QStringLiteral("shrine")) ||
           key.contains(QStringLiteral("tree")) || key.contains(QStringLiteral("rock_large")) ||
           key.contains(QStringLiteral("haystack")) ||
           key.contains(QStringLiteral("signpost")) || key.contains(QStringLiteral("prayer_flag_pole")) ||
           key.contains(QStringLiteral("ore_rock")) || key.contains(QStringLiteral("cave")) ||
           key.contains(QStringLiteral("well")) || key.contains(QStringLiteral("fountain")) ||
           key.contains(QStringLiteral("stupa")) || key.contains(QStringLiteral("bush_"));
}

quint32 terrainDecorationHash(int x, int y, int area, int salt)
{
    quint32 value = static_cast<quint32>(x * 0x45d9f3b)
                    ^ static_cast<quint32>(y * 0x119de1f3)
                    ^ static_cast<quint32>(area * 0x27d4eb2d)
                    ^ static_cast<quint32>(salt * 0x165667b1);
    value ^= value >> 16;
    value *= 0x7feb352d;
    value ^= value >> 15;
    return value;
}

QString biomeDecorationKey(int area, int tileId, int roll, int cluster, int x, int y)
{
    if (area == 1) {
        if ((tileId == TileMap::GrassTile || tileId == TileMap::FlowerGrassTile)
            && roll < 14) {
            return QStringLiteral("flower_patch");
        }
        if (tileId == TileMap::GrassTile && roll >= 14 && roll < 22) {
            return roll % 2 == 0 ? QStringLiteral("bush_flowers")
                                 : QStringLiteral("bush_berries");
        }
    } else if (area == 2) {
        if (tileId == TileMap::SnowTile || tileId == TileMap::IceTile) {
            if (cluster < 35 && roll < 8) return QStringLiteral("rock_large");
            if (roll < 38) return QStringLiteral("rock_small");
            if (tileId == TileMap::SnowTile && roll < 48) return QStringLiteral("pine_tree_3");
        } else {
            if (cluster < 45 && roll < 10) return QStringLiteral("rock_large");
            if (roll < 42) return QStringLiteral("rock_small");
            if (cluster < 48 && roll < 58) return QStringLiteral("pine_tree_1");
            if ((tileId == TileMap::GrassTile || tileId == TileMap::FlowerGrassTile)
                && roll < 76) {
                return QStringLiteral("bush_berries");
            }
        }
    } else if (area == 3) {
        if (cluster < 66 && roll < 52) {
            return QStringLiteral("pine_tree_%1").arg(1 + (roll + x + y) % 3);
        }
        if (cluster < 72 && roll >= 52 && roll < 88) {
            return roll % 2 == 0 ? QStringLiteral("bush_flowers")
                                 : QStringLiteral("bush_berries");
        }
        if (cluster >= 72 && roll < 32) return QStringLiteral("flower_patch");
    } else if (area == 4) {
        if (tileId == TileMap::SnowTile && cluster < 40 && roll < 9) {
            return QStringLiteral("pine_tree_3");
        }
        if (cluster < 35 && roll < 10) return QStringLiteral("rock_large");
        if (roll < 48) return QStringLiteral("rock_small");
    } else {
        if (cluster < 20 && roll < 8) return QStringLiteral("rock_large");
        if (roll < 35) return QStringLiteral("rock_small");
        if (tileId == TileMap::DarkGroundTile && cluster < 35 && roll < 46) {
            return QStringLiteral("pine_tree_2");
        }
        if (tileId == TileMap::CaveFloorTile && roll < 56) {
            return QStringLiteral("bush_flowers");
        }
    }
    return QString();
}

QString dungeonWardenNameForArea(int area)
{
    const QStringList names{QStringLiteral("Landslide Golem"), QStringLiteral("Cave Imp Matriarch"),
                            QStringLiteral("Shadow Crow Alpha"), QStringLiteral("Ice Wraith Keeper")};
    return names.at(qBound(1, area, 4) - 1);
}

QString dungeonWardenPortraitForArea(int area)
{
    const QStringList portraits{QStringLiteral("landslide_rock_beast.png"), QStringLiteral("cave_imp.png"),
                                QStringLiteral("shadow_crow_spirit.png"), QStringLiteral("ice_wraith.png")};
    return portraits.at(qBound(1, area, 4) - 1);
}

QStringList dungeonPreludeForArea(int area)
{
    switch (qBound(1, area, 4)) {
    case 1:
        return {
            QStringLiteral("The switch wakes stones taken from an old relief tunnel after the first great landslide."),
            QStringLiteral("Villagers sealed emergency grain behind them, then never returned for the golem that kept watch."),
            QStringLiteral("The Landslide Golem rises, still obeying an order whose owners have forgotten it.")
        };
    case 2:
        return {
            QStringLiteral("Blue fire runs along the gate, revealing generations of claw marks around a protected hearth."),
            QStringLiteral("The Cave Imp Matriarch sheltered young spirits here while miners stripped the cavern of warm crystal."),
            QStringLiteral("She assumes every opened door means someone has come to take the last ember.")
        };
    case 3:
        return {
            QStringLiteral("Black feathers spill from shelves where travelers once stored written memories before crossing the forest."),
            QStringLiteral("The Shadow Crow Alpha guarded those stories until fear taught it to collect memories as trophies."),
            QStringLiteral("It unfolds its wings over the archive, unwilling to lose one more name.")
        };
    default:
        return {
            QStringLiteral("The frozen gate remembers a pilgrim guide who held it open during a storm and never reached shelter."),
            QStringLiteral("Cold gathered around that final act of duty until it became the Ice Wraith Keeper."),
            QStringLiteral("The keeper raises its hands, demanding proof that you will not abandon whoever follows behind.")
        };
    }
}

QStringList dungeonEpilogueForArea(int area, bool spared)
{
    if (spared) {
        switch (qBound(1, area, 4)) {
        case 1:
            return {
                QStringLiteral("The golem recognizes the village seal on your offering and finally lowers its stone fists."),
                QStringLiteral("It opens the relief cache, then begins clearing the tunnel it guarded for generations.")
            };
        case 2:
            return {
                QStringLiteral("The matriarch accepts that you came for passage rather than plunder."),
                QStringLiteral("She shares one ember from the protected hearth and opens the cache herself.")
            };
        case 3:
            return {
                QStringLiteral("You return the archive's oldest feather, and the crow releases the memories trapped beneath its wings."),
                QStringLiteral("Every written name remains intact when the cache opens.")
            };
        default:
            return {
                QStringLiteral("You promise to hold the gate for the next pilgrim, and the keeper's frozen hands begin to thaw."),
                QStringLiteral("The old guide bows once before opening the cache and fading into warm breath.")
            };
        }
    }

    switch (qBound(1, area, 4)) {
    case 1:
        return {
            QStringLiteral("The golem collapses into the same stones that once blocked the relief tunnel."),
            QStringLiteral("The cache opens, but nobody remains to remember why it was guarded.")
        };
    case 2:
        return {
            QStringLiteral("The matriarch's blue flame goes dark, leaving the protected hearth colder than the surrounding cave."),
            QStringLiteral("The cache is yours; the smaller claw marks lead deeper underground.")
        };
    case 3:
        return {
            QStringLiteral("The alpha falls across the archive, and loose memories escape like startled birds."),
            QStringLiteral("The cache opens while several written names fade from the shelves.")
        };
    default:
        return {
            QStringLiteral("The keeper shatters, and the frozen gate swings open without resistance."),
            QStringLiteral("The cache survives, but the next pilgrim will cross this chamber alone.")
        };
    }
}

} // namespace

OverworldScene::OverworldScene(GameState &state)
    : m_state(state),
      m_loadedAreaNumber(0),
      m_loadedBossNumber(0),
    m_bellCooldownMs(0),
    m_cloudScrollPx(0),
    m_bellSoundRequested(false),
    m_insideTemple(false),
    m_insideDungeon(false),
    m_insideBossSanctum(false),
    m_bossChallengeDelivered(false),
    m_dungeonSwitchActive(false),
    m_sanctumAnimationMs(0),
    m_townBannerMs(0)
{
}

void OverworldScene::load(const QString &assetsRootPath)
{
    m_assetsRootPath = assetsRootPath;
    m_tileMap.loadDefaultTiles(assetsRootPath);
    m_player.load(assetsRootPath);
    m_player.setCustomization(m_state.avatarIndex(), m_state.skinToneIndex(), m_state.outfitColorIndex(), m_state.hairStyleIndex());

    loadWorldSprite(QStringLiteral("nepali_house"),    QStringLiteral("buildings/nepali_house.png"));
    loadWorldSprite(QStringLiteral("pagoda_temple"),   QStringLiteral("buildings/pagoda_temple.png"));
    loadWorldSprite(QStringLiteral("blacksmith_hut"),  QStringLiteral("buildings/blacksmith_hut.png"));
    loadWorldSprite(QStringLiteral("mountain_lodge"),  QStringLiteral("buildings/mountain_lodge.png"));
    loadWorldSprite(QStringLiteral("granary"),         QStringLiteral("buildings/granary.png"));
    loadWorldSprite(QStringLiteral("small_shrine"),    QStringLiteral("buildings/small_shrine.png"));
    loadWorldSprite(QStringLiteral("ganesha_idol"),    QStringLiteral("characters/ganesha.png"));

    const QStringList objectNames{
        QStringLiteral("pine_tree_1"), QStringLiteral("pine_tree_2"), QStringLiteral("pine_tree_3"),
        QStringLiteral("bush_berries"), QStringLiteral("bush_flowers"), QStringLiteral("rock_small"),
        QStringLiteral("rock_large"), QStringLiteral("ore_rock"), QStringLiteral("flower_patch"),
        QStringLiteral("signpost"), QStringLiteral("prayer_flag_pole"), QStringLiteral("stupa"),
        QStringLiteral("well"), QStringLiteral("fountain"), QStringLiteral("haystack"), QStringLiteral("cave"),
        QStringLiteral("cloud_1"), QStringLiteral("cloud_2"), QStringLiteral("cloud_3"),
        QStringLiteral("cloud_4"), QStringLiteral("cloud_5"), QStringLiteral("cloud_6")
    };
    for (const QString &name : objectNames) {
        loadWorldSprite(name, QStringLiteral("objects/%1.png").arg(name));
    }

    reloadAreaFromState();
}

void OverworldScene::loadWorldSprite(const QString &key, const QString &relativePath)
{
    const QString path = QDir(m_assetsRootPath).filePath(relativePath);
    if (m_worldSpriteSources.value(key) == path && !m_worldSprites.value(key).isNull()) {
        return;
    }
    QPixmap sprite = trimTransparentBorder(removeWhiteBackgroundIfNeeded(QPixmap(path)));
    if (!sprite.isNull()) {
        m_worldSprites.insert(key, sprite);
        m_worldSpriteSources.insert(key, path);
        qDebug() << "World sprite loaded and cleaned:" << key << path;
    } else {
        qWarning() << "World sprite missing:" << key << path;
    }
}

void OverworldScene::reloadAreaFromState()
{
    m_loadedAreaNumber = m_state.currentAreaNumber();
    m_loadedBossNumber = m_state.bossNumber();
    m_tileMap.setAreaMap(m_loadedAreaNumber, m_state.bossNumber());
    loadWorldSprite(QStringLiteral("sanctum_guardian"),
                    QStringLiteral("characters/%1").arg(bossDefinitionForNumber(m_state.bossNumber()).mapSpriteFile));
    rebuildNpcs();
    m_areaPlacements = buildPlacementsForArea();
    applyDecorationCollision();
    rebuildAmbientLife();
    m_player.setCustomization(m_state.avatarIndex(), m_state.skinToneIndex(), m_state.outfitColorIndex(), m_state.hairStyleIndex());
    m_player.resetToSpawn(m_tileMap);
    if (qEnvironmentVariableIsSet("GAULEY_CAPTURE_PATH")) {
        const QStringList captureTile = qEnvironmentVariable("GAULEY_CAPTURE_PLAYER_TILE").split(QLatin1Char(','));
        bool xOk = false;
        bool yOk = false;
        const int x = captureTile.value(0).toInt(&xOk);
        const int y = captureTile.value(1).toInt(&yOk);
        if (xOk && yOk && !m_tileMap.isBlockedAtTile(QPoint(x, y))) {
            m_player.setPositionFromTile(x, y);
        }
    }
    m_pendingDialog   = DialogRequest{};
    m_pendingBattle   = BattleRequest{};
    m_bellCooldownMs  = 0;
    m_insideTemple    = false;
    m_insideDungeon   = false;
    m_insideBossSanctum = false;
    m_bossChallengeDelivered = false;
    m_dungeonSwitchActive = false;
    m_sanctumAnimationMs = 0;
    m_currentTownName.clear();
    m_townBannerMs = 0;
    m_state.markVisited(areaName());
}

void OverworldScene::notifyBossDefeated()
{
    const BossDefinition defeatedBoss = bossDefinitionForNumber(m_state.bossNumber());
    const QString defeatedBossId = defeatedBoss.scriptedId(m_state.bossNumber());
    const bool guardianSpared = m_state.bossSpares(defeatedBossId) > 0;

    // The guardian is encountered inside a sanctum rather than as an
    // overworld NPC. Return to the map after resolving the encounter.
    m_insideBossSanctum = false;
    m_bossChallengeDelivered = false;

    // Show a brief reward dialog so the player knows the exit is now open.
    m_pendingDialog.valid        = true;
    m_pendingDialog.speaker      = QStringLiteral("Aftermath — %1").arg(defeatedBoss.displayName);
    const QStringList epilogue = bossEpilogueForNumber(m_state.bossNumber(), guardianSpared);
    if (m_loadedAreaNumber == 5) {
        m_state.completeSpiritRun();
        const QStringList blessings{QStringLiteral("Blessing of Vigor"), QStringLiteral("Blessing of Precision"),
                                    QStringLiteral("Blessing of Grace")};
        const QString blessing = blessings.at((m_state.spiritRunsCompleted() - 1) % blessings.size());
        m_state.addPermanentBlessing(blessing);
        const QString cosmetic = QStringLiteral("Spirit Crown %1").arg(m_state.spiritRunsCompleted());
        if (!m_state.hasItem(cosmetic)) m_state.addItem(cosmetic);
        m_pendingDialog.lines = epilogue;
        m_pendingDialog.lines << QStringLiteral("Spirit Realm run %1 is complete.")
                                     .arg(m_state.spiritRunsCompleted())
                              << QStringLiteral("Permanent reward: %1. Cosmetic: %2.")
                                     .arg(blessing, cosmetic)
                              << QStringLiteral("The rotating exit opens onto a harder run with a new modifier.");
    } else if (m_loadedAreaNumber == 4) {
        QString ending;
        if (m_state.totalBossKills() == 0 && m_state.totalBossSpares() >= 4) ending = QStringLiteral("Mercy Ending");
        else if (m_state.totalBossKills() > m_state.totalBossSpares()) ending = QStringLiteral("Darkness Ending");
        else ending = QStringLiteral("Balanced Ending");
        m_state.setEndingType(ending);
        m_pendingDialog.lines = epilogue;
        m_pendingDialog.lines << (guardianSpared
                                      ? QStringLiteral("Four restored vows sound together, and the cracked Memory Bell becomes whole.")
                                      : QStringLiteral("Four restored vows ring through a Memory Bell that will always carry one final fracture."))
                              << QStringLiteral("%1 unlocked.").arg(ending)
                              << (ending == QStringLiteral("Mercy Ending")
                                      ? QStringLiteral("The guardians reveal the truth: the Long Monsoon tested whether people still honored mutual care. They return as allies.")
                                      : (ending == QStringLiteral("Darkness Ending")
                                             ? QStringLiteral("The road opens beneath a red sky. The villages are safe, but the surviving spirits expect conquest.")
                                             : QStringLiteral("Mercy and force remain in uneasy balance while the surviving guardians watch your next choice.")))
                              << QStringLiteral("New Game+ is now available. The Spirit Realm continues beyond the exit.");
    } else {
        const QStringList sparedRevelations{
            QStringLiteral("Bhulu removes the smiling mask: the trickster guarded the first bell-note so the forgotten vow could not be erased."),
            QStringLiteral("Setok admits the gale was a warning. Something beyond the summit has been pulling at every guardian's fear."),
            QStringLiteral("Lemlema completes the Crowroot song. Its final verse names the Long Monsoon as a trial from the Spirit Realm.")
        };
        const QStringList forceRevelations{
            QStringLiteral("Bhulu's broken mask releases the first bell-note, but no voice remains to explain why it was hidden."),
            QStringLiteral("Setok's gale goes silent. In its last echo you hear a warning about something waiting beyond the summit."),
            QStringLiteral("Lemlema's unfinished song escapes from the fallen beads; its final words name the Spirit Realm.")
        };
        const int chapter = qBound(0, m_loadedAreaNumber - 1, 2);
        m_pendingDialog.lines = epilogue;
        m_pendingDialog.lines << (guardianSpared ? sparedRevelations.at(chapter)
                                                 : forceRevelations.at(chapter))
                              << QStringLiteral("Chapter %1 complete: the restored vow joins the Memory Bell. The mountain trail ahead is open.")
                                     .arg(m_loadedAreaNumber)
                              << QStringLiteral("Your choice will change what the next village believes about you.");
    }
    m_pendingDialog.portraitFile = defeatedBoss.portraitFile;
}

void OverworldScene::update(int deltaMs, const QSize &viewportSize, bool inputAllowed)
{
    if (m_loadedAreaNumber != m_state.currentAreaNumber() || m_loadedBossNumber != m_state.bossNumber()) {
        reloadAreaFromState();
    }

    if (m_bellCooldownMs > 0)            m_bellCooldownMs -= deltaMs;
    m_sanctumAnimationMs = (m_sanctumAnimationMs + deltaMs) % 120000;

    if (m_insideTemple || m_insideDungeon || m_insideBossSanctum) {
        m_player.clearInput();
        return;
    }

    // Three cloud layers scroll at different prime-based speeds so they
    // never phase-lock into a repeating pattern.
    m_cloudScrollPx = (m_cloudScrollPx + qMax(1, deltaMs / 55)) % 9000;

    double speedMultiplier = inputAllowed ? 1.0 : 0.0;
    if (m_state.equippedRelic() == QStringLiteral("Snowstep Boots")
        || m_state.equippedRelic() == QStringLiteral("Snow Pilgrim Coat")) speedMultiplier *= 1.18;
    if (m_loadedAreaNumber == 5 && m_state.spiritRealmModifier() == QStringLiteral("Monsoon Rush")) speedMultiplier *= 1.22;
    QVector<QRectF> actorBlockers;
    if (inputAllowed) {
        for (NPC &npc : m_npcs) {
            npc.update(deltaMs, m_tileMap, m_player.center());
            if (npc.role() != NPC::Role::Boss && npc.role() != NPC::Role::Shrine) {
                actorBlockers << npc.collisionRect();
            }
        }
        for (AmbientAnimal &animal : m_animals) {
            animal.update(deltaMs, m_tileMap, m_player.center());
            if (animal.isGrounded()) actorBlockers << animal.collisionRect();
        }
    }
    m_player.update(deltaMs, m_tileMap, viewportSize, speedMultiplier, actorBlockers);
    updateTownPresence(deltaMs);

    checkExitTile();
}

void OverworldScene::draw(QPainter &painter, const QSize &viewportSize) const
{
    if (m_insideTemple) {
        drawTempleInterior(painter, viewportSize);
        return;
    }
    if (m_insideDungeon) {
        drawDungeonInterior(painter, viewportSize);
        return;
    }
    if (m_insideBossSanctum) {
        drawBossSanctum(painter, viewportSize);
        return;
    }

    QLinearGradient sky(0, 0, 0, viewportSize.height());
    if (m_loadedAreaNumber == 4) {
        sky.setColorAt(0.0, QColor(175, 205, 235));
        sky.setColorAt(1.0, QColor(225, 236, 246));
    } else if (m_loadedAreaNumber == 3) {
        sky.setColorAt(0.0, QColor(58, 88, 74));
        sky.setColorAt(1.0, QColor(120, 148, 124));
    } else {
        sky.setColorAt(0.0, QColor(146, 201, 234));
        sky.setColorAt(1.0, QColor(212, 236, 248));
    }
    painter.fillRect(QRect(QPoint(0, 0), viewportSize), sky);

    drawClouds(painter, viewportSize);
    m_tileMap.draw(painter, m_player.cameraOffset(), viewportSize, m_state);

    if (m_loadedAreaNumber == 5) {
        // A moving veil and sparse spirit motes distinguish the realm from
        // ordinary caves while preserving the readability of its paths.
        painter.save();
        QLinearGradient veil(0, 0, viewportSize.width(), viewportSize.height());
        veil.setColorAt(0.0, QColor(66, 34, 130, 28));
        veil.setColorAt(0.48, QColor(38, 145, 170, 12));
        veil.setColorAt(1.0, QColor(123, 45, 150, 34));
        painter.fillRect(QRect(QPoint(0, 0), viewportSize), veil);
        painter.setPen(Qt::NoPen);
        for (int i = 0; i < 26; ++i) {
            const int x = (i * 113 + m_cloudScrollPx / 5) % (viewportSize.width() + 36) - 18;
            const int y = (i * 59 + (i % 4) * 31) % viewportSize.height();
            const QColor mote = i % 3 == 0 ? QColor(168, 112, 255, 112)
                               : (i % 3 == 1 ? QColor(105, 232, 242, 102)
                                             : QColor(246, 205, 104, 86));
            painter.setBrush(mote);
            painter.drawEllipse(QPoint(x, y), 1 + i % 3, 1 + i % 3);
        }
        painter.restore();
    }

    // Grounded actors and scenery share one feet/base depth list. Previously
    // decorations were layered only against the player, so an animal stopped
    // beside a tree or house could still be painted over its canopy and look
    // as if it were walking across the asset.
    struct ActorDrawEntry { double feetY; int kind; int index; QRect decorationTarget; };
    QVector<ActorDrawEntry> actors;
    const QVector<SpritePlacement> placements = placementsForArea();
    actors.reserve(m_npcs.size() + m_animals.size() + placements.size() + 1);
    actors << ActorDrawEntry{m_player.collisionRect().bottom(), 0, -1, QRect()};
    for (int i = 0; i < m_npcs.size(); ++i) {
        actors << ActorDrawEntry{m_npcs.at(i).feetY(), 1, i, QRect()};
    }
    for (int i = 0; i < m_animals.size(); ++i) {
        const AmbientAnimal &animal = m_animals.at(i);
        // Birds are airborne ambience and intentionally pass over ground
        // scenery; all grounded species use their physical feet depth.
        const double depth = animal.isGrounded() ? animal.feetY() : animal.center().y() + 10000.0;
        actors << ActorDrawEntry{depth, 2, i, QRect()};
    }
    const int cameraX = static_cast<int>(qRound(m_player.cameraOffset().x()));
    const int cameraY = static_cast<int>(qRound(m_player.cameraOffset().y()));
    for (int i = 0; i < placements.size(); ++i) {
        const SpritePlacement &sp = placements.at(i);
        const QPixmap sprite = m_worldSprites.value(sp.key);
        if (sprite.isNull()) continue;
        const QRect worldTarget = placementWorldTarget(sp);
        actors << ActorDrawEntry{static_cast<double>(worldTarget.bottom()), 3, i,
                                 worldTarget.translated(-cameraX, -cameraY)};
    }
    std::sort(actors.begin(), actors.end(), [](const ActorDrawEntry &a, const ActorDrawEntry &b) {
        if (!qFuzzyCompare(a.feetY + 1.0, b.feetY + 1.0)) return a.feetY < b.feetY;
        if (a.kind != b.kind) return a.kind < b.kind;
        return a.index < b.index;
    });
    for (const ActorDrawEntry &entry : actors) {
        if (entry.kind == 0) m_player.draw(painter, m_player.cameraOffset(), viewportSize);
        else if (entry.kind == 1) m_npcs.at(entry.index).draw(painter, m_player.cameraOffset());
        else if (entry.kind == 2) m_animals.at(entry.index).draw(painter, m_player.cameraOffset());
        else {
            painter.save();
            painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
            painter.drawPixmap(entry.decorationTarget,
                               m_worldSprites.value(placements.at(entry.index).key));
            painter.restore();
        }
    }
    // Quest objectives intentionally render above tall scenery so a stupa,
    // cave, or tree can never hide the objective marker.
    drawQuestObjects(painter);

    drawKarmaTint(painter, viewportSize);
    drawHud(painter, viewportSize);
    drawInteractionBubble(painter, viewportSize);
}

void OverworldScene::keyPress(int key)
{
    if (m_insideBossSanctum
        && (key == Qt::Key_Z || key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_E)) {
        confrontBossInSanctum();
        return;
    }
    if (m_insideTemple && (key == Qt::Key_1 || key == Qt::Key_2 || key == Qt::Key_3)) {
        purchaseTempleUpgrade(key == Qt::Key_1 ? QStringLiteral("Warrior")
                              : (key == Qt::Key_2 ? QStringLiteral("Shaman") : QStringLiteral("Guardian")));
        return;
    }
    if (m_insideTemple && key == Qt::Key_4) {
        cycleEquippedRelic();
        return;
    }
    if (m_insideDungeon && (key == Qt::Key_Z || key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_E)) {
        if (!m_dungeonSwitchActive) {
            m_dungeonSwitchActive = true;
            m_bellSoundRequested = true;
            m_pendingDialog.valid = true;
            m_pendingDialog.speaker = dungeonWardenNameForArea(m_loadedAreaNumber);
            m_pendingDialog.lines = dungeonPreludeForArea(m_loadedAreaNumber);
            m_pendingDialog.lines.prepend(QStringLiteral("The stone switch locks into place. The sealed gate opens, and an old story wakes with it."));
            m_pendingDialog.lines << QStringLiteral("Press Z again when you are ready to enter the warden's chamber.");
            m_pendingDialog.portraitFile = dungeonWardenPortraitForArea(m_loadedAreaNumber);
        } else {
            m_pendingBattle.valid = true;
            m_pendingBattle.scriptedBossBattle = false;
            m_pendingBattle.dungeonMinibossBattle = true;
        }
        return;
    }
    if (key == Qt::Key_Z || key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_E) {
        if (m_insideTemple) {
            leaveTemple();
            return;
        }
        interactWithNearestNpc();
        return;
    }
    m_player.keyPress(key);
}

void OverworldScene::keyRelease(int key)
{
    m_player.keyRelease(key);
}

void OverworldScene::resetPlayerToCurrentAreaStart()
{
    m_insideTemple = false;
    m_insideDungeon = false;
    m_insideBossSanctum = false;
    m_bossChallengeDelivered = false;
    m_dungeonSwitchActive = false;
    m_player.resetToSpawn(m_tileMap);
}

void OverworldScene::resetTransientState()
{
    m_pendingDialog = DialogRequest{};
    m_pendingBattle = BattleRequest{};
    m_pendingMapTravel = MapTravelRequest{};
    m_insideTemple = false;
    m_insideDungeon = false;
    m_insideBossSanctum = false;
    m_bossChallengeDelivered = false;
    m_dungeonSwitchActive = false;
    m_player.clearInput();
}

void OverworldScene::resumeAfterBattle(bool scriptedBossDefeated, bool dungeonMinibossDefeated,
                                       bool battleSpared)
{
    // Keep the loaded scene and exact player/camera position from before the
    // battle. Only clear held movement and remove a boss after a real victory.
    m_player.clearInput();
    m_pendingBattle = BattleRequest{};
    if (scriptedBossDefeated) {
        notifyBossDefeated();
    }
    if (dungeonMinibossDefeated) {
        rewardDungeonClear(battleSpared);
    }
}

DialogRequest OverworldScene::consumeDialogRequest()
{
    const DialogRequest request = m_pendingDialog;
    m_pendingDialog = DialogRequest{};
    return request;
}

BattleRequest OverworldScene::consumeBattleRequest()
{
    const BattleRequest request = m_pendingBattle;
    m_pendingBattle = BattleRequest{};
    return request;
}

MapTravelRequest OverworldScene::consumeMapTravelRequest()
{
    const MapTravelRequest request = m_pendingMapTravel;
    m_pendingMapTravel = MapTravelRequest{};
    return request;
}

bool OverworldScene::consumeStepSoundRequest() { return m_player.consumeStepSoundRequest(); }

bool OverworldScene::consumeBellSoundRequest()
{
    const bool value = m_bellSoundRequested;
    m_bellSoundRequested = false;
    return value;
}

QPointF OverworldScene::playerCenter() const { return m_player.center(); }
QRectF  OverworldScene::playerRect()   const { return m_player.collisionRect(); }
QPointF OverworldScene::cameraOffset() const { return m_player.cameraOffset(); }
QString OverworldScene::areaName() const
{
    switch (m_loadedAreaNumber) {
    case 1: return QStringLiteral("Village Heartland");
    case 2: return QStringLiteral("Mustang Foothills");
    case 3: return QStringLiteral("Shadow Forest Pass");
    case 4: return QStringLiteral("Frozen Shrine of Kiri");
    case 5: default: return QStringLiteral("Spirit Realm");
    }
}
bool OverworldScene::isInsideTemple() const { return m_insideTemple; }
bool OverworldScene::isInsideDungeon() const { return m_insideDungeon; }
bool OverworldScene::isInsideBossSanctum() const { return m_insideBossSanctum; }

void OverworldScene::leaveTemple()
{
    m_insideTemple = false;
    m_player.clearInput();
}

void OverworldScene::leaveDungeon()
{
    m_insideDungeon = false;
    m_dungeonSwitchActive = false;
    m_player.clearInput();
}

void OverworldScene::leaveBossSanctum()
{
    m_insideBossSanctum = false;
    m_bossChallengeDelivered = false;
    m_player.clearInput();
}

QString OverworldScene::interactionText() const
{
    if (m_insideTemple) {
        return QStringLiteral("Z: leave the temple");
    }
    if (m_insideDungeon) {
        return m_dungeonSwitchActive ? QStringLiteral("Z: confront the miniboss")
                                     : QStringLiteral("Z: activate the clear stone switch");
    }
    if (m_insideBossSanctum) {
        const BossDefinition boss = bossDefinitionForNumber(m_state.bossNumber());
        return bossPreparationReady()
            ? (m_bossChallengeDelivered
                   ? QStringLiteral("Z: cross the seal and confront %1").arg(boss.displayName)
                   : QStringLiteral("Z: answer %1's challenge").arg(boss.displayName))
            : QStringLiteral("Z: inspect the guardian seal");
    }
    if (nearGaneshTempleEntrance()) {
        return QStringLiteral("Z: enter Ganesh Temple");
    }
    if (nearTempleOffering()) {
        return QStringLiteral("Z: recover the missing temple offering");
    }
    if (nearDungeonEntrance()) {
        return QStringLiteral("Z: enter the regional dungeon");
    }
    if (nearBossSanctumEntrance()) {
        return QStringLiteral("Z: enter %1").arg(bossSanctumName());
    }
    if (nearSpiritTreasure()) {
        return QStringLiteral("Z: open the Spirit Realm treasure");
    }
    if (nearRegionalQuestObject()) {
        return QStringLiteral("Z: investigate the side-quest marker");
    }

    const int npcIndex = nearestNpcIndex(54.0);
    if (npcIndex >= 0) {
        const NPC &npc = m_npcs.at(npcIndex);
        if (npc.startsBattle()) {
            return npc.role() == NPC::Role::Boss && !bossPreparationReady()
                       ? QStringLiteral("Z: inspect %1's sealed path").arg(npc.name())
                       : QStringLiteral("Z: confront %1").arg(npc.name());
        }
        return QStringLiteral("Z: talk to %1").arg(npc.name());
    }

    const int animalIndex = nearestAnimalIndex(46.0);
    if (animalIndex >= 0) {
        return QStringLiteral("Z: greet %1").arg(m_animals.at(animalIndex).displayName());
    }

    const QPoint tile = m_tileMap.tileFromWorldPoint(m_player.center());
    if (m_tileMap.tileAt(tile.x(), tile.y()) == TileMap::ExitTile) {
        return QStringLiteral("Z: inspect the road ahead");
    }
    return QString();
}

// ---------------------------------------------------------------------------
// rebuildNpcs  (unchanged from original — NPC positions are fine)
// ---------------------------------------------------------------------------
void OverworldScene::rebuildNpcs()
{
    m_npcs.clear();
    if (m_loadedAreaNumber == 1) {
        m_npcs << NPC(QStringLiteral("Dorje"), QPoint(11, 18), QStringLiteral("dorje.png"),
                      prepended(QStringList{
                                    QStringLiteral("Namaste, sathi. You heard that crack last night, ho? The Memory Bell sounded like a pot splitting in the fire."),
                                    QStringLiteral("Since Pema's offering disappeared, even the goats refuse the pine path. Bhulu is up there making mischief again."),
                                    QStringLiteral("Ke garnu—what can we do? First find Pema. She understands these old promises better than I do.")
                                }, QStringList{}),
                      NPC::Role::Villager);

        m_npcs << NPC(QStringLiteral("Grandmother Maya"), QPoint(8, 16), QStringLiteral("grandmother_maya.png"),
                      QStringList{
                          QStringLiteral("Come, sit for a breath. These knees are old, but my ears still work—and I hear people calling every frightened spirit a monster."),
                          QStringLiteral("They were guardians once. One kept the storms back, another watched the road. We forgot our side of the bargain first, hai."),
                          QStringLiteral("So listen before you lift your khukuri. A dead spirit cannot tell you why the Memory Bell broke.")
                      },
                      NPC::Role::Elder);

        m_npcs << NPC(QStringLiteral("Young Monk"), QPoint(18, 9), QStringLiteral("young_monk.png"),
                      QStringList{
                          QStringLiteral("I ring this little bell at dawn and dusk. The great one is silent, but silence is also an answer if we are patient."),
                          QStringLiteral("Take Pema's offering back to Ganesh before you seek Bhulu. The blessed thread may save you when the mask strikes first."),
                          QStringLiteral("Training makes a blessing stronger. Keeping a promise is what wakes it in the first place.")
                      },
                      NPC::Role::Monk);

        m_npcs << NPC(QStringLiteral("Herbalist Pema"), QPoint(24, 17), QStringLiteral("pema.png"),
                      QStringList{
                          QStringLiteral("Eh, you came at the right time. My offering basket is gone—incense, rice, marigolds, everything."),
                          QStringLiteral("It is not only puja ko saman. Returning it tells the road's guardians that this village has not forgotten them.")
                      },
                      NPC::Role::QuestGiver);

        m_npcs << NPC(QStringLiteral("Sani"), QPoint(16, 13), QStringLiteral("player_female.png"),
                      QStringList{
                          QStringLiteral("Namaste. Mind the wet stones, hai? I have swept this courtyard twice and the clouds keep undoing my work."),
                          QStringLiteral("If you pass Pema's garden, tell her I left the clean baskets beside the eastern lane.")
                      }, NPC::Role::Villager);
        m_npcs << NPC(QStringLiteral("Kaji"), QPoint(6, 12), QStringLiteral("player_male.png"),
                      QStringList{
                          QStringLiteral("The lodge needs another bundle of firewood before evening. In this rain, one dry log is worth five wet ones."),
                          QStringLiteral("You can always follow the stone road back to the square if the pine trail turns you around.")
                      }, NPC::Role::Villager);

    } else if (m_loadedAreaNumber == 2) {
        m_npcs << NPC(QStringLiteral("Blacksmith Birkha"), QPoint(8, 18), QStringLiteral("birkha.png"),
                      QStringList{
                          QStringLiteral("Hera, sathi—look at that shrine. One more hard wind and the whole thing comes down."),
                          QStringLiteral("Setok is not afraid of sharp steel. Bring me good ore from the eastern ridge; I will mend the shrine and balance your khukuri for the gale.")
                      },
                      NPC::Role::QuestGiver);

        m_npcs << NPC(QStringLiteral("Dorje"), QPoint(12, 13), QStringLiteral("dorje.png"),
                      QStringList{
                          QStringLiteral("This Mustang wind cuts through three layers, hai. I should have listened when Ama told me to carry the thick shawl."),
                          QStringLiteral("Stay on the sunlit ridge. After dark, every cave mouth looks like a shortcut—and none of them are.")
                      },
                      NPC::Role::Villager);

        m_npcs << NPC(QStringLiteral("Lodgekeeper Nima"), QPoint(15, 12), QStringLiteral("player_female.png"),
                      QStringList{
                          QStringLiteral("Come inside the hamlet before the ridge wind changes. I have salt tea warming at the lodge."),
                          QStringLiteral("The wide caravan road reaches the snow shelf. The narrow eastern branch is only for the cave.")
                      }, NPC::Role::Villager);
        m_npcs << NPC(QStringLiteral("Tsering"), QPoint(25, 20), QStringLiteral("player_male.png"),
                      QStringList{
                          QStringLiteral("These sacks are for the upper granary. Slowly is fine; dropping barley on this wind would feed Mustang before it feeds us."),
                          QStringLiteral("Birkha keeps the shrine standing. We keep Birkha fed. That is how a small place survives.")
                      }, NPC::Role::Villager);

    } else if (m_loadedAreaNumber == 3) {
        m_npcs << NPC(QStringLiteral("Herbalist Pema"), QPoint(10, 7), QStringLiteral("pema.png"),
                      QStringList{
                          QStringLiteral("Crowroot plays tricks on the eyes. People see one shadow, become frightened, and invent ten more before reaching home."),
                          QStringLiteral("Go quietly to the stupa and watch the real trail. Bring me what you learn; this forest charm will help you separate truth from fear.")
                      },
                      NPC::Role::QuestGiver);

        m_npcs << NPC(QStringLiteral("Young Monk"), QPoint(27, 14), QStringLiteral("young_monk.png"),
                      QStringList{
                          QStringLiteral("Slowly, sathi. The forest wants you to hurry until you stop seeing what is in front of you."),
                          QStringLiteral("When the shadows close in, take one breath and one step. Panic always chooses the wrong path.")
                      },
                      NPC::Role::Monk);

        m_npcs << NPC(QStringLiteral("Woodcutter Lhakpa"), QPoint(13, 16), QStringLiteral("player_male.png"),
                      QStringList{
                          QStringLiteral("I only take fallen branches. Cut a living Crowroot without asking and you will hear knocking outside your window all winter."),
                          QStringLiteral("The dirt switchback is longer than the old shortcut, but it is the road that brings people home.")
                      }, NPC::Role::Villager);
        m_npcs << NPC(QStringLiteral("Pilgrim Sani"), QPoint(31, 10), QStringLiteral("player_female.png"),
                      QStringList{
                          QStringLiteral("I thought the crow calls were warnings. The monk says they are only crows. I am still deciding who to believe."),
                          QStringLiteral("There is a small camp below the flower clearing if darkness comes before you reach the pass.")
                      }, NPC::Role::Villager);

    } else if (m_loadedAreaNumber == 4) {
        m_npcs << NPC(QStringLiteral("Grandmother Maya"), QPoint(6, 23), QStringLiteral("grandmother_maya.png"),
                      QStringList{
                          QStringLiteral("Kiri once kept this pass warm for anyone caught after sunset. Then a pilgrim vanished and we were too frightened to send a search party."),
                          QStringLiteral("Find them near the frozen cave, la. Bring them home first; their old coat carries the hearth prayer you will need above."),
                          QStringLiteral("And when Kiri asks what kind of world deserves remembering, do not give a clever answer. Give an honest one.")
                      },
                      NPC::Role::Elder);

        m_npcs << NPC(QStringLiteral("Pilgrim Tashi"), QPoint(14, 24), QStringLiteral("player_male.png"),
                      QStringList{
                          QStringLiteral("My boots are full of snow, but the temple lamps are still burning. That is enough reason to keep walking."),
                          QStringLiteral("Stay on the broad pilgrim road. Blue ice looks smooth until it takes your feet away.")
                      }, NPC::Role::Villager);
        m_npcs << NPC(QStringLiteral("Caretaker Dolma"), QPoint(24, 14), QStringLiteral("player_female.png"),
                      QStringList{
                          QStringLiteral("I clear the prayer court each morning. By noon the mountain has written its own pattern over mine."),
                          QStringLiteral("Warm your hands at Maya's shelter before you climb higher, la. Pride is poor clothing.")
                      }, NPC::Role::Villager);

    }

    for (NPC &npc : m_npcs) {
        if (m_loadedAreaNumber == 1) {
            if (npc.name() == QStringLiteral("Dorje")) npc.setRoutine({QPoint(11, 18), QPoint(14, 18)}, NPC::Activity::Walk, 20.0);
            else if (npc.name() == QStringLiteral("Young Monk")) npc.setRoutine({QPoint(18, 9), QPoint(18, 12), QPoint(15, 12)}, NPC::Activity::Pray, 18.0);
            else if (npc.name() == QStringLiteral("Herbalist Pema")) npc.setRoutine({QPoint(24, 17), QPoint(26, 16), QPoint(24, 15)}, NPC::Activity::TendHerbs, 17.0);
            else if (npc.name() == QStringLiteral("Sani")) npc.setRoutine({QPoint(16, 13), QPoint(16, 17), QPoint(17, 17), QPoint(17, 13)}, NPC::Activity::Sweep, 22.0);
            else if (npc.name() == QStringLiteral("Kaji")) npc.setRoutine({QPoint(6, 12), QPoint(10, 12), QPoint(10, 17), QPoint(6, 17)}, NPC::Activity::Carry, 21.0);
        } else if (m_loadedAreaNumber == 2) {
            if (npc.name() == QStringLiteral("Blacksmith Birkha")) npc.setRoutine({QPoint(8, 18)}, NPC::Activity::Hammer);
            else if (npc.name() == QStringLiteral("Dorje")) npc.setRoutine({QPoint(12, 13), QPoint(16, 13), QPoint(16, 20), QPoint(12, 20)}, NPC::Activity::Carry, 18.0);
            else if (npc.name() == QStringLiteral("Lodgekeeper Nima")) npc.setRoutine({QPoint(15, 12), QPoint(18, 12), QPoint(18, 15), QPoint(15, 15)}, NPC::Activity::Carry, 19.0);
            else if (npc.name() == QStringLiteral("Tsering")) npc.setRoutine({QPoint(25, 20), QPoint(25, 13), QPoint(24, 13), QPoint(24, 20), QPoint(26, 20)}, NPC::Activity::Carry, 20.0);
        } else if (m_loadedAreaNumber == 3) {
            if (npc.name() == QStringLiteral("Herbalist Pema")) npc.setRoutine({QPoint(10, 7), QPoint(8, 7), QPoint(8, 9), QPoint(10, 9)}, NPC::Activity::TendHerbs, 16.0);
            else if (npc.name() == QStringLiteral("Young Monk")) npc.setRoutine({QPoint(27, 14), QPoint(29, 14), QPoint(29, 11), QPoint(27, 11)}, NPC::Activity::Pray, 17.0);
            else if (npc.name() == QStringLiteral("Woodcutter Lhakpa")) npc.setRoutine({QPoint(13, 16), QPoint(18, 16), QPoint(18, 15), QPoint(13, 15)}, NPC::Activity::Carry, 20.0);
            else if (npc.name() == QStringLiteral("Pilgrim Sani")) npc.setRoutine({QPoint(31, 10), QPoint(31, 6), QPoint(35, 5), QPoint(31, 6)}, NPC::Activity::Walk, 19.0);
        } else if (m_loadedAreaNumber == 4) {
            if (npc.name() == QStringLiteral("Pilgrim Tashi")) npc.setRoutine({QPoint(14, 24), QPoint(20, 24), QPoint(21, 18), QPoint(20, 24)}, NPC::Activity::Carry, 18.0);
            else if (npc.name() == QStringLiteral("Caretaker Dolma")) npc.setRoutine({QPoint(24, 14), QPoint(20, 14), QPoint(20, 10), QPoint(24, 10)}, NPC::Activity::Pray, 17.0);
        }

        npc.load(m_assetsRootPath);
    }

}

void OverworldScene::rebuildAmbientLife()
{
    m_animals.clear();
    using Kind = AmbientAnimal::Kind;
    if (m_loadedAreaNumber == 1) {
        m_animals << AmbientAnimal(Kind::Chicken, QPoint(12, 10), {QPoint(12, 10), QPoint(14, 10), QPoint(14, 12), QPoint(12, 12)})
                  << AmbientAnimal(Kind::Chicken, QPoint(20, 10), {QPoint(20, 10), QPoint(22, 10), QPoint(22, 11), QPoint(20, 11)})
                  << AmbientAnimal(Kind::Goat, QPoint(25, 15), {QPoint(25, 15), QPoint(27, 15), QPoint(27, 17), QPoint(25, 17)})
                  << AmbientAnimal(Kind::Dog, QPoint(19, 18), {QPoint(19, 18), QPoint(22, 18), QPoint(22, 16), QPoint(19, 16)})
                  << AmbientAnimal(Kind::Cow, QPoint(7, 17), {QPoint(7, 17), QPoint(9, 17), QPoint(9, 18), QPoint(7, 18)});
    } else if (m_loadedAreaNumber == 2) {
        m_animals << AmbientAnimal(Kind::Goat, QPoint(14, 18), {QPoint(14, 18), QPoint(18, 18), QPoint(18, 20), QPoint(14, 20)})
                  << AmbientAnimal(Kind::Goat, QPoint(5, 22), {QPoint(5, 22), QPoint(9, 22), QPoint(9, 20), QPoint(5, 20)})
                  << AmbientAnimal(Kind::Horse, QPoint(23, 13), {QPoint(23, 13), QPoint(26, 13), QPoint(26, 17), QPoint(23, 17)})
                  << AmbientAnimal(Kind::Yak, QPoint(32, 9), {QPoint(32, 9), QPoint(35, 9), QPoint(35, 11), QPoint(32, 11)})
                  << AmbientAnimal(Kind::Dog, QPoint(10, 20), {QPoint(10, 20), QPoint(13, 20), QPoint(13, 17), QPoint(10, 17)});
    } else if (m_loadedAreaNumber == 3) {
        m_animals << AmbientAnimal(Kind::Bird, QPoint(17, 10), {QPoint(17, 10), QPoint(20, 8), QPoint(23, 12)})
                  << AmbientAnimal(Kind::Bird, QPoint(29, 7), {QPoint(29, 7), QPoint(32, 7), QPoint(30, 10)})
                  << AmbientAnimal(Kind::Goat, QPoint(11, 22), {QPoint(11, 22), QPoint(14, 22), QPoint(14, 24), QPoint(11, 24)})
                  << AmbientAnimal(Kind::Dog, QPoint(12, 15), {QPoint(12, 15), QPoint(16, 15), QPoint(16, 16), QPoint(12, 16)});
    } else if (m_loadedAreaNumber == 4) {
        m_animals << AmbientAnimal(Kind::Yak, QPoint(8, 24), {QPoint(8, 24), QPoint(12, 24), QPoint(12, 25), QPoint(8, 25)})
                  << AmbientAnimal(Kind::Dog, QPoint(18, 24), {QPoint(18, 24), QPoint(22, 24), QPoint(22, 21), QPoint(18, 21)});
    }
    for (AmbientAnimal &animal : m_animals) animal.load(m_assetsRootPath);
}

QVector<OverworldScene::TownZone> OverworldScene::townZonesForArea() const
{
    if (m_loadedAreaNumber == 1) {
        return {{QStringLiteral("Dorje Bell Village"), QRect(3, 7, 28, 15)}};
    }
    if (m_loadedAreaNumber == 2) {
        return {{QStringLiteral("Gale Road Hamlet"), QRect(2, 11, 25, 13)}};
    }
    if (m_loadedAreaNumber == 3) {
        return {{QStringLiteral("Crowroot Wayside Camp"), QRect(7, 14, 17, 12)}};
    }
    if (m_loadedAreaNumber == 4) {
        return {{QStringLiteral("Kiri Pilgrim Camp"), QRect(3, 18, 21, 10)}};
    }
    return {};
}

void OverworldScene::updateTownPresence(int deltaMs)
{
    if (m_townBannerMs > 0) m_townBannerMs = qMax(0, m_townBannerMs - deltaMs);
    const QPoint tile = m_tileMap.tileFromWorldPoint(m_player.center());
    QString town;
    for (const TownZone &zone : townZonesForArea()) {
        if (zone.tileBounds.contains(tile)) {
            town = zone.name;
            break;
        }
    }
    if (town != m_currentTownName) {
        m_currentTownName = town;
        if (!town.isEmpty()) m_townBannerMs = 2600;
    }
}

QPoint OverworldScene::bossSanctumEntranceTile() const
{
    if (m_loadedAreaNumber == 1) {
        return placementFrontApproachTile({QStringLiteral("cave"), QPoint(29, 17),
                                           QSize(4, 3), QPoint(-10, -52)});
    }
    if (m_loadedAreaNumber == 2) return QPoint(28, 7);
    if (m_loadedAreaNumber == 3) {
        return placementFrontApproachTile({QStringLiteral("cave"), QPoint(34, 14),
                                           QSize(4, 3), QPoint(-10, -52)});
    }
    if (m_loadedAreaNumber == 4) return QPoint(18, 9);

    // The procedural realm guarantees a three-tile-wide horizontal road. Move
    // the rift entrance between runs while keeping it reachable.
    const int slot = qMax(0, m_state.bossNumber() - 13) % 4;
    return QPoint(qMin(m_tileMap.mapWidth() - 6, 19 + slot * 4),
                  m_tileMap.mapHeight() / 2);
}

QPoint OverworldScene::ganeshTempleEntranceTile() const
{
    // This is the single walkable doorstep immediately below the temple
    // doorway, not the building footprint itself.
    return QPoint(16, 8);
}

QString OverworldScene::bossSanctumName() const
{
    switch (m_loadedAreaNumber) {
    case 1: return QStringLiteral("Whispering Pine Hollow");
    case 2: return QStringLiteral("Gale-Worn Shrine");
    case 3: return QStringLiteral("Veiled Crowroot Grotto");
    case 4: return QStringLiteral("Kiri's Inner Sanctum");
    case 5: default: return QStringLiteral("Echo Rift Sanctum");
    }
}

int OverworldScene::nearestNpcIndex(double rangePixels) const
{
    int bestIndex = -1;
    double bestDist2 = rangePixels * rangePixels;
    for (int i = 0; i < m_npcs.size(); ++i) {
        const QPointF delta = m_npcs.at(i).center() - m_player.center();
        const double d2 = delta.x() * delta.x() + delta.y() * delta.y();
        if (d2 <= bestDist2) {
            bestDist2 = d2;
            bestIndex = i;
        }
    }
    return bestIndex;
}

int OverworldScene::nearestAnimalIndex(double rangePixels) const
{
    int bestIndex = -1;
    double bestDist2 = rangePixels * rangePixels;
    for (int i = 0; i < m_animals.size(); ++i) {
        const QPointF delta = m_animals.at(i).center() - m_player.center();
        const double distance2 = delta.x() * delta.x() + delta.y() * delta.y();
        if (distance2 <= bestDist2) {
            bestDist2 = distance2;
            bestIndex = i;
        }
    }
    return bestIndex;
}

// ---------------------------------------------------------------------------
// placementsForArea
// ---------------------------------------------------------------------------
// Offset convention (all values in pixels, TileSize = 32):
//
//   pixelOffset.x  — shifts the bounding box left so the sprite is visually
//                    centered over its tile column.  Typically -(sizeTiles.w*16 - 16)
//                    for a 1-tile-wide appearance, or proportionally more for wide sprites.
//
//   pixelOffset.y  — lifts the bounding box upward so the sprite's visual base
//                    sits on the ground of its anchor tile rather than floating above it.
//                    Formula: -(sizeTiles.h * 32 - 32) places the bottom edge at
//                    exactly y = tile.y * 32.  Adjust ± a few pixels per sprite.
//
// Category defaults used below:
//   Buildings  5x4  → (-16, -96)   Buildings  6x5  → (-24, -112)
//   Buildings  4x4  → (-10, -80)   Buildings  3x3  → ( -8,  -56)
//   pine_tree  3x4  → ( -8, -76)   prayer_flag 3x4 → (-12,  -80)
//   stupa      3x4  → ( -8, -70)   cave        4x3 → (-10,  -52)
//   rock_large 3x2  → ( -4, -28)   rock_small  2x2 → (  0,  -16)
//   bush       2x2  → (  0, -14)   flower      2x2 → (  0,  -10)
//   well       3x3  → ( -8, -44)   fountain    3x3 → ( -8,  -48)
//   signpost   2x2  → (  0, -24)   haystack    3x2 → ( -4,  -24)
//   ore_rock   3x2  → ( -4, -20)
// ---------------------------------------------------------------------------
const QVector<OverworldScene::SpritePlacement> &OverworldScene::placementsForArea() const
{
    return m_areaPlacements;
}

QVector<OverworldScene::SpritePlacement> OverworldScene::buildPlacementsForArea() const
{
    QVector<SpritePlacement> p;

    if (m_loadedAreaNumber == 1) {
        // Village area — warm, populated, spread across the full map
        // Buildings on the left/upper quarter, props scattered naturally
        p << SpritePlacement{QStringLiteral("nepali_house"),     QPoint( 4, 10), QSize(5, 4), QPoint(-16,  -96)}
          << SpritePlacement{QStringLiteral("nepali_house"),     QPoint(22,  7), QSize(5, 4), QPoint(-16,  -96)}
          << SpritePlacement{QStringLiteral("mountain_lodge"),   QPoint(10, 14), QSize(6, 5), QPoint(-24, -112)}
          << SpritePlacement{QStringLiteral("small_shrine"),     QPoint(16,  5), QSize(3, 3), QPoint( -8,  -56)}
          << SpritePlacement{QStringLiteral("well"),             QPoint( 8, 20), QSize(3, 3), QPoint( -8,  -44)}
          << SpritePlacement{QStringLiteral("fountain"),         QPoint(20, 14), QSize(3, 3), QPoint( -8,  -48)}
          << SpritePlacement{QStringLiteral("prayer_flag_pole"), QPoint(20,  5), QSize(3, 4), QPoint(-12,  -80)}
          << SpritePlacement{QStringLiteral("prayer_flag_pole"), QPoint(28, 12), QSize(3, 4), QPoint(-12,  -80)}
          << SpritePlacement{QStringLiteral("pine_tree_1"),      QPoint( 2,  5), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_2"),      QPoint( 3, 15), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_3"),      QPoint(30,  8), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("cave"),             QPoint(29, 17), QSize(4, 3), QPoint(-10,  -52)}
          << SpritePlacement{QStringLiteral("bush_flowers"),     QPoint(14, 19), QSize(2, 2), QPoint(  0,  -14)}
          << SpritePlacement{QStringLiteral("bush_berries"),     QPoint(26, 16), QSize(2, 2), QPoint(  0,  -14)}
          << SpritePlacement{QStringLiteral("flower_patch"),     QPoint( 7, 13), QSize(2, 2), QPoint(  0,  -10)}
          << SpritePlacement{QStringLiteral("flower_patch"),     QPoint(24, 20), QSize(2, 2), QPoint(  0,  -10)}
          << SpritePlacement{QStringLiteral("rock_small"),       QPoint(27,  5), QSize(2, 2), QPoint(  0,  -16)}
          << SpritePlacement{QStringLiteral("cave"),             QPoint( 2, 18), QSize(4, 3), QPoint(-10,  -52)}
          << SpritePlacement{QStringLiteral("signpost"),         QPoint(16, 21), QSize(2, 2), QPoint(  0,  -24)};

    } else if (m_loadedAreaNumber == 2) {
        // Mountain pass — sparse and rugged, with a dungeon cave to the east.
        p << SpritePlacement{QStringLiteral("blacksmith_hut"),   QPoint( 5, 14), QSize(5, 4), QPoint(-16,  -96)}
          << SpritePlacement{QStringLiteral("mountain_lodge"),   QPoint(13,  7), QSize(6, 5), QPoint(-24, -112)}
          << SpritePlacement{QStringLiteral("granary"),          QPoint(19, 17), QSize(4, 4), QPoint(-10,  -80)}
          << SpritePlacement{QStringLiteral("small_shrine"),     QPoint(27,  5), QSize(3, 3), QPoint( -8,  -56)}
          << SpritePlacement{QStringLiteral("cave"),             QPoint(30, 15), QSize(4, 3), QPoint(-10,  -52)}
          << SpritePlacement{QStringLiteral("cave"),             QPoint( 2, 18), QSize(4, 3), QPoint(-10,  -52)}
          << SpritePlacement{QStringLiteral("rock_large"),       QPoint(34, 11), QSize(3, 2), QPoint( -4,  -28)}
          << SpritePlacement{QStringLiteral("rock_large"),       QPoint( 9,  9), QSize(3, 2), QPoint( -4,  -28)}
          << SpritePlacement{QStringLiteral("ore_rock"),         QPoint(31, 21), QSize(3, 2), QPoint( -4,  -20)}
          << SpritePlacement{QStringLiteral("pine_tree_3"),      QPoint( 2,  5), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_1"),      QPoint(17,  5), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_2"),      QPoint(29,  5), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("prayer_flag_pole"), QPoint(25,  7), QSize(3, 4), QPoint(-12,  -80)}
          << SpritePlacement{QStringLiteral("prayer_flag_pole"), QPoint( 7,  6), QSize(3, 4), QPoint(-12,  -80)}
          << SpritePlacement{QStringLiteral("haystack"),         QPoint(22, 19), QSize(3, 2), QPoint( -4,  -24)}
          << SpritePlacement{QStringLiteral("signpost"),         QPoint(15, 21), QSize(2, 2), QPoint(  0,  -24)};

    } else if (m_loadedAreaNumber == 3) {
        // Dense forest — heavy tree coverage, mixed rocks and bushes, shaded feel
        p << SpritePlacement{QStringLiteral("pine_tree_1"),      QPoint( 2,  4), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_2"),      QPoint( 6, 12), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_3"),      QPoint(13,  5), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_1"),      QPoint(20, 10), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_2"),      QPoint(27,  6), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_3"),      QPoint(26,  4), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_1"),      QPoint( 3, 21), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_2"),      QPoint( 4,  9), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_3"),      QPoint( 6, 18), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_1"),      QPoint(14, 23), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_2"),      QPoint(16,  8), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_3"),      QPoint(18, 21), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_1"),      QPoint(22,  6), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_2"),      QPoint(27, 24), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_3"),      QPoint(34, 23), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_1"),      QPoint(37, 19), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_2"),      QPoint(37, 14), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_3"),      QPoint(14, 12), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_1"),      QPoint(19, 19), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_2"),      QPoint(27, 19), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_3"),      QPoint( 7,  5), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("cave"),             QPoint(34, 14), QSize(4, 3), QPoint(-10,  -52)}
          << SpritePlacement{QStringLiteral("cave"),             QPoint(23, 17), QSize(4, 3), QPoint(-10,  -52)}
          << SpritePlacement{QStringLiteral("stupa"),            QPoint(28, 12), QSize(3, 4), QPoint( -8,  -70)}
          << SpritePlacement{QStringLiteral("rock_large"),       QPoint(17, 14), QSize(3, 2), QPoint( -4,  -28)}
          << SpritePlacement{QStringLiteral("rock_small"),       QPoint( 9, 18), QSize(2, 2), QPoint(  0,  -16)}
          << SpritePlacement{QStringLiteral("rock_small"),       QPoint(31, 21), QSize(2, 2), QPoint(  0,  -16)}
          << SpritePlacement{QStringLiteral("bush_berries"),     QPoint(11,  6), QSize(2, 2), QPoint(  0,  -14)}
          << SpritePlacement{QStringLiteral("bush_flowers"),     QPoint(16, 20), QSize(2, 2), QPoint(  0,  -14)}
          << SpritePlacement{QStringLiteral("flower_patch"),     QPoint( 8,  5), QSize(2, 2), QPoint(  0,  -10)}
          << SpritePlacement{QStringLiteral("flower_patch"),     QPoint(24, 22), QSize(2, 2), QPoint(  0,  -10)}
          << SpritePlacement{QStringLiteral("signpost"),         QPoint(21, 21), QSize(2, 2), QPoint(  0,  -24)};

    } else if (m_loadedAreaNumber == 4) {
        // Frozen peak — grand temple, minimal vegetation, ice rocks and lone trees
        p << SpritePlacement{QStringLiteral("pagoda_temple"),    QPoint(15,  4), QSize(6, 6), QPoint(-24, -128)}
          << SpritePlacement{QStringLiteral("small_shrine"),     QPoint(29,  8), QSize(3, 3), QPoint( -8,  -56)}
          << SpritePlacement{QStringLiteral("small_shrine"),     QPoint( 4, 20), QSize(3, 3), QPoint( -8,  -56)}
          << SpritePlacement{QStringLiteral("prayer_flag_pole"), QPoint(25,  7), QSize(3, 4), QPoint(-12,  -80)}
          << SpritePlacement{QStringLiteral("prayer_flag_pole"), QPoint(11,  6), QSize(3, 4), QPoint(-12,  -80)}
          << SpritePlacement{QStringLiteral("stupa"),            QPoint(21, 11), QSize(3, 4), QPoint( -8,  -70)}
          << SpritePlacement{QStringLiteral("cave"),             QPoint(32, 18), QSize(4, 3), QPoint(-10,  -52)}
          << SpritePlacement{QStringLiteral("rock_large"),       QPoint(32,  9), QSize(3, 2), QPoint( -4,  -28)}
          << SpritePlacement{QStringLiteral("rock_large"),       QPoint( 5,  8), QSize(3, 2), QPoint( -4,  -28)}
          << SpritePlacement{QStringLiteral("ore_rock"),         QPoint( 2, 21), QSize(3, 2), QPoint( -4,  -20)}
          << SpritePlacement{QStringLiteral("pine_tree_1"),      QPoint( 4, 14), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_3"),      QPoint(30, 21), QSize(3, 4), QPoint( -8,  -76)};

    } else {
        // Beyond — mystery, minimal dressing
        p << SpritePlacement{QStringLiteral("pagoda_temple"),    QPoint( 7,  6), QSize(6, 6), QPoint(-24, -128)}
          << SpritePlacement{QStringLiteral("small_shrine"),     QPoint(30,  7), QSize(3, 3), QPoint( -8,  -56)}
          << SpritePlacement{QStringLiteral("stupa"),            QPoint(16,  7), QSize(3, 4), QPoint( -8,  -70)}
          << SpritePlacement{QStringLiteral("stupa"),            QPoint(29, 20), QSize(3, 4), QPoint( -8,  -70)}
          << SpritePlacement{QStringLiteral("prayer_flag_pole"), QPoint(13, 11), QSize(3, 4), QPoint(-12,  -80)}
          << SpritePlacement{QStringLiteral("prayer_flag_pole"), QPoint(34, 19), QSize(3, 4), QPoint(-12,  -80)}
          << SpritePlacement{QStringLiteral("rock_large"),       QPoint(22,  5), QSize(3, 2), QPoint( -4,  -28)}
          << SpritePlacement{QStringLiteral("rock_large"),       QPoint(11, 20), QSize(3, 2), QPoint( -4,  -28)}
          << SpritePlacement{QStringLiteral("cave"),             bossSanctumEntranceTile() - QPoint(1, 2), QSize(4, 3), QPoint(-10,  -52)}
          << SpritePlacement{QStringLiteral("pine_tree_2"),      QPoint( 2, 18), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("pine_tree_1"),      QPoint(33, 15), QSize(3, 4), QPoint( -8,  -76)}
          << SpritePlacement{QStringLiteral("flower_patch"),     QPoint(15, 18), QSize(2, 2), QPoint(  0,  -10)}
          << SpritePlacement{QStringLiteral("bush_flowers"),     QPoint(25,  7), QSize(2, 2), QPoint(  0,  -14)};
    }

    appendBiomeDecorations(p);
    return p;
}

void OverworldScene::appendBiomeDecorations(QVector<SpritePlacement> &placements) const
{
    const auto isTravelSurface = [this](int tileId) {
        if (tileId == TileMap::ExitTile) return true;
        switch (m_loadedAreaNumber) {
        case 1:
            return tileId == TileMap::DirtTile || tileId == TileMap::StonePathTile
                   || tileId == TileMap::TempleFloorTile;
        case 2:
            return tileId == TileMap::DirtTile || tileId == TileMap::StonePathTile;
        case 3:
            return tileId == TileMap::DirtTile || tileId == TileMap::StonePathTile
                   || tileId == TileMap::CaveFloorTile;
        case 4:
            return tileId == TileMap::MountainPathTile || tileId == TileMap::StonePathTile
                   || tileId == TileMap::TempleFloorTile;
        case 5:
        default:
            return tileId == TileMap::StonePathTile;
        }
    };

    const auto nearTravelSurface = [this, &isTravelSurface](const QPoint &tile, int radius) {
        for (int dy = -radius; dy <= radius; ++dy) {
            for (int dx = -radius; dx <= radius; ++dx) {
                if (isTravelSurface(m_tileMap.tileAt(tile.x() + dx, tile.y() + dy))) {
                    return true;
                }
            }
        }
        return false;
    };

    const auto nearReservedObject = [this, &placements](const QPoint &tile, bool blocking) {
        const QPoint worldCenter(tile.x() * TileMap::TileSize + TileMap::TileSize / 2,
                                 tile.y() * TileMap::TileSize + TileMap::TileSize / 2);
        const int padding = blocking ? 42 : 12;
        for (const SpritePlacement &placement : placements) {
            if (placementWorldTarget(placement).adjusted(-padding, -padding, padding, padding)
                    .contains(worldCenter)) {
                return true;
            }
        }
        for (const NPC &npc : m_npcs) {
            const QPoint npcTile = npc.tilePosition();
            if (qAbs(npcTile.x() - tile.x()) <= 2
                && qAbs(npcTile.y() - tile.y()) <= 2) {
                return true;
            }
        }
        const QPoint spawn = m_tileMap.spawnTile();
        const QPoint exit = m_tileMap.exitTile();
        return (qAbs(spawn.x() - tile.x()) <= 3 && qAbs(spawn.y() - tile.y()) <= 3)
               || (qAbs(exit.x() - tile.x()) <= 3 && qAbs(exit.y() - tile.y()) <= 3);
    };

    const auto makePlacement = [](const QString &key, const QPoint &tile) {
        if (key.startsWith(QStringLiteral("pine_tree"))) {
            return SpritePlacement{key, tile, QSize(3, 4), QPoint(-8, -76)};
        }
        if (key == QStringLiteral("rock_large")) {
            return SpritePlacement{key, tile, QSize(3, 2), QPoint(-4, -28)};
        }
        if (key == QStringLiteral("rock_small")) {
            return SpritePlacement{key, tile, QSize(2, 2), QPoint(0, -16)};
        }
        if (key.startsWith(QStringLiteral("bush_"))) {
            return SpritePlacement{key, tile, QSize(2, 2), QPoint(0, -14)};
        }
        return SpritePlacement{key, tile, QSize(2, 2), QPoint(0, -10)};
    };

    for (int y = 2; y < m_tileMap.mapHeight() - 2; ++y) {
        for (int x = 2; x < m_tileMap.mapWidth() - 2; ++x) {
            const QPoint tile(x, y);
            const int tileId = m_tileMap.tileAt(x, y);
            if (m_tileMap.isBlockedTile(tileId) || isTravelSurface(tileId)) continue;

            const int roll = static_cast<int>(terrainDecorationHash(
                                                   x, y, m_loadedAreaNumber,
                                                   m_state.bossNumber()) % 1000);
            const int cluster = static_cast<int>(terrainDecorationHash(
                                                      x / 4, y / 4,
                                                      m_loadedAreaNumber, 83) % 100);
            const QString key = biomeDecorationKey(m_loadedAreaNumber, tileId,
                                                   roll, cluster, x, y);

            if (key.isEmpty()) continue;
            const bool blocking = placementShouldBlock(key);
            if (blocking && nearTravelSurface(tile, 2)) continue;
            if (nearReservedObject(tile, blocking)) continue;
            placements.append(makePlacement(key, tile));
        }
    }
}

QRect OverworldScene::placementWorldTarget(const SpritePlacement &placement) const
{
    const QRect worldBox(placement.tile.x() * TileMap::TileSize + placement.pixelOffset.x(),
                         placement.tile.y() * TileMap::TileSize + placement.pixelOffset.y(),
                         placement.sizeTiles.width() * TileMap::TileSize,
                         placement.sizeTiles.height() * TileMap::TileSize);
    const QPixmap sprite = m_worldSprites.value(placement.key);
    if (sprite.isNull()) return worldBox;

    QSize drawSize = sprite.size();
    drawSize.scale(worldBox.size(), Qt::KeepAspectRatio);
    return QRect(worldBox.left() + (worldBox.width() - drawSize.width()) / 2,
                 worldBox.bottom() - drawSize.height() + 1,
                 drawSize.width(), drawSize.height());
}

QPoint OverworldScene::placementFrontApproachTile(const SpritePlacement &placement) const
{
    const QRect target = placementWorldTarget(placement);
    const int centerTileX = qFloor(target.center().x() / static_cast<double>(TileMap::TileSize));
    const int bottomTileY = qFloor(target.bottom() / static_cast<double>(TileMap::TileSize));
    // Entrances face south: interaction happens on the first complete tile
    // below the visible sprite, never inside its artwork.
    return QPoint(centerTileX, bottomTileY + 1);
}

// ---------------------------------------------------------------------------
// drawClouds
// ---------------------------------------------------------------------------
// Three rows at distinct scroll speeds (prime-ratio divisors 3, 5, 7) so they
// never lock into a repeating visual cycle.  The foreground row (row 0) scrolls
// fastest and is drawn at a lower screen Y, giving proper parallax depth.
void OverworldScene::drawClouds(QPainter &painter, const QSize &viewportSize) const
{
    painter.save();
    painter.setOpacity(m_loadedAreaNumber == 4 ? 0.28 : 0.52);

    const QStringList keys{
        QStringLiteral("cloud_1"), QStringLiteral("cloud_2"), QStringLiteral("cloud_3"),
        QStringLiteral("cloud_4"), QStringLiteral("cloud_5"), QStringLiteral("cloud_6")
    };

    // {screenY, scrollDivisor, cloudWidthBase, cloudWidthVariance, spacing}
    struct LayerDef { int y; int div; int wBase; int wVar; int spacing; };
    const LayerDef layers[3] = {
        { 18,  3, 130, 50, 220 },   // fast, small, near
        { 68,  5, 170, 40, 260 },   // medium
        {112,  7, 200, 30, 300 }    // slow, large, far
    };

    for (int row = 0; row < 3; ++row) {
        const LayerDef &L = layers[row];
        // Each layer scrolls at its own speed derived from m_cloudScrollPx
        int scroll = (m_cloudScrollPx / L.div) % (L.wBase + L.spacing);
        int x = -scroll - (L.wBase + L.wVar);
        int idx = row * 2;
        while (x < viewportSize.width() + (L.wBase + L.wVar)) {
            const QPixmap cloud = m_worldSprites.value(keys.at(idx % keys.size()));
            if (!cloud.isNull()) {
                const int w = L.wBase + (idx % 3) * (L.wVar / 3);
                const int h = static_cast<int>(cloud.height() * (w / static_cast<double>(cloud.width())));
                const int yOff = (idx % 2) * 14;
                painter.drawPixmap(QRect(x, L.y + yOff, w, h), cloud);
            }
            x += L.spacing + (idx % 3) * 30;
            ++idx;
        }
    }

    painter.restore();
}

void OverworldScene::applyDecorationCollision()
{
    const QVector<SpritePlacement> placements = placementsForArea();
    const QPoint spawn = m_tileMap.spawnTile();
    const QPoint exit  = m_tileMap.exitTile();
    m_tileMap.clearDecorationCollision();

    for (const SpritePlacement &sp : placements) {
        if (!placementShouldBlock(sp.key)) continue;

        const QPixmap sprite = m_worldSprites.value(sp.key);
        if (sprite.isNull()) continue;
        const QRect worldTarget = placementWorldTarget(sp);
        const bool isCave = sp.key == QStringLiteral("cave");
        const int footprintHeight = isCave
                                        ? worldTarget.height()
                                        : qMax(TileMap::TileSize, worldTarget.height() / 4);
        const QRect footprint(worldTarget.left(), worldTarget.bottom() - footprintHeight + 1,
                              worldTarget.width(), footprintHeight);
        const int left = qFloor(footprint.left() / static_cast<double>(TileMap::TileSize));
        const int right = qFloor(footprint.right() / static_cast<double>(TileMap::TileSize));
        const int top = qFloor(footprint.top() / static_cast<double>(TileMap::TileSize));
        const int bottom = qFloor(footprint.bottom() / static_cast<double>(TileMap::TileSize));
        const QImage image = sprite.toImage().convertToFormat(QImage::Format_ARGB32);
        for (int y = top; y <= bottom; ++y) {
            for (int x = left; x <= right; ++x) {
                const QPoint tile(x, y);
                if (tile == spawn || tile == exit) continue;
                const int current = m_tileMap.tileAt(x, y);
                if (current == TileMap::ExitTile || current == TileMap::WaterTile || current == TileMap::CliffTile) continue;
                const int centerX = qFloor(worldTarget.center().x()
                                           / static_cast<double>(TileMap::TileSize));
                const bool narrowBase = sp.key == QStringLiteral("rock_small")
                                        || sp.key == QStringLiteral("signpost")
                                        || sp.key == QStringLiteral("prayer_flag_pole");
                const bool hitsNarrowBase = !narrowBase || (y == bottom && x == centerX);
                if (!hitsNarrowBase) continue;

                // Match collision to pixels that are actually visible at the
                // object's base. The previous bounding-box footprint blocked
                // transparent parts of trees, buildings, caves, and rocks,
                // making ordinary-looking road tiles behave like walls.
                const QRect tileRect(x * TileMap::TileSize, y * TileMap::TileSize,
                                     TileMap::TileSize, TileMap::TileSize);
                const QRect sampleRect = tileRect.intersected(footprint).intersected(worldTarget);
                int samples = 0;
                int opaqueSamples = 0;
                for (int py = sampleRect.top(); py <= sampleRect.bottom(); py += 2) {
                    for (int px = sampleRect.left(); px <= sampleRect.right(); px += 2) {
                        const int sx = qBound(0, (px - worldTarget.left()) * image.width()
                                                   / qMax(1, worldTarget.width()), image.width() - 1);
                        const int sy = qBound(0, (py - worldTarget.top()) * image.height()
                                                   / qMax(1, worldTarget.height()), image.height() - 1);
                        ++samples;
                        if (qAlpha(image.pixel(sx, sy)) > 32) ++opaqueSamples;
                    }
                }
                if (opaqueSamples >= qMax(2, samples / 20)) {
                    m_tileMap.addDecorationCollision(tile, true);
                }
            }
        }
    }

    // Clear actual interaction space after scenery footprints are applied.
    // Previously the area-2/3 bosses shared cave entrances and the regional
    // quest objects were buried inside ore/stupa/cave collision footprints.
    // Only clear the authored standing tile. Clearing a radius here used to
    // erase nearby scenery collision too, so players could walk through the
    // visible sides of caves, shrines, trees, and buildings.
    for (const NPC &npc : m_npcs) clearInteractionArea(npc.tilePosition(), 0);
    clearInteractionArea(spawn, 0);
    clearInteractionArea(exit, 0);
    clearInteractionArea(bossSanctumEntranceTile(), 0);
    if (m_loadedAreaNumber == 1) {
        clearInteractionArea(ganeshTempleEntranceTile(), 0);
    }
    if (m_loadedAreaNumber >= 1 && m_loadedAreaNumber <= 4) {
        clearInteractionArea(dungeonEntranceTile(), 0);
    }
    if (m_loadedAreaNumber >= 2 && m_loadedAreaNumber <= 4) {
        clearInteractionArea(m_tileMap.tileFromWorldPoint(regionalQuestObjectPosition()), 0);
    } else if (m_loadedAreaNumber == 1) {
        clearInteractionArea(QPoint(7, 13), 0);
    }
    warnIfSpawnToExitRouteBlocked();
}

void OverworldScene::clearInteractionArea(const QPoint &center, int radius)
{
    const int replacement = m_loadedAreaNumber == 5 ? TileMap::StonePathTile
        : (m_loadedAreaNumber == 4 ? TileMap::SnowTile
           : (m_loadedAreaNumber == 3 ? TileMap::DarkGroundTile
              : (m_loadedAreaNumber == 2 ? TileMap::MountainPathTile : TileMap::DirtTile)));
    for (int y = center.y() - radius; y <= center.y() + radius; ++y) {
        for (int x = center.x() - radius; x <= center.x() + radius; ++x) {
            if (x <= 0 || y <= 0 || x >= m_tileMap.mapWidth() - 1 || y >= m_tileMap.mapHeight() - 1) continue;
            const QPoint tile(x, y);
            m_tileMap.removeDecorationCollision(tile);
            const int current = m_tileMap.tileAt(x, y);
            // Only the authored interaction/approach tile itself may repair bad
            // base terrain. The old radius-wide rewrite punched 5x5 holes in
            // water, cliffs, and cave surroundings.
            if (tile == center && !m_tileMap.hasStructuralDecorationCollision(tile)
                && current != TileMap::ExitTile && m_tileMap.isBlockedTile(current)) {
                m_tileMap.setTileAt(x, y, replacement);
            }
        }
    }
}

void OverworldScene::warnIfSpawnToExitRouteBlocked() const
{
    if (!hasCollisionSafeSpawnToExitRoute()) {
        qWarning() << "No collision-safe spawn-to-exit route in area" << m_loadedAreaNumber;
    }
}

bool OverworldScene::hasCollisionSafeSpawnToExitRoute() const
{
    const QPoint start = m_tileMap.spawnTile();
    const QPoint goal = m_tileMap.exitTile();
    QQueue<QPoint> open;
    QSet<QPoint> visited;
    open.enqueue(start);
    visited.insert(start);
    const QPoint directions[]{QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1)};
    while (!open.isEmpty() && !visited.contains(goal)) {
        const QPoint current = open.dequeue();
        for (const QPoint &direction : directions) {
            const QPoint next = current + direction;
            if (visited.contains(next) || m_tileMap.isBlockedAtTile(next)) continue;
            visited.insert(next);
            open.enqueue(next);
        }
    }
    return visited.contains(goal);
}

bool OverworldScene::ambientActorsAreCollisionSafe() const
{
    return ambientActorCollisionProblem().isEmpty();
}

QString OverworldScene::ambientActorCollisionProblem() const
{
    for (const NPC &npc : m_npcs) {
        if (m_tileMap.collidesWithBlockedTile(npc.collisionRect())) {
            return QStringLiteral("NPC: %1").arg(npc.name());
        }
    }
    for (const AmbientAnimal &animal : m_animals) {
        if (animal.isGrounded() && m_tileMap.collidesWithBlockedTile(animal.collisionRect())) {
            return QStringLiteral("Animal: %1").arg(animal.displayName());
        }
    }
    return QString();
}

bool OverworldScene::requiredInteractionApproachesReachable() const
{
    QQueue<QPoint> open;
    QSet<QPoint> visited;
    open.enqueue(m_tileMap.spawnTile());
    visited.insert(m_tileMap.spawnTile());
    const QPoint directions[]{QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1)};
    while (!open.isEmpty()) {
        const QPoint current = open.dequeue();
        for (const QPoint &direction : directions) {
            const QPoint next = current + direction;
            if (visited.contains(next) || m_tileMap.isBlockedAtTile(next)) continue;
            visited.insert(next);
            open.enqueue(next);
        }
    }

    const auto hasApproach = [&visited](const QPoint &target, int radius) {
        for (const QPoint &tile : visited) {
            if (qAbs(tile.x() - target.x()) <= radius
                && qAbs(tile.y() - target.y()) <= radius) return true;
        }
        return false;
    };
    // Door interactions use one exact tile directly in front of the artwork.
    // The player cannot activate a cave while standing inside or beside it.
    if (!visited.contains(bossSanctumEntranceTile())) return false;
    if (m_loadedAreaNumber >= 1 && m_loadedAreaNumber <= 4
        && !visited.contains(dungeonEntranceTile())) return false;
    if (m_loadedAreaNumber == 1) {
        if (!visited.contains(ganeshTempleEntranceTile()) || !hasApproach(QPoint(7, 13), 1)) return false;
    } else if (m_loadedAreaNumber >= 2 && m_loadedAreaNumber <= 4) {
        if (!hasApproach(m_tileMap.tileFromWorldPoint(regionalQuestObjectPosition()), 1)) return false;
    } else if (m_loadedAreaNumber == 5) {
        const QPoint spawn = m_tileMap.spawnTile();
        if (!hasApproach(spawn + QPoint(1, 0), 1)) return false;
    }
    for (const NPC &npc : m_npcs) {
        if (!hasApproach(npc.tilePosition(), 1)) return false;
    }
    return true;
}

void OverworldScene::drawHud(QPainter &painter, const QSize &viewportSize) const
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    const QColor antiqueGold(185, 151, 88);
    const QColor paleGold(238, 216, 157);
    painter.save();
    painter.scale(0.72, 0.72);
    const QRect hudPanel(14, 14, 430, 142);

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 125));
    painter.drawRoundedRect(hudPanel.translated(3, 5), 9, 9);
    QLinearGradient panelFill(hudPanel.topLeft(), hudPanel.bottomLeft());
    panelFill.setColorAt(0.0, QColor(23, 25, 34, 232));
    panelFill.setColorAt(0.55, QColor(12, 15, 22, 218));
    panelFill.setColorAt(1.0, QColor(7, 9, 14, 226));
    painter.setBrush(panelFill);
    painter.setPen(QPen(antiqueGold, 2));
    painter.drawRoundedRect(hudPanel, 9, 9);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(246, 222, 164, 75), 1));
    painter.drawRoundedRect(hudPanel.adjusted(5, 5, -5, -5), 6, 6);

    // Karmic spirit emblem: an octagonal frame and three linked rings echo
    // the reference HUD without importing another game's artwork.
    const QRect emblemRect(27, 37, 84, 84);
    QPolygon emblemFrame;
    emblemFrame << QPoint(emblemRect.left() + 14, emblemRect.top())
                << QPoint(emblemRect.right() - 14, emblemRect.top())
                << QPoint(emblemRect.right(), emblemRect.top() + 14)
                << QPoint(emblemRect.right(), emblemRect.bottom() - 14)
                << QPoint(emblemRect.right() - 14, emblemRect.bottom())
                << QPoint(emblemRect.left() + 14, emblemRect.bottom())
                << QPoint(emblemRect.left(), emblemRect.bottom() - 14)
                << QPoint(emblemRect.left(), emblemRect.top() + 14);
    QRadialGradient emblemGlow(emblemRect.center(), emblemRect.width() * 0.58);
    const QColor karmaGlow = m_state.karma() < 0 ? QColor(135, 78, 168) : QColor(201, 185, 92);
    emblemGlow.setColorAt(0.0, QColor(karmaGlow.red(), karmaGlow.green(), karmaGlow.blue(), 90));
    emblemGlow.setColorAt(1.0, QColor(5, 8, 12, 245));
    painter.setBrush(emblemGlow);
    painter.setPen(QPen(antiqueGold, 2));
    painter.drawPolygon(emblemFrame);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(233, 213, 139, 185), 2));
    painter.drawEllipse(QRect(emblemRect.center().x() - 24, emblemRect.center().y() - 17, 33, 33));
    painter.drawEllipse(QRect(emblemRect.center().x() - 9, emblemRect.center().y() - 17, 33, 33));
    painter.drawEllipse(QRect(emblemRect.center().x() - 17, emblemRect.center().y() - 3, 33, 33));
    painter.setBrush(karmaGlow);
    painter.setPen(Qt::NoPen);
    painter.drawEllipse(emblemRect.center(), 4, 4);

    painter.setFont(QFont(QStringLiteral("Cinzel"), 11, QFont::DemiBold));
    painter.setPen(QColor(5, 4, 3, 210));
    painter.drawText(QRect(126, 20, 294, 20).translated(1, 2),
                     Qt::AlignLeft | Qt::AlignVCenter, areaName().toUpper());
    painter.setPen(paleGold);
    painter.drawText(QRect(126, 20, 294, 20),
                     Qt::AlignLeft | Qt::AlignVCenter, areaName().toUpper());

    const auto drawStatusBar = [&](const QRect &bar, double ratio, const QColor &fillColor,
                                   const QString &label) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(0, 0, 0, 155));
        painter.drawRect(bar.translated(2, 3));
        QLinearGradient rim(bar.topLeft(), bar.bottomRight());
        rim.setColorAt(0.0, QColor(231, 210, 157));
        rim.setColorAt(0.32, QColor(103, 84, 55));
        rim.setColorAt(0.72, QColor(203, 175, 112));
        rim.setColorAt(1.0, QColor(69, 57, 43));
        painter.setBrush(rim);
        painter.setPen(Qt::NoPen);
        painter.drawRect(bar);
        const QRect channel = bar.adjusted(3, 3, -3, -3);
        painter.fillRect(channel, QColor(20, 22, 27, 235));
        const int fillWidth = qBound(0, qRound(channel.width() * qBound(0.0, ratio, 1.0)),
                                     channel.width());
        if (fillWidth > 0) {
            QLinearGradient liquid(channel.topLeft(), channel.bottomLeft());
            liquid.setColorAt(0.0, fillColor.lighter(132));
            liquid.setColorAt(0.42, fillColor);
            liquid.setColorAt(1.0, fillColor.darker(150));
            painter.fillRect(QRect(channel.left(), channel.top(), fillWidth, channel.height()), liquid);
            painter.fillRect(QRect(channel.left(), channel.top(), fillWidth, 2),
                             QColor(255, 255, 255, 55));
        }
        painter.setFont(QFont(QStringLiteral("Arial"), 8, QFont::Bold));
        painter.setPen(QColor(0, 0, 0, 210));
        painter.drawText(bar.translated(1, 1), Qt::AlignCenter, label);
        painter.setPen(QColor(248, 246, 235));
        painter.drawText(bar, Qt::AlignCenter, label);
    };

    const double hpRatio = static_cast<double>(qMax(0, m_state.playerHp()))
                           / qMax(1, m_state.playerMaxHp());
    const double karmaRatio = qBound(0.0, 0.5 + m_state.karma() / 100.0, 1.0);
    const double darknessRatio = qBound(0.0, m_state.worldDarkness() / 100.0, 1.0);
    drawStatusBar(QRect(126, 43, 294, 17), hpRatio, QColor(153, 43, 39),
                  QStringLiteral("HP  %1 / %2").arg(m_state.playerHp()).arg(m_state.playerMaxHp()));
    drawStatusBar(QRect(126, 64, 294, 17), karmaRatio,
                  m_state.karma() < 0 ? QColor(102, 72, 155) : QColor(50, 112, 145),
                  QStringLiteral("KARMA  %1").arg(m_state.karma()));
    drawStatusBar(QRect(126, 85, 294, 17), darknessRatio, QColor(72, 116, 73),
                  QStringLiteral("DARKNESS  %1").arg(m_state.worldDarkness()));

    const bool utilityUnlocked[] = {
        m_state.upgradeRank(QStringLiteral("Warrior")) > 0 || m_state.hasUtility(QStringLiteral("wind_step")),
        m_state.upgradeRank(QStringLiteral("Guardian")) > 0 || m_state.hasUtility(QStringLiteral("thread_ward")),
        m_state.upgradeRank(QStringLiteral("Shaman")) > 0 || m_state.hasUtility(QStringLiteral("hearth_prayer")),
        m_state.upgradeRank(QStringLiteral("Shaman")) >= 3 || m_state.hasUtility(QStringLiteral("spirit_sight"))
    };
    for (int i = 0; i < 4; ++i) {
        const QRect slot(126 + i * 34, 108, 28, 28);
        painter.setBrush(utilityUnlocked[i] ? QColor(38, 43, 44, 242) : QColor(14, 16, 20, 218));
        painter.setPen(QPen(utilityUnlocked[i] ? antiqueGold : QColor(80, 82, 84), 2));
        painter.drawRect(slot);
        const QColor iconColor = utilityUnlocked[i] ? QColor(226, 216, 170) : QColor(96, 99, 103);
        painter.setPen(QPen(iconColor, 2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        painter.setBrush(QColor(iconColor.red(), iconColor.green(), iconColor.blue(),
                                utilityUnlocked[i] ? 105 : 35));
        if (i == 0) {
            painter.drawLine(slot.left() + 6, slot.bottom() - 7,
                             slot.right() - 7, slot.top() + 7);
            QPolygon arrow;
            arrow << QPoint(slot.right() - 13, slot.top() + 6)
                  << QPoint(slot.right() - 5, slot.top() + 5)
                  << QPoint(slot.right() - 6, slot.top() + 13);
            painter.drawPolygon(arrow);
        } else if (i == 1) {
            QPolygon shield;
            shield << QPoint(slot.center().x(), slot.top() + 5)
                   << QPoint(slot.right() - 6, slot.top() + 9)
                   << QPoint(slot.right() - 8, slot.bottom() - 8)
                   << QPoint(slot.center().x(), slot.bottom() - 4)
                   << QPoint(slot.left() + 7, slot.bottom() - 8)
                   << QPoint(slot.left() + 5, slot.top() + 9);
            painter.drawPolygon(shield);
        } else if (i == 2) {
            QPolygon flame;
            flame << QPoint(slot.center().x(), slot.top() + 4)
                  << QPoint(slot.right() - 6, slot.center().y())
                  << QPoint(slot.center().x() + 4, slot.bottom() - 5)
                  << QPoint(slot.center().x(), slot.bottom() - 3)
                  << QPoint(slot.left() + 6, slot.center().y() + 3)
                  << QPoint(slot.center().x() - 2, slot.top() + 11);
            painter.drawPolygon(flame);
        } else {
            painter.drawEllipse(slot.adjusted(5, 8, -5, -8));
            painter.setBrush(iconColor);
            painter.drawEllipse(slot.center(), 3, 3);
        }
        painter.setBrush(QColor(8, 9, 12, 230));
        painter.setPen(QPen(utilityUnlocked[i] ? paleGold : QColor(105, 105, 108), 1));
        painter.drawEllipse(QPoint(slot.right() - 2, slot.bottom() - 2), 7, 7);
        painter.setFont(QFont(QStringLiteral("Arial"), 7, QFont::Bold));
        painter.drawText(QRect(slot.right() - 9, slot.bottom() - 9, 14, 14),
                         Qt::AlignCenter, QString::number(i + 1));
    }
    painter.setFont(QFont(QStringLiteral("Arial"), 8, QFont::Bold));
    painter.setPen(QColor(214, 218, 220));
    painter.drawText(QRect(271, 108, 146, 14), Qt::AlignRight,
                     QStringLiteral("STR %1   FRAG %2")
                         .arg(m_state.playerStrength()).arg(m_state.spiritFragments()));
    painter.setFont(QFont(QStringLiteral("Arial"), 7));
    painter.setPen(QColor(154, 158, 164));
    painter.drawText(QRect(271, 123, 146, 13), Qt::AlignRight,
                     QStringLiteral("BATTLE UTILITIES"));
    painter.restore();

    const QRect infoPanel(viewportSize.width() - 210, 10, 200, m_loadedAreaNumber == 5 ? 88 : 72);
    painter.setBrush(QColor(8, 11, 17, 210));
    painter.setPen(QPen(antiqueGold, 1));
    painter.drawRoundedRect(infoPanel, 8, 8);
    painter.setFont(QFont(QStringLiteral("Arial"), 8, QFont::Bold));
    painter.setPen(QColor(142, 211, 164));
    painter.drawText(infoPanel.adjusted(9, 6, -7, -35), Qt::AlignLeft | Qt::AlignTop,
                     QStringLiteral("PATH: CLEAR"));
    painter.setFont(QFont(QStringLiteral("Arial"), 8));
    painter.setPen(QColor(210, 215, 222));
    painter.drawText(QRect(infoPanel.left() + 9, infoPanel.top() + 23, infoPanel.width() - 18, 12),
                     Qt::AlignLeft, QStringLiteral("Q  Journal    |    Z / E  Interact"));
    painter.setPen(QColor(142, 147, 155));
    painter.drawText(QRect(infoPanel.left() + 9, infoPanel.top() + 37, infoPanel.width() - 18, 12),
                     Qt::AlignLeft, QStringLiteral("WASD  Move    |    Shift  Focus"));
    painter.setPen(QColor(142, 147, 155));
    painter.drawText(QRect(infoPanel.left() + 9, infoPanel.top() + 51, infoPanel.width() - 18, 12),
                     Qt::AlignLeft, QStringLiteral("F11  Fullscreen    |    F10  Window"));
    if (m_loadedAreaNumber == 5) {
        painter.setPen(QColor(150, 220, 255));
        painter.drawText(QRect(infoPanel.left() + 9, infoPanel.top() + 67,
                               infoPanel.width() - 18, 12), Qt::AlignLeft,
                         QStringLiteral("RUN %1  •  %2").arg(m_state.spiritRunsCompleted() + 1)
                             .arg(m_state.spiritRealmModifier().toUpper()));
    }

    if (m_townBannerMs > 0 && !m_currentTownName.isEmpty()) {
        const int alpha = qBound(0, m_townBannerMs, 700) * 210 / 700;
        const QRect banner(viewportSize.width() / 2 - 140, 130, 280, 40);
        painter.setPen(QPen(QColor(236, 214, 166, alpha), 1));
        painter.setBrush(QColor(20, 17, 14, qMin(185, alpha)));
        painter.drawRoundedRect(banner, 8, 8);
        painter.setPen(QColor(255, 232, 180, alpha));
        painter.setFont(QFont(QStringLiteral("Cinzel"), 12, QFont::DemiBold));
        painter.drawText(banner, Qt::AlignCenter, m_currentTownName);
    }
    painter.restore();
}

void OverworldScene::drawInteractionBubble(QPainter &painter, const QSize &viewportSize) const
{
    const QString text = interactionText();
    if (text.isEmpty()) return;

    painter.save();
    const QRect bubble(viewportSize.width() / 2 - 160, viewportSize.height() - 62, 320, 34);
    painter.setPen(QPen(QColor(255, 245, 210), 2));
    painter.setBrush(QColor(0, 0, 0, 150));
    painter.drawRoundedRect(bubble, 14, 14);
    painter.setPen(Qt::white);
    painter.setFont(QFont(QStringLiteral("Arial"), 10, QFont::Bold));
    painter.drawText(bubble, Qt::AlignCenter, text);
    painter.restore();
}

void OverworldScene::drawKarmaTint(QPainter &painter, const QSize &viewportSize) const
{
    if (m_state.karma() <= -30) {
        painter.fillRect(QRect(QPoint(0, 0), viewportSize), QColor(90, 0, 0, 42));
    } else if (m_state.karma() >= 30) {
        painter.fillRect(QRect(QPoint(0, 0), viewportSize), QColor(255, 230, 170, 22));
    }
}

void OverworldScene::drawTempleInterior(QPainter &painter, const QSize &viewportSize) const
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    QLinearGradient wall(0, 0, 0, viewportSize.height());
    wall.setColorAt(0.0, QColor(24, 16, 22));
    wall.setColorAt(0.52, QColor(48, 29, 25));
    wall.setColorAt(1.0, QColor(15, 11, 14));
    painter.fillRect(QRect(QPoint(0, 0), viewportSize), wall);

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(82, 45, 28));
    painter.drawRect(0, 66, viewportSize.width(), 22);
    painter.setBrush(QColor(174, 105, 42));
    painter.drawRect(0, 72, viewportSize.width(), 5);

    const int centerX = viewportSize.width() / 2;
    QRadialGradient sanctumGlow(QPointF(centerX, 250), 270);
    sanctumGlow.setColorAt(0.0, QColor(255, 188, 72, 92));
    sanctumGlow.setColorAt(0.45, QColor(178, 77, 30, 30));
    sanctumGlow.setColorAt(1.0, QColor(0, 0, 0, 0));
    painter.fillRect(QRect(80, 70, viewportSize.width() - 160, 420), sanctumGlow);

    painter.setBrush(QColor(51, 31, 29));
    painter.setPen(QPen(QColor(177, 111, 48), 4));
    painter.drawRoundedRect(QRect(centerX - 184, 102, 368, 350), 22, 22);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(239, 180, 79, 105), 2));
    painter.drawRoundedRect(QRect(centerX - 169, 117, 338, 320), 17, 17);

    painter.setPen(Qt::NoPen);
    for (int x : {54, viewportSize.width() - 96}) {
        painter.setBrush(QColor(76, 41, 31));
        painter.drawRect(x, 80, 42, viewportSize.height() - 136);
        painter.setBrush(QColor(139, 78, 38));
        painter.drawRect(x - 9, 80, 60, 15);
        painter.drawRect(x - 9, viewportSize.height() - 71, 60, 15);
        painter.setPen(QPen(QColor(211, 144, 61, 120), 2));
        painter.drawLine(x + 11, 104, x + 11, viewportSize.height() - 82);
        painter.setPen(Qt::NoPen);
    }

    QPolygon floor;
    floor << QPoint(0, viewportSize.height())
          << QPoint(viewportSize.width(), viewportSize.height())
          << QPoint(viewportSize.width() - 105, 418)
          << QPoint(105, 418);
    painter.setBrush(QColor(32, 25, 26));
    painter.drawPolygon(floor);
    painter.setPen(QPen(QColor(108, 72, 48, 75), 1));
    for (int y = 438; y < viewportSize.height(); y += 32) {
        painter.drawLine(0, y, viewportSize.width(), y);
    }

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(104, 55, 31));
    painter.drawRoundedRect(QRect(centerX - 145, 397, 290, 48), 8, 8);
    painter.setBrush(QColor(196, 123, 43));
    painter.drawRect(centerX - 153, 397, 306, 9);

    const QPixmap idol = m_worldSprites.value(QStringLiteral("ganesha_idol"));
    if (!idol.isNull()) {
        QSize idolSize = idol.size();
        idolSize.scale(QSize(250, 285), Qt::KeepAspectRatio);
        const QRect idolRect(centerX - idolSize.width() / 2,
                             397 - idolSize.height(), idolSize.width(), idolSize.height());
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.drawPixmap(idolRect, idol);
    }

    for (int x : {centerX - 205, centerX + 205}) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(238, 143, 42));
        painter.drawEllipse(QRect(x - 8, 390, 16, 10));
        painter.setBrush(QColor(255, 224, 109, 210));
        painter.drawEllipse(QRect(x - 3, 378, 6, 15));
    }

    painter.setPen(QColor(244, 195, 100));
    painter.setFont(QFont(QStringLiteral("Cinzel"), 16, QFont::DemiBold));
    painter.drawText(QRect(0, 20, viewportSize.width(), 32), Qt::AlignCenter,
                     QStringLiteral("GANESH TEMPLE"));

    const QRect blessingPanel(centerX - 245, viewportSize.height() - 70, 490, 42);
    painter.setBrush(QColor(10, 11, 16, 225));
    painter.setPen(QPen(QColor(211, 148, 58), 2));
    painter.drawRoundedRect(blessingPanel, 8, 8);
    painter.setPen(QColor(238, 226, 198));
    painter.setFont(QFont(QStringLiteral("Georgia"), 10, QFont::Bold));
    painter.drawText(blessingPanel, Qt::AlignCenter,
                     QStringLiteral("Blessing received — health restored     Z / Esc: leave temple"));

    const QRect upgradePanel(18, 108, 222, 137);
    painter.setBrush(QColor(9, 11, 17, 225));
    painter.setPen(QPen(QColor(191, 126, 48), 2));
    painter.drawRoundedRect(upgradePanel, 8, 8);
    painter.setPen(QColor(244, 195, 100));
    painter.setFont(QFont(QStringLiteral("Cinzel"), 7, QFont::DemiBold));
    painter.drawText(upgradePanel.adjusted(10, 6, -10, -86), Qt::AlignCenter,
                     QStringLiteral("SHRINE UPGRADES — %1 fragments").arg(m_state.spiritFragments()));
    painter.setPen(QColor(224, 224, 214));
    painter.setFont(QFont(QStringLiteral("Georgia"), 8));
    const QStringList paths{QStringLiteral("Warrior"), QStringLiteral("Shaman"), QStringLiteral("Guardian")};
    for (int i = 0; i < paths.size(); ++i) {
        const QString &path = paths.at(i);
        const int rank = m_state.upgradeRank(path);
        const QString cost = rank >= 5 ? QStringLiteral("MAX") : QStringLiteral("cost %1").arg(m_state.upgradeCost(path));
        painter.drawText(QRect(upgradePanel.left() + 12, upgradePanel.top() + 34 + i * 23,
                               upgradePanel.width() - 24, 18), Qt::AlignLeft | Qt::AlignVCenter,
                         QStringLiteral("%1  %2  rank %3  (%4)").arg(i + 1).arg(path).arg(rank).arg(cost));
    }
    painter.setPen(QColor(238, 198, 117));
    painter.drawText(QRect(upgradePanel.left() + 12, upgradePanel.bottom() - 27,
                           upgradePanel.width() - 24, 18), Qt::AlignLeft | Qt::AlignVCenter,
                     QStringLiteral("4  Equip: %1")
                         .arg(m_state.equippedRelic().isEmpty() ? QStringLiteral("None") : m_state.equippedRelic()));
    painter.restore();
}

void OverworldScene::drawQuestObjects(QPainter &painter) const
{
    const bool offeringActive = m_loadedAreaNumber == 1 && m_state.sideQuestStage(TempleOfferingQuestId) == 1;
    const QString treasureId = QStringLiteral("spirit_treasure_%1").arg(m_state.bossNumber());
    const bool treasureActive = m_loadedAreaNumber == 5 && m_state.sideQuestStage(treasureId) == 0;
    const bool regionalActive = m_loadedAreaNumber >= 2 && m_loadedAreaNumber <= 4
                                && m_state.sideQuestStage(regionalQuestId()) == 1;
    QString questGiverName;
    int giverStage = -1;
    if (m_loadedAreaNumber == 1) {
        questGiverName = QStringLiteral("Herbalist Pema");
        giverStage = m_state.sideQuestStage(TempleOfferingQuestId) == 0 ? 0 : -1;
    } else if (m_loadedAreaNumber >= 2 && m_loadedAreaNumber <= 4) {
        const QStringList givers{QStringLiteral("Blacksmith Birkha"), QStringLiteral("Herbalist Pema"),
                                 QStringLiteral("Grandmother Maya")};
        questGiverName = givers.at(m_loadedAreaNumber - 2);
        giverStage = m_state.sideQuestStage(regionalQuestId());
    }


    if (m_loadedAreaNumber == 1 && m_state.sideQuestStage(TempleOfferingQuestId) == 2) {
        const QPointF marker = QPointF(16.5 * TileMap::TileSize, 8.5 * TileMap::TileSize)
                               - m_player.cameraOffset() + QPointF(0, -58);
        const int pulse = 3 + static_cast<int>(qRound(qSin(m_cloudScrollPx / 20.0) * 3.0));
        painter.save();
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(255, 201, 54, 48));
        painter.drawEllipse(marker, 22 + pulse, 22 + pulse);
        painter.setBrush(QColor(42, 27, 13, 236));
        painter.setPen(QPen(QColor(255, 211, 78), 3));
        painter.drawEllipse(marker, 18, 18);
        painter.setPen(QColor(255, 229, 139));
        painter.setFont(QFont(QStringLiteral("Georgia"), 17, QFont::Bold));
        painter.drawText(QRectF(marker.x() - 18, marker.y() - 18, 36, 36), Qt::AlignCenter, QStringLiteral("?"));
        painter.setBrush(QColor(40, 25, 13, 225));
        painter.setPen(QColor(255, 239, 183));
        const QRectF label(marker.x() - 61, marker.y() - 42, 122, 19);
        painter.drawRoundedRect(label, 6, 6);
        painter.setFont(QFont(QStringLiteral("Cinzel"), 6, QFont::DemiBold));
        painter.drawText(label, Qt::AlignCenter, QStringLiteral("RETURN TO GANESH"));
        painter.restore();
    }

    // A large gold badge identifies both available quests (!) and objectives
    // ready to turn in (?) before the player happens to walk near the NPC.
    if (!questGiverName.isEmpty() && (giverStage == 0 || giverStage == 2)) {
        for (const NPC &npc : m_npcs) {
            if (npc.name() != questGiverName) continue;
            const QPointF marker = npc.center() - m_player.cameraOffset() + QPointF(0, -47);
            const int pulse = 3 + static_cast<int>(qRound(qSin(m_cloudScrollPx / 20.0) * 3.0));
            painter.save();
            painter.setRenderHint(QPainter::Antialiasing, true);
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(255, 201, 54, 48));
            painter.drawEllipse(marker, 21 + pulse, 21 + pulse);
            painter.setBrush(QColor(42, 27, 13, 236));
            painter.setPen(QPen(QColor(255, 211, 78), 3));
            painter.drawEllipse(marker, 17, 17);
            painter.setPen(QColor(255, 229, 139));
            painter.setFont(QFont(QStringLiteral("Georgia"), 18, QFont::Bold));
            painter.drawText(QRectF(marker.x() - 17, marker.y() - 18, 34, 35), Qt::AlignCenter,
                             giverStage == 2 ? QStringLiteral("?") : QStringLiteral("!"));
            painter.restore();
            break;
        }
    }

    if (!offeringActive && !treasureActive && !regionalActive) return;

    const QPoint spawn = m_tileMap.spawnTile();
    const QPointF worldCenter = offeringActive
        ? QPointF(7.5 * TileMap::TileSize, 13.5 * TileMap::TileSize)
        : (regionalActive ? regionalQuestObjectPosition()
                          : QPointF((spawn.x() + 1.5) * TileMap::TileSize, (spawn.y() + 0.5) * TileMap::TileSize));
    const QPointF screenCenter = worldCenter - m_player.cameraOffset();
    const int pulse = 5 + static_cast<int>(qRound(qSin(m_cloudScrollPx / 18.0) * 4.0));
    const QRect basket(static_cast<int>(qRound(screenCenter.x())) - 18,
                       static_cast<int>(qRound(screenCenter.y())) - 14, 36, 28);

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    QLinearGradient beam(screenCenter.x(), screenCenter.y() - 92, screenCenter.x(), screenCenter.y() + 18);
    beam.setColorAt(0.0, QColor(255, 216, 91, 0));
    beam.setColorAt(0.4, QColor(255, 205, 73, 76));
    beam.setColorAt(1.0, QColor(255, 180, 35, 8));
    painter.setBrush(beam);
    painter.drawPolygon(QPolygonF{QPointF(screenCenter.x() - 15, screenCenter.y() + 20),
                                  QPointF(screenCenter.x() - 5, screenCenter.y() - 92),
                                  QPointF(screenCenter.x() + 5, screenCenter.y() - 92),
                                  QPointF(screenCenter.x() + 15, screenCenter.y() + 20)});
    painter.setBrush(QColor(255, 199, 55, 34));
    painter.drawEllipse(basket.adjusted(-18 - pulse, -18 - pulse, 18 + pulse, 18 + pulse));
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255, 221, 112, 220), 3));
    painter.drawEllipse(basket.adjusted(-10 - pulse / 2, -8 - pulse / 2, 10 + pulse / 2, 8 + pulse / 2));
    painter.setPen(QPen(treasureActive ? QColor(76, 173, 224)
                                       : (regionalActive ? QColor(228, 188, 76) : QColor(109, 61, 27)), 3));
    painter.setBrush(treasureActive ? QColor(47, 97, 151)
                                     : (regionalActive ? QColor(93, 74, 54) : QColor(190, 112, 42)));
    painter.drawRoundedRect(basket.adjusted(2, 7, -2, 0), 4, 4);
    painter.drawArc(basket.adjusted(6, 0, -6, -3), 0, 180 * 16);
    painter.setPen(Qt::NoPen);
    painter.setBrush(treasureActive ? QColor(123, 225, 255) : QColor(245, 171, 46));
    for (const QPoint &offset : {QPoint(-8, 5), QPoint(0, 2), QPoint(8, 5)}) {
        painter.drawEllipse(basket.center() + offset, 4, 4);
    }
    painter.setPen(QColor(34, 24, 11));
    painter.setBrush(QColor(255, 205, 72));
    painter.drawEllipse(QPointF(screenCenter.x(), screenCenter.y() - 39), 15, 15);
    painter.setFont(QFont(QStringLiteral("Georgia"), 19, QFont::Bold));
    painter.drawText(QRectF(screenCenter.x() - 15, screenCenter.y() - 55, 30, 31), Qt::AlignCenter, QStringLiteral("!"));
    painter.setPen(QColor(255, 239, 183));
    painter.setBrush(QColor(40, 25, 13, 225));
    const QRectF label(screenCenter.x() - 55, screenCenter.y() - 83, 110, 22);
    painter.drawRoundedRect(label, 7, 7);
    painter.setFont(QFont(QStringLiteral("Cinzel"), 7, QFont::DemiBold));
    painter.drawText(label, Qt::AlignCenter, treasureActive ? QStringLiteral("TREASURE") : QStringLiteral("QUEST OBJECTIVE"));
    painter.restore();
}

void OverworldScene::drawDungeonInterior(QPainter &painter, const QSize &viewportSize) const
{
    const int area = qBound(1, m_loadedAreaNumber, 4);
    const QVector<QColor> tones{QColor(104, 73, 48), QColor(126, 59, 35),
                                QColor(54, 67, 58), QColor(57, 82, 112)};
    const QStringList names{QStringLiteral("Echo Cave"), QStringLiteral("Ember Ruin"),
                            QStringLiteral("Crowroot Shrine"), QStringLiteral("Glacier Temple")};
    const QColor tone = tones.at(area - 1);
    painter.save();
    QLinearGradient bg(0, 0, 0, viewportSize.height());
    bg.setColorAt(0.0, QColor(tone.red() / 3, tone.green() / 3, tone.blue() / 3));
    bg.setColorAt(1.0, QColor(5, 7, 11));
    painter.fillRect(QRect(QPoint(0, 0), viewportSize), bg);

    painter.setPen(QPen(QColor(tone.red() + 70, tone.green() + 55, tone.blue() + 35, 150), 3));
    painter.setBrush(QColor(12, 14, 18, 230));
    painter.drawRoundedRect(QRect(74, 72, viewportSize.width() - 148, viewportSize.height() - 148), 18, 18);
    painter.setPen(QPen(QColor(255, 255, 255, 28), 1));
    for (int x = 100; x < viewportSize.width() - 80; x += 42) painter.drawLine(x, 100, x, viewportSize.height() - 102);
    for (int y = 110; y < viewportSize.height() - 90; y += 38) painter.drawLine(92, y, viewportSize.width() - 92, y);

    painter.setPen(QColor(239, 197, 111));
    painter.setFont(QFont(QStringLiteral("Cinzel"), 18, QFont::DemiBold));
    painter.drawText(QRect(0, 22, viewportSize.width(), 36), Qt::AlignCenter, names.at(area - 1));

    const QRect switchRect(135, 245, 110, 76);
    painter.setBrush(m_dungeonSwitchActive ? QColor(77, 157, 98) : QColor(64, 61, 63));
    painter.setPen(QPen(m_dungeonSwitchActive ? QColor(140, 242, 163) : QColor(173, 151, 118), 3));
    painter.drawRoundedRect(switchRect, 8, 8);
    painter.setFont(QFont(QStringLiteral("Cinzel"), 8, QFont::DemiBold));
    painter.setPen(QColor(239, 232, 210));
    painter.drawText(switchRect, Qt::AlignCenter,
                     m_dungeonSwitchActive ? QStringLiteral("SWITCH ON") : QStringLiteral("PRESS Z\nSWITCH"));

    const QRect gateRect(viewportSize.width() - 280, 156, 150, 238);
    painter.setBrush(m_dungeonSwitchActive ? QColor(70, 39, 29, 130) : QColor(18, 19, 24));
    painter.setPen(QPen(m_dungeonSwitchActive ? QColor(226, 144, 61) : QColor(105, 110, 120), 4));
    painter.drawRoundedRect(gateRect, 13, 13);
    painter.setPen(QColor(228, 219, 195));
    painter.setFont(QFont(QStringLiteral("Cinzel"), 9, QFont::DemiBold));
    painter.drawText(gateRect.adjusted(12, 12, -12, -12), Qt::AlignCenter | Qt::TextWordWrap,
                     m_dungeonSwitchActive ? QStringLiteral("MINIBOSS GATE OPEN\n\nPress Z to confront")
                                           : QStringLiteral("SEALED MINIBOSS GATE\n\nActivate the obvious switch"));

    painter.setPen(QColor(184, 188, 192));
    painter.setFont(QFont(QStringLiteral("Georgia"), 9));
    painter.drawText(QRect(0, viewportSize.height() - 55, viewportSize.width(), 24), Qt::AlignCenter,
                     QStringLiteral("No puzzle: switch first, miniboss second. Esc leaves the dungeon."));
    painter.restore();
}

void OverworldScene::drawBossSanctum(QPainter &painter, const QSize &viewportSize) const
{
    const BossDefinition boss = bossDefinitionForNumber(m_state.bossNumber());
    const QVector<QColor> tones{QColor(62, 91, 68), QColor(119, 78, 42),
                                QColor(49, 77, 68), QColor(67, 103, 145),
                                QColor(79, 60, 125)};
    const QColor tone = tones.at(qBound(1, m_loadedAreaNumber, 5) - 1);
    const double phase = m_sanctumAnimationMs / 700.0;
    const double pulse = (qSin(phase) + 1.0) * 0.5;
    const int floatOffset = qRound(qSin(phase * 0.72) * 5.0);

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    QLinearGradient background(0, 0, 0, viewportSize.height());
    background.setColorAt(0.0, tone.darker(310));
    background.setColorAt(0.58, tone.darker(190));
    background.setColorAt(1.0, QColor(4, 6, 10));
    painter.fillRect(QRect(QPoint(0, 0), viewportSize), background);

    QRadialGradient chamberGlow(QPointF(viewportSize.width() / 2.0, viewportSize.height() * 0.48),
                                viewportSize.width() * 0.48);
    QColor glow = boss.accentColor;
    glow.setAlpha(45 + qRound(35.0 * pulse));
    chamberGlow.setColorAt(0.0, glow);
    chamberGlow.setColorAt(0.62, QColor(tone.red(), tone.green(), tone.blue(), 28));
    chamberGlow.setColorAt(1.0, QColor(0, 0, 0, 0));
    painter.fillRect(QRect(QPoint(0, 0), viewportSize), chamberGlow);

    const QRect chamber(88, 74, viewportSize.width() - 176, viewportSize.height() - 148);
    painter.setBrush(QColor(4, 7, 11, 155));
    painter.setPen(QPen(tone.lighter(165), 3));
    painter.drawRoundedRect(chamber, 28, 28);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(235, 220, 181, 40), 1));
    painter.drawRoundedRect(chamber.adjusted(11, 11, -11, -11), 21, 21);

    const QPointF center(viewportSize.width() / 2.0, viewportSize.height() * 0.5);
    painter.setPen(QPen(QColor(boss.accentColor.red(), boss.accentColor.green(), boss.accentColor.blue(), 55), 2));
    for (int i = 0; i < 12; ++i) {
        const double angle = (i * 30.0 + m_sanctumAnimationMs / 90.0) * 3.14159265358979323846 / 180.0;
        const QPointF inner(center.x() + qCos(angle) * 118.0, center.y() + qSin(angle) * 118.0);
        const QPointF outer(center.x() + qCos(angle) * 146.0, center.y() + qSin(angle) * 146.0);
        painter.drawLine(inner, outer);
    }

    const QRectF dais(center.x() - 126.0, center.y() + 104.0, 252.0, 58.0);
    painter.setBrush(QColor(tone.red(), tone.green(), tone.blue(), 165));
    painter.setPen(QPen(tone.lighter(185), 3));
    painter.drawEllipse(dais);
    painter.setBrush(QColor(3, 5, 8, 190));
    painter.setPen(Qt::NoPen);
    painter.drawEllipse(dais.adjusted(18, 11, -18, -10));

    const QPixmap guardian = m_worldSprites.value(QStringLiteral("sanctum_guardian"));
    if (!guardian.isNull()) {
        QSize guardianSize = guardian.size();
        guardianSize.scale(QSize(175, 205), Qt::KeepAspectRatio);
        const QRect target(qRound(center.x() - guardianSize.width() / 2.0),
                           qRound(center.y() - guardianSize.height() * 0.58) + floatOffset,
                           guardianSize.width(), guardianSize.height());
        QColor aura = boss.accentColor;
        aura.setAlpha(45 + qRound(45.0 * pulse));
        painter.setBrush(aura);
        painter.setPen(QPen(QColor(boss.accentColor.red(), boss.accentColor.green(), boss.accentColor.blue(), 150), 2));
        painter.drawEllipse(target.adjusted(-22, -16, 22, 18));
        painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
        painter.drawPixmap(target, guardian);
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
    }

    painter.setPen(QColor(248, 221, 155));
    painter.setFont(QFont(QStringLiteral("Cinzel"), 17, QFont::DemiBold));
    painter.drawText(QRect(80, 18, viewportSize.width() - 160, 36), Qt::AlignCenter, bossSanctumName());
    painter.setPen(QColor(220, 226, 229));
    painter.setFont(QFont(QStringLiteral("Cinzel"), 10, QFont::DemiBold));
    painter.drawText(QRect(100, viewportSize.height() - 96, viewportSize.width() - 200, 24),
                     Qt::AlignCenter, boss.displayName);
    painter.setPen(bossPreparationReady() ? QColor(245, 204, 118) : QColor(194, 164, 125));
    painter.setFont(QFont(QStringLiteral("Georgia"), 10));
    painter.drawText(QRect(70, viewportSize.height() - 68, viewportSize.width() - 140, 22), Qt::AlignCenter,
                     bossPreparationReady()
                         ? (m_bossChallengeDelivered
                                ? QStringLiteral("Press Z to cross the seal and confront the guardian")
                                : QStringLiteral("Press Z to answer the guardian's challenge"))
                         : QStringLiteral("The broken regional vow keeps the inner seal closed"));
    painter.setPen(QColor(155, 164, 172));
    painter.setFont(QFont(QStringLiteral("Georgia"), 8));
    painter.drawText(QRect(0, viewportSize.height() - 36, viewportSize.width(), 18), Qt::AlignCenter,
                     QStringLiteral("Esc: return to the overworld"));
    painter.restore();
}

bool OverworldScene::nearGaneshTempleEntrance() const
{
    if (m_insideTemple || m_loadedAreaNumber != 1) return false;
    return playerIsOnApproachTile(ganeshTempleEntranceTile());
}

bool OverworldScene::nearTempleOffering() const
{
    if (m_loadedAreaNumber != 1 || m_state.sideQuestStage(TempleOfferingQuestId) != 1) return false;
    const QPointF offering(7.5 * TileMap::TileSize, 13.5 * TileMap::TileSize);
    const QPointF delta = m_player.center() - offering;
    return delta.x() * delta.x() + delta.y() * delta.y() <= 58.0 * 58.0;
}

QString OverworldScene::currentDungeonId() const
{
    return QStringLiteral("region_%1_dungeon").arg(qBound(1, m_loadedAreaNumber, 4));
}

QPoint OverworldScene::dungeonEntranceTile() const
{
    const QVector<SpritePlacement> entrances{
        {QStringLiteral("cave"), QPoint(2, 18), QSize(4, 3), QPoint(-10, -52)},
        {QStringLiteral("cave"), QPoint(30, 15), QSize(4, 3), QPoint(-10, -52)},
        {QStringLiteral("cave"), QPoint(23, 17), QSize(4, 3), QPoint(-10, -52)},
        {QStringLiteral("cave"), QPoint(32, 18), QSize(4, 3), QPoint(-10, -52)}
    };
    return placementFrontApproachTile(entrances.at(qBound(1, m_loadedAreaNumber, 4) - 1));
}

bool OverworldScene::nearDungeonEntrance() const
{
    if (m_insideDungeon || m_loadedAreaNumber < 1 || m_loadedAreaNumber > 4
        || m_state.hasClearedDungeon(currentDungeonId())) return false;
    return playerIsOnApproachTile(dungeonEntranceTile());
}

bool OverworldScene::nearBossSanctumEntrance() const
{
    if (m_insideBossSanctum || m_state.currentScriptedBossDefeated()) return false;
    return playerIsOnApproachTile(bossSanctumEntranceTile());
}

bool OverworldScene::playerIsOnApproachTile(const QPoint &tile) const
{
    const QRectF feet = m_player.collisionRect();
    const QPoint feetTile = m_tileMap.tileFromWorldPoint(
        QPointF(feet.center().x(), feet.bottom() - 0.5));
    return feetTile == tile;
}

bool OverworldScene::nearSpiritTreasure() const
{
    if (m_loadedAreaNumber != 5) return false;
    const QString treasureId = QStringLiteral("spirit_treasure_%1").arg(m_state.bossNumber());
    if (m_state.sideQuestStage(treasureId) > 0) return false;
    const QPoint spawn = m_tileMap.spawnTile();
    const QPointF treasure((spawn.x() + 1.5) * TileMap::TileSize, (spawn.y() + 0.5) * TileMap::TileSize);
    const QPointF delta = m_player.center() - treasure;
    return delta.x() * delta.x() + delta.y() * delta.y() <= 62.0 * 62.0;
}

void OverworldScene::collectSpiritTreasure()
{
    const QString treasureId = QStringLiteral("spirit_treasure_%1").arg(m_state.bossNumber());
    m_state.setSideQuestStage(treasureId, 1);
    const int fragments = m_state.spiritRealmModifier() == QStringLiteral("Treasure Wind") ? 6 : 3;
    m_state.addSpiritFragments(fragments);
    const QString cosmetic = QStringLiteral("Spirit Dye %1").arg(m_state.bossNumber());
    if (!m_state.hasItem(cosmetic)) m_state.addItem(cosmetic);
    m_pendingDialog.valid = true;
    m_pendingDialog.speaker = QStringLiteral("Spirit Treasure");
    m_pendingDialog.lines = QStringList{
        QStringLiteral("The treasure room yields %1 spirit fragments and the cosmetic %2.").arg(fragments).arg(cosmetic),
        QStringLiteral("Current run modifier: %1.").arg(m_state.spiritRealmModifier())
    };
    m_pendingDialog.portraitFile = QStringLiteral("young_monk.png");
}

QString OverworldScene::regionalQuestId() const
{
    if (m_loadedAreaNumber == 2) return QStringLiteral("area2_repair_shrine");
    if (m_loadedAreaNumber == 3) return QStringLiteral("area3_investigate_spirit");
    if (m_loadedAreaNumber == 4) return QStringLiteral("area4_rescue_pilgrim");
    return QString();
}

QString OverworldScene::bossPreparationQuestId() const
{
    if (m_loadedAreaNumber == 1) return TempleOfferingQuestId;
    if (m_loadedAreaNumber >= 2 && m_loadedAreaNumber <= 4) return regionalQuestId();
    if (m_loadedAreaNumber == 5) {
        return QStringLiteral("spirit_treasure_%1").arg(m_state.bossNumber());
    }
    return QString();
}

bool OverworldScene::bossPreparationReady() const
{
    const QString questId = bossPreparationQuestId();
    if (questId.isEmpty()) return true;
    if (m_loadedAreaNumber == 5) return m_state.sideQuestStage(questId) > 0;
    return m_state.hasCompletedSideQuest(questId);
}

QString OverworldScene::bossPreparationUtilityName() const
{
    switch (m_loadedAreaNumber) {
    case 1: return QStringLiteral("Thread Ward [2]");
    case 2: return QStringLiteral("Wind Step [1]");
    case 3: return QStringLiteral("Spirit Sight [4]");
    case 4: return QStringLiteral("Hearth Prayer [3]");
    case 5: return QStringLiteral("Echo Resonance");
    default: return QStringLiteral("regional utility");
    }
}

QStringList OverworldScene::bossPreparationHint() const
{
    const int stage = m_state.sideQuestStage(bossPreparationQuestId());
    if (m_loadedAreaNumber == 1) {
        if (stage <= 0) return {QStringLiteral("Speak with Herbalist Pema in the eastern village fields.")};
        if (stage == 1) return {QStringLiteral("Recover the gold-marked offering among the western flowers.")};
        return {QStringLiteral("Carry the recovered offering into Ganesh Temple and restore it to the altar.")};
    }
    if (m_loadedAreaNumber >= 2 && m_loadedAreaNumber <= 4) {
        const QStringList givers{QStringLiteral("Blacksmith Birkha"), QStringLiteral("Herbalist Pema"),
                                 QStringLiteral("Grandmother Maya")};
        const QStringList searches{QStringLiteral("recover the sacred ore at the eastern golden marker"),
                                    QStringLiteral("record the spirit trace beside the Crowroot stupa"),
                                    QStringLiteral("rescue the pilgrim beside the frozen cave")};
        const int index = m_loadedAreaNumber - 2;
        if (stage <= 0) return {QStringLiteral("Speak with %1 to begin the region's preparation quest.").arg(givers.at(index))};
        if (stage == 1) return {QStringLiteral("Follow the journal's gold marker and %1.").arg(searches.at(index))};
        return {QStringLiteral("Return to %1 with what you found.").arg(givers.at(index))};
    }
    if (m_loadedAreaNumber == 5) {
        return {QStringLiteral("Claim the gold-marked spirit treasure near the entrance to attune to this Echo Route.")};
    }
    return {QStringLiteral("Complete the regional preparation quest shown in the journal.")};
}

QPointF OverworldScene::regionalQuestObjectPosition() const
{
    // These sit beside their associated landmark, not inside its collision
    // footprint: ore ridge, Crowroot stupa, and frozen pilgrim cave.
    const QVector<QPointF> points{
        QPointF(29.5 * TileMap::TileSize, 21.5 * TileMap::TileSize),
        QPointF(27.5 * TileMap::TileSize, 14.5 * TileMap::TileSize),
        QPointF(30.5 * TileMap::TileSize, 21.5 * TileMap::TileSize)
    };
    if (m_loadedAreaNumber < 2 || m_loadedAreaNumber > 4) return QPointF();
    return points.at(m_loadedAreaNumber - 2);
}

bool OverworldScene::nearRegionalQuestObject() const
{
    if (m_loadedAreaNumber < 2 || m_loadedAreaNumber > 4
        || m_state.sideQuestStage(regionalQuestId()) != 1) return false;
    const QPointF delta = m_player.center() - regionalQuestObjectPosition();
    return delta.x() * delta.x() + delta.y() * delta.y() <= 66.0 * 66.0;
}

void OverworldScene::collectRegionalQuestObject()
{
    const QStringList objects{QStringLiteral("Sacred Repair Ore"), QStringLiteral("Crowroot Spirit Trace"),
                              QStringLiteral("Lost Pilgrim Found")};
    const QStringList messages{
        QStringLiteral("You recover sacred ore suitable for repairing the mountain shrine."),
        QStringLiteral("You investigate the stupa and record the shadow spirit's true trail."),
        QStringLiteral("You find the lost pilgrim sheltered beside the frozen cave and guide them to safety.")
    };
    const QString item = objects.at(m_loadedAreaNumber - 2);
    m_state.setSideQuestStage(regionalQuestId(), 2);
    if (!m_state.hasItem(item)) m_state.addItem(item);
    m_pendingDialog.valid = true;
    m_pendingDialog.speaker = QStringLiteral("Quest Discovery");
    m_pendingDialog.lines = QStringList{messages.at(m_loadedAreaNumber - 2),
                                        QStringLiteral("Return to the quest giver. The journal has updated.")};
    m_pendingDialog.portraitFile = QStringLiteral("young_monk.png");
}

void OverworldScene::interactWithRegionalQuestGiver(const NPC &npc)
{
    const int area = m_loadedAreaNumber;
    const int stage = m_state.sideQuestStage(regionalQuestId());
    const QStringList titles{QStringLiteral("Repair the Mountain Shrine"), QStringLiteral("Whispers at Crowroot"),
                             QStringLiteral("The Lost Pilgrim")};
    const QStringList objects{QStringLiteral("Sacred Repair Ore"), QStringLiteral("Crowroot Spirit Trace"),
                              QStringLiteral("Lost Pilgrim Found")};
    const QStringList rewards{QStringLiteral("Birkha's Tempered Khukuri"), QStringLiteral("Forest Spirit Charm"),
                              QStringLiteral("Snow Pilgrim Coat")};
    m_pendingDialog.valid = true;
    m_pendingDialog.speaker = npc.name();
    m_pendingDialog.portraitFile = npc.spriteFile();
    m_pendingDialog.npcName = npc.name();
    if (stage == 0) {
        m_state.setSideQuestStage(regionalQuestId(), 1);
        const QStringList requests{
            QStringLiteral("La, do this much for me: bring back a piece of sacred ore from the eastern field. Not the crumbly red stone—the dark one that rings when you tap it."),
            QStringLiteral("Go to the forest stupa and wait without making noise. Watch which shadow moves against the wind, then come tell me exactly what you saw."),
            QStringLiteral("The missing pilgrim was last seen near the frozen cave. Take the lower path, keep your hands covered, and bring them home before the weather turns.")
        };
        m_pendingDialog.lines = QStringList{requests.at(area - 2),
                                            QStringLiteral("I marked it in your journal under “%1.”").arg(titles.at(area - 2))};
    } else if (stage == 1) {
        const QStringList reminders{
            QStringLiteral("Still no ore? Check the eastern field, sathi. Tap each dark stone and listen—the good one answers like a small bell."),
            QStringLiteral("Do not chase every shadow, la. Sit by the stupa and let the true one reveal itself."),
            QStringLiteral("The clouds are dropping. Please, go to the frozen cave now; that pilgrim has waited long enough.")
        };
        m_pendingDialog.lines = QStringList{reminders.at(area - 2)};
    } else if (stage == 2) {
        m_state.removeItem(objects.at(area - 2));
        m_state.setSideQuestStage(regionalQuestId(), 3);
        m_state.completeSideQuest(regionalQuestId());
        m_state.recordNpcHelped(npc.name());
        m_state.addSpiritFragments(2);
        m_state.addKarma(m_state.totalBossSpares() >= m_state.totalBossKills() ? 4 : 2);
        if (!m_state.hasItem(rewards.at(area - 2))) m_state.addItem(rewards.at(area - 2));
        const QStringList thanks{
            QStringLiteral("Ah, hear that? Clean as a temple bell. Give me a moment... there. The shrine will hold, and your khukuri will no longer fight the wind."),
            QStringLiteral("You watched before judging. Ramro—good. Most people return with a frightening story; you returned with the truth."),
            QStringLiteral("They are safe? Dhanyabad. We should have gone looking sooner. At least tonight one family will sleep.")
        };
        const QStringList lessons{
            QStringLiteral("Take Birkha's Tempered Khukuri and these two spirit fragments. When the gale leans on you, use Wind Step [1] and move with it."),
            QStringLiteral("Keep the Forest Spirit Charm and these two fragments. Spirit Sight [4] will show you which trail is lying."),
            QStringLiteral("Keep the Snow Pilgrim Coat and these two fragments. Hearth Prayer [3] carries a little home-fire into Kiri's cold.")
        };
        m_pendingDialog.lines = QStringList{thanks.at(area - 2), lessons.at(area - 2),
                                            QStringLiteral("Somewhere above us, the guardian's seal has opened.")};
    } else {
        m_pendingDialog.lines = QStringList{
            m_state.totalBossKills() > m_state.totalBossSpares()
                ? QStringLiteral("You kept your word to us, and I will remember that. But the tea shops are full of stories about the spirits that did not come back from meeting you.")
                : QStringLiteral("People speak your name kindly now. Sit for chiya when you have time, sathi; the road does not always need to be hurried.")
        };
    }
}

void OverworldScene::enterDungeon()
{
    m_insideDungeon = true;
    m_dungeonSwitchActive = false;
    m_player.clearInput();
}

void OverworldScene::enterBossSanctum()
{
    const BossDefinition boss = bossDefinitionForNumber(m_state.bossNumber());
    m_insideBossSanctum = true;
    m_bossChallengeDelivered = false;
    m_sanctumAnimationMs = 0;
    m_player.clearInput();
    m_bellSoundRequested = true;
    m_pendingDialog.valid = true;
    m_pendingDialog.speaker = boss.displayName;
    m_pendingDialog.portraitFile = boss.portraitFile;
    m_pendingDialog.lines = QStringList{
        boss.encounterLine,
        QStringLiteral("You have found the guardian's hidden refuge: %1.").arg(bossSanctumName())
    };
}

void OverworldScene::confrontBossInSanctum()
{
    if (m_pendingDialog.valid || m_pendingBattle.valid || m_state.currentScriptedBossDefeated()) return;
    const BossDefinition boss = bossDefinitionForNumber(m_state.bossNumber());
    if (!bossPreparationReady()) {
        m_pendingDialog.valid = true;
        m_pendingDialog.speaker = QStringLiteral("Guardian Seal");
        m_pendingDialog.portraitFile = boss.portraitFile;
        m_pendingDialog.lines = QStringList{
            QStringLiteral("The inner seal rejects you. Restore this region's vow before confronting %1.")
                .arg(boss.displayName),
            QStringLiteral("The vow unlocks %1, the utility needed to survive the guardian's patterns.")
                .arg(bossPreparationUtilityName())
        };
        m_pendingDialog.lines.append(bossPreparationHint());
        m_pendingDialog.lines << QStringLiteral("Press Q after leaving the sanctum to track the quest marker.");
        return;
    }
    if (!m_bossChallengeDelivered) {
        m_bossChallengeDelivered = true;
        m_bellSoundRequested = true;
        m_pendingDialog.valid = true;
        m_pendingDialog.speaker = boss.displayName;
        m_pendingDialog.portraitFile = boss.portraitFile;
        m_pendingDialog.lines = bossPreludeForNumber(m_state.bossNumber());
        m_pendingDialog.lines << boss.approachLine
                              << QStringLiteral("The restored regional vow answers through %1. The guardian's seal begins to open.")
                                     .arg(bossPreparationUtilityName())
                              << QStringLiteral("When you are ready, press Z once more. Listen to the first pattern before choosing violence or mercy.");
        return;
    }
    m_pendingBattle.valid = true;
    m_pendingBattle.scriptedBossBattle = true;
}

void OverworldScene::rewardDungeonClear(bool spared)
{
    const int area = qBound(1, m_loadedAreaNumber, 4);
    const QStringList relics{QStringLiteral("Windforged Khukuri"), QStringLiteral("Stone Ward Mask"),
                             QStringLiteral("Moonlit Mala"), QStringLiteral("Snowstep Boots")};
    const QStringList pages{QStringLiteral("page_landslide_guardian"), QStringLiteral("page_ember_imp"),
                            QStringLiteral("page_shadow_crow"), QStringLiteral("page_ice_wraith")};
    const QString relic = relics.at(area - 1);
    m_state.markDungeonCleared(currentDungeonId());
    m_state.addSpiritFragments(4);
    m_state.collectFolklorePage(pages.at(area - 1));
    if (!m_state.hasItem(relic)) m_state.addItem(relic);
    m_state.setEquippedRelic(relic);
    if (m_state.folklorePages().size() >= 4 && !m_state.hasItem(QStringLiteral("Folklore Weaver Cloak"))) {
        m_state.addItem(QStringLiteral("Folklore Weaver Cloak"));
    }
    leaveDungeon();
    m_pendingDialog.valid = true;
    m_pendingDialog.speaker = QStringLiteral("Aftermath — %1")
                                  .arg(dungeonWardenNameForArea(area));
    m_pendingDialog.lines = dungeonEpilogueForArea(area, spared);
    m_pendingDialog.lines << QStringLiteral("The region's dungeon is clear.")
                          << QStringLiteral("You gain %1, one folklore page, and 4 spirit fragments. The relic is equipped.")
                                 .arg(relic);
    m_pendingDialog.portraitFile = dungeonWardenPortraitForArea(area);
}

void OverworldScene::collectTempleOffering()
{
    m_state.setSideQuestStage(TempleOfferingQuestId, 2);
    if (!m_state.hasItem(TempleOfferingItem)) {
        m_state.addItem(TempleOfferingItem);
    }
    m_pendingDialog.valid = true;
    m_pendingDialog.speaker = QStringLiteral("Temple Offering");
    m_pendingDialog.lines = QStringList{
        QStringLiteral("You gather the scattered incense, marigolds, and rice into the old offering basket."),
        QStringLiteral("Return the offering to Lord Ganesh inside the Village Heartland temple.")
    };
    m_pendingDialog.portraitFile = QStringLiteral("pema.png");
}

void OverworldScene::interactWithPema(const NPC &npc)
{
    const int stage = m_state.sideQuestStage(TempleOfferingQuestId);
    m_pendingDialog.valid = true;
    m_pendingDialog.speaker = npc.name();
    m_pendingDialog.portraitFile = npc.spriteFile();
    m_pendingDialog.npcName = npc.name();

    if (stage == 0) {
        m_state.setSideQuestStage(TempleOfferingQuestId, 1);
        m_pendingDialog.lines = QStringList{
            QStringLiteral("Namaste. I need two steady hands—mine smell of mustard oil and every grain of rice sticks to them."),
            QStringLiteral("The wind rolled Ganesh's basket into the western flowers. Please gather the incense, marigolds, and rice before the goats find them."),
            QStringLiteral("I marked the flower patch in your journal, la. Bring the basket straight to the temple when you find it.")
        };
    } else if (stage == 1) {
        m_pendingDialog.lines = QStringList{
            QStringLiteral("No basket yet? Try the western flower patch. Look beneath the marigolds—the red cloth should be easy to spot."),
            QStringLiteral("And watch Dorje's black goat. That animal eats first and asks questions later.")
        };
    } else if (stage == 2) {
        m_pendingDialog.lines = QStringList{
            QStringLiteral("Ah, you found everything—even the incense. Dhanyabad."),
            QStringLiteral("Take it inside yourself. Ganesh should see the face of the person who bothered to put things right.")
        };
    } else if (m_state.totalBossKills() > m_state.totalBossSpares()) {
        m_pendingDialog.lines = QStringList{
            QStringLiteral("You did a kind thing for this village. That matters, even if the stories coming down from the mountain are... difficult."),
            QStringLiteral("Come back when the road has worn you thin. I will put chiya on; questions can wait until after you are warm.")
        };
    } else {
        m_pendingDialog.lines = QStringList{
            QStringLiteral("Can you still smell the marigolds from here? Even the temple courtyard feels lighter."),
            QStringLiteral("Word of your mercy reached the village before you did. Good news always walks faster downhill, hai.")
        };
    }
}

void OverworldScene::interactWithYoungMonk(const NPC &npc)
{
    m_pendingDialog.valid = true;
    m_pendingDialog.speaker = npc.name();
    m_pendingDialog.portraitFile = npc.spriteFile();
    m_pendingDialog.npcName = npc.name();
    if (m_state.totalBossSpares() <= 0) {
        m_pendingDialog.lines = QStringList{
            QStringLiteral("Bhulu will not stand in an open field and wait politely. Tricksters have more pride than that."),
            QStringLiteral("Return the offering first. Then search the far eastern pine hollow—and listen for laughter where nobody is standing.")
        };
        return;
    }
    m_pendingDialog.lines = QStringList{
        QStringLiteral("The bell changed after you spared that guardian. Only a little, but... yes, I am sure of it."),
        QStringLiteral("You keep climbing. I will keep ringing at dawn and dusk. Between us, perhaps the mountain will listen.")
    };
}

void OverworldScene::enterGaneshTemple()
{
    m_insideTemple = true;
    m_player.clearInput();
    const bool returningOffering = m_state.sideQuestStage(TempleOfferingQuestId) == 2
                                   && m_state.hasItem(TempleOfferingItem);
    if (returningOffering) {
        m_state.removeItem(TempleOfferingItem);
        m_state.setSideQuestStage(TempleOfferingQuestId, 3);
        m_state.completeSideQuest(TempleOfferingQuestId);
        m_state.recordNpcHelped(QStringLiteral("Herbalist Pema"));
        m_state.addKarma(5);
        m_state.addSpiritFragments(3);
        if (!m_state.hasItem(TempleRewardItem)) {
            m_state.addItem(TempleRewardItem);
            m_state.setPlayerMaxHp(m_state.playerMaxHp() + 10);
        }
    }
    m_state.healPlayer(m_state.playerMaxHp());
    m_bellSoundRequested = true;
    m_bellCooldownMs = 1200;

    m_pendingDialog.valid = true;
    m_pendingDialog.speaker = QStringLiteral("Lord Ganesh");
    m_pendingDialog.lines = returningOffering
        ? QStringList{
              QStringLiteral("You return the lost incense, marigolds, and rice to the temple altar."),
              QStringLiteral("This was the first village vow: remember those who guard the road, and they will remember you."),
              QStringLiteral("Receive Ganesh's Protective Thread: maximum health +10, karma +5, and Thread Ward [2] unlocked."),
              QStringLiteral("The Thread Ward and its first-hit protection can now carry you through Bhulu's sealed storm.")
          }
        : QStringList{
              QStringLiteral("Welcome, traveler. Enter with a calm heart and leave your burdens at the threshold."),
              QStringLiteral("May wisdom guide your choices, and may the obstacles before you become a path."),
              QStringLiteral("You receive Ganesh's blessing. Your health has been fully restored.")
          };
    m_pendingDialog.portraitFile = QStringLiteral("ganesha.png");
    m_pendingDialog.npcName = QStringLiteral("Lord Ganesh");
}

void OverworldScene::purchaseTempleUpgrade(const QString &path)
{
    const int cost = m_state.upgradeCost(path);
    const bool purchased = m_state.purchaseUpgrade(path);
    m_pendingDialog.valid = true;
    m_pendingDialog.speaker = QStringLiteral("Ganesh Temple");
    m_pendingDialog.portraitFile = QStringLiteral("ganesha.png");
    m_pendingDialog.lines = purchased
        ? QStringList{QStringLiteral("%1 path increased to rank %2 for %3 spirit fragments.")
                          .arg(path).arg(m_state.upgradeRank(path)).arg(cost)}
        : QStringList{m_state.upgradeRank(path) >= 5
                          ? QStringLiteral("The %1 path has reached its maximum rank.").arg(path)
                          : QStringLiteral("You need %1 spirit fragments for the next %2 rank.").arg(cost).arg(path)};
}

void OverworldScene::cycleEquippedRelic()
{
    const QStringList relics{QStringLiteral("Windforged Khukuri"), QStringLiteral("Stone Ward Mask"),
                             QStringLiteral("Moonlit Mala"), QStringLiteral("Snowstep Boots"),
                             QStringLiteral("Folklore Weaver Cloak"), QStringLiteral("Birkha's Tempered Khukuri"),
                             QStringLiteral("Forest Spirit Charm"), QStringLiteral("Snow Pilgrim Coat")};
    QStringList owned;
    for (const QString &relic : relics) if (m_state.hasItem(relic)) owned << relic;
    m_pendingDialog.valid = true;
    m_pendingDialog.speaker = QStringLiteral("Temple Relic Stand");
    m_pendingDialog.portraitFile = QStringLiteral("ganesha.png");
    if (owned.isEmpty()) {
        m_pendingDialog.lines = QStringList{QStringLiteral("No relics found yet. Regional dungeon caches contain equipment.")};
        return;
    }
    int index = static_cast<int>(owned.indexOf(m_state.equippedRelic()));
    index = (index + 1) % static_cast<int>(owned.size());
    m_state.setEquippedRelic(owned.at(index));
    m_pendingDialog.lines = QStringList{QStringLiteral("Equipped %1. Press 4 again to cycle owned relics.").arg(owned.at(index))};
}

void OverworldScene::interactWithNearestNpc()
{
    if (m_pendingDialog.valid || m_pendingBattle.valid) return;

    if (nearGaneshTempleEntrance()) {
        enterGaneshTemple();
        return;
    }
    if (nearTempleOffering()) {
        collectTempleOffering();
        return;
    }
    if (nearDungeonEntrance()) {
        enterDungeon();
        return;
    }
    if (nearBossSanctumEntrance()) {
        enterBossSanctum();
        return;
    }
    if (nearSpiritTreasure()) {
        collectSpiritTreasure();
        return;
    }
    if (nearRegionalQuestObject()) {
        collectRegionalQuestObject();
        return;
    }

    const int npcIndex = nearestNpcIndex(54.0);
    if (npcIndex >= 0) {
        const NPC &npc = m_npcs.at(npcIndex);
        if (m_loadedAreaNumber == 1 && npc.name() == QStringLiteral("Herbalist Pema")) {
            interactWithPema(npc);
            return;
        }
        if (m_loadedAreaNumber == 1 && npc.name() == QStringLiteral("Young Monk")) {
            interactWithYoungMonk(npc);
            return;
        }
        const bool regionalQuestGiver = (m_loadedAreaNumber == 2 && npc.name() == QStringLiteral("Blacksmith Birkha"))
                                        || (m_loadedAreaNumber == 3 && npc.name() == QStringLiteral("Herbalist Pema"))
                                        || (m_loadedAreaNumber == 4 && npc.name() == QStringLiteral("Grandmother Maya"));
        if (regionalQuestGiver) {
            interactWithRegionalQuestGiver(npc);
            return;
        }
        if (npc.role() == NPC::Role::Shrine || npc.role() == NPC::Role::Monk) {
            if (m_bellCooldownMs <= 0) {
                m_bellSoundRequested = true;
                m_bellCooldownMs = 1200;
            }
        }
        if (npc.startsBattle()) {
            if (npc.role() == NPC::Role::Boss && !bossPreparationReady()) {
                m_pendingDialog.valid = true;
                m_pendingDialog.speaker = npc.name();
                m_pendingDialog.portraitFile = npc.spriteFile();
                m_pendingDialog.npcName = npc.name();
                m_pendingDialog.lines = QStringList{
                    QStringLiteral("The guardian's storm rejects you. Courage alone cannot cross a broken promise."),
                    QStringLiteral("Restore this region's vow first. It unlocks %1, the utility needed to survive this guardian's patterns.")
                        .arg(bossPreparationUtilityName())
                };
                m_pendingDialog.lines.append(bossPreparationHint());
                m_pendingDialog.lines << QStringLiteral("Press Q to track the required quest and its golden marker.");
                return;
            }
            m_pendingBattle.valid = true;
            m_pendingBattle.scriptedBossBattle = (npc.role() == NPC::Role::Boss);
            return;
        }
        m_pendingDialog.valid       = true;
        m_pendingDialog.speaker     = npc.name();
        m_pendingDialog.lines       = npc.dialogForState(m_state);
        m_pendingDialog.portraitFile = npc.spriteFile();
        m_pendingDialog.npcName     = npc.name();
        return;
    }

    const int animalIndex = nearestAnimalIndex(46.0);
    if (animalIndex >= 0) {
        const AmbientAnimal &animal = m_animals.at(animalIndex);
        m_pendingDialog.valid = true;
        m_pendingDialog.speaker = animal.displayName();
        m_pendingDialog.lines = QStringList{animal.interactionLine()};
        m_pendingDialog.portraitFile = animal.portraitFile();
        return;
    }

    const QPoint tile = m_tileMap.tileFromWorldPoint(m_player.center());
    if (m_tileMap.tileAt(tile.x(), tile.y()) == TileMap::ExitTile) {
        m_pendingDialog.valid   = true;
        m_pendingDialog.speaker = QStringLiteral("Trail Sign");
        if (hasLivingBoss()) {
            m_pendingDialog.lines = QStringList{
                QStringLiteral("The path forward is blocked by a dark presence."),
                QStringLiteral("Seek out the spirit guardian before you climb higher.")
            };
        } else if (m_loadedAreaNumber == 1) {
            m_pendingDialog.lines = QStringList{
                QStringLiteral("The main village ends here."),
                QStringLiteral("The guardian is gone. The upper ridge is open.")
            };
        } else {
            m_pendingDialog.lines = QStringList{
                QStringLiteral("The trail keeps rising."),
                QStringLiteral("Progress comes from the battles and choices you make in these harsher lands.")
            };
        }
        m_pendingDialog.portraitFile = QStringLiteral("dorje.png");
    }
}

bool OverworldScene::hasLivingBoss() const
{
    return !m_state.currentScriptedBossDefeated();
}

void OverworldScene::checkExitTile()
{
    if (m_pendingBattle.valid || m_pendingDialog.valid) return;

    const QPoint tile = m_tileMap.tileFromWorldPoint(m_player.center());
    if (m_tileMap.tileAt(tile.x(), tile.y()) != TileMap::ExitTile) return;

    // The hidden sanctum guardian must be resolved before the exit opens.
    // Avoid opening a dialog every frame while the player stands here; that
    // would prevent them from stepping away. Interacting with the sign still
    // explains why the road is locked.
    if (hasLivingBoss()) return;

    // Boss is gone — advance directly to the next area by setting
    // the boss number to the start of the next area's range.
    const int nextBossNumber = m_loadedAreaNumber < 5
        ? m_loadedAreaNumber * 3 + 1
        : m_state.bossNumber() + 1;
    const QString fromArea = m_state.currentAreaName();
    m_state.setBossNumber(nextBossNumber);
    QString toArea = m_state.currentAreaName();
    if (m_state.currentAreaNumber() == 5 && fromArea == toArea) {
        toArea += QStringLiteral(" — Echo Route %1").arg(m_state.bossNumber() - 12);
    }
    QString routeLine;
    switch (m_state.currentAreaNumber()) {
    case 2: routeLine = QStringLiteral("The first bell-note follows you. Dry wind carries it toward a cracked shrine on the red Mustang ridge."); break;
    case 3: routeLine = QStringLiteral("Two bell-notes become a rhythm beneath cedar shadows, but a false echo answers from Crowroot."); break;
    case 4: routeLine = QStringLiteral("Three restored vows warm the clouds. Above them, Kiri holds the final bell-note inside a frozen storm."); break;
    case 5: routeLine = QStringLiteral("The Memory Bell opens the veil. Beyond it lies the source of the Long Monsoon—and roads shaped by every choice you made."); break;
    default: routeLine = QStringLiteral("The mountain road opens into a new valley."); break;
    }
    m_pendingMapTravel.valid = true;
    m_pendingMapTravel.fromArea = fromArea;
    m_pendingMapTravel.toArea = toArea;
    m_pendingMapTravel.lines = QStringList{
        QStringLiteral("You leave %1 and follow the newly opened trail.").arg(fromArea),
        routeLine,
        QStringLiteral("You arrive at %1. Restore its vow at the golden quest beacon to unlock the utility required by its guardian.").arg(toArea)
    };
}
