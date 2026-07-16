#include "GameState.h"
#include "Enemy.h"
#include "BattleSystem.h"
#include "BossCatalog.h"
#include "DisasterSystem.h"
#include "AmbientAnimal.h"
#include "NPC.h"
#include "OverworldScene.h"
#include "Player.h"
#include "TileMap.h"

#include <QGuiApplication>
#include <QDirIterator>
#include <QFileInfo>
#include <QFile>
#include <QFontDatabase>
#include <QImage>
#include <QImageReader>
#include <QPoint>
#include <QQueue>
#include <QSet>
#include <QTemporaryDir>

#include <iostream>

namespace
{
bool hasPathToExit(const TileMap &map)
{
    QQueue<QPoint> open;
    QSet<QPoint> visited;
    open.enqueue(map.spawnTile());
    visited.insert(map.spawnTile());

    const QPoint directions[] = {
        QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1)
    };

    while (!open.isEmpty()) {
        const QPoint current = open.dequeue();
        if (current == map.exitTile()) return true;

        for (const QPoint &direction : directions) {
            const QPoint next = current + direction;
            if (visited.contains(next)) continue;
            if (map.isBlockedAtTile(next)) continue;
            visited.insert(next);
            open.enqueue(next);
        }
    }
    return false;
}

bool require(bool condition, const char *message)
{
    if (!condition) std::cerr << "FAILED: " << message << '\n';
    return condition;
}

bool containsTile(const TileMap &map, int tileId)
{
    for (int y = 0; y < map.mapHeight(); ++y) {
        for (int x = 0; x < map.mapWidth(); ++x) {
            if (map.tileAt(x, y) == tileId) return true;
        }
    }
    return false;
}
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    bool ok = true;

    GameState state;
    const QString firstBoss = state.currentScriptedBossId();
    ok &= require(firstBoss == QStringLiteral("bhulu_masked_trickster_1"),
                  "new games should start with Bhulu's unique scripted boss ID");
    state.recordBossSpare(firstBoss);
    ok &= require(state.currentScriptedBossDefeated(),
                  "a recorded victory should keep the current map cleared");
    ok &= require(state.bossNumber() == 1,
                  "winning a battle must not skip the map exit");
    state.setBossNumber(4);
    ok &= require(!state.currentScriptedBossDefeated(),
                  "the next area's boss should not inherit the previous victory");

    QTemporaryDir questSave;
    GameState questState;
    questState.setSideQuestStage(QStringLiteral("area1_temple_offering"), 2);
    questState.addItem(QStringLiteral("Recovered Temple Offering"));
    ok &= require(!questState.hasUtility(QStringLiteral("thread_ward")),
                  "finding a quest object must not unlock its boss utility before turn-in");
    questState.addSpiritFragments(12);
    ok &= require(questState.purchaseUpgrade(QStringLiteral("Warrior")),
                  "spirit fragments should purchase path upgrades");
    questState.addItem(QStringLiteral("Stone Ward Mask"));
    questState.setEquippedRelic(QStringLiteral("Stone Ward Mask"));
    questState.collectFolklorePage(QStringLiteral("page_test"));
    questState.markDungeonCleared(QStringLiteral("region_1_dungeon"));
    questState.addPermanentBlessing(QStringLiteral("Blessing of Vigor"));
    questState.completeSpiritRun();
    questState.setEndingType(QStringLiteral("Balanced Ending"));
    ok &= require(questSave.isValid() && questState.saveWorldMemory(questSave.path()),
                  "side-quest progress should save successfully");
    GameState loadedQuestState;
    ok &= require(loadedQuestState.loadWorldMemory(questSave.path()),
                  "side-quest progress should load successfully");
    ok &= require(loadedQuestState.sideQuestStage(QStringLiteral("area1_temple_offering")) == 2,
                  "active side-quest stages must persist across save/load");
    ok &= require(loadedQuestState.hasItem(QStringLiteral("Recovered Temple Offering")),
                  "side-quest items must persist across save/load");
    ok &= require(loadedQuestState.upgradeRank(QStringLiteral("Warrior")) == 1
                      && loadedQuestState.equippedRelic() == QStringLiteral("Stone Ward Mask"),
                  "upgrade paths and equipped relics must persist");
    ok &= require(loadedQuestState.hasClearedDungeon(QStringLiteral("region_1_dungeon"))
                      && loadedQuestState.folklorePages().contains(QStringLiteral("page_test")),
                  "dungeon and folklore progress must persist");
    ok &= require(loadedQuestState.hasPermanentBlessing(QStringLiteral("Blessing of Vigor"))
                      && loadedQuestState.spiritRunsCompleted() == 1,
                  "Spirit Realm blessings and run count must persist");

    GameState utilityState;
    const QStringList utilityQuestIds{QStringLiteral("area1_temple_offering"), QStringLiteral("area2_repair_shrine"),
                                      QStringLiteral("area3_investigate_spirit"), QStringLiteral("area4_rescue_pilgrim")};
    const QStringList utilityItems{QStringLiteral("Ganesh's Protective Thread"), QStringLiteral("Birkha's Tempered Khukuri"),
                                   QStringLiteral("Forest Spirit Charm"), QStringLiteral("Snow Pilgrim Coat")};
    const QStringList utilityIds{QStringLiteral("thread_ward"), QStringLiteral("wind_step"),
                                 QStringLiteral("spirit_sight"), QStringLiteral("hearth_prayer")};
    for (int i = 0; i < utilityIds.size(); ++i) {
        utilityState.completeSideQuest(utilityQuestIds.at(i));
        utilityState.addItem(utilityItems.at(i));
        ok &= require(utilityState.hasUtility(utilityIds.at(i)),
                      "turning in each regional vow must unlock its matching battle utility");
        utilityState.removeItem(utilityItems.at(i));
        ok &= require(utilityState.hasUtility(utilityIds.at(i)),
                      "a learned utility must survive loss of its physical quest relic");
    }
    ok &= require(utilityState.unlockedUtilities().size() == 4,
                  "all four story vows should provide four distinct utilities");

    loadedQuestState.beginNewGamePlus();
    ok &= require(loadedQuestState.newGamePlusCycle() == 1
                      && loadedQuestState.upgradeRank(QStringLiteral("Warrior")) == 1,
                  "New Game+ must retain selected path upgrades");

    QTemporaryDir emptyInventorySave;
    GameState emptyInventoryState;
    while (!emptyInventoryState.inventory().isEmpty()) {
        emptyInventoryState.removeItem(emptyInventoryState.inventory().first());
    }
    emptyInventoryState.setLastDisasterBoss(15);
    ok &= require(emptyInventorySave.isValid() && emptyInventoryState.saveWorldMemory(emptyInventorySave.path()),
                  "an empty inventory should still save atomically");
    GameState loadedEmptyInventory;
    ok &= require(loadedEmptyInventory.loadWorldMemory(emptyInventorySave.path()),
                  "an empty-inventory save should load");
    ok &= require(loadedEmptyInventory.inventory().isEmpty(),
                  "an intentionally empty inventory must not receive free fallback items on load");
    ok &= require(loadedEmptyInventory.lastDisasterBoss() == 15,
                  "the last disaster trigger must persist across save/load");

    QTemporaryDir corruptSave;
    QFile corruptFile(corruptSave.path() + QStringLiteral("/world_remembers.json"));
    ok &= require(corruptFile.open(QIODevice::WriteOnly), "the corrupt-save fixture should be writable");
    corruptFile.write("{ this is not valid json");
    corruptFile.close();
    GameState stateBeforeCorruptLoad;
    stateBeforeCorruptLoad.setPlayerName(QStringLiteral("Unchanged"));
    ok &= require(!stateBeforeCorruptLoad.loadWorldMemory(corruptSave.path()),
                  "corrupt JSON must be rejected instead of treated as Continue data");
    ok &= require(stateBeforeCorruptLoad.playerName() == QStringLiteral("Unchanged"),
                  "rejecting a corrupt save must not partially mutate the current journey");

    QSet<QString> minibossNames;
    for (int area = 1; area <= 4; ++area) {
        GameState minibossState;
        minibossState.setBossNumber((area - 1) * 3 + 1);
        Enemy miniboss;
        miniboss.loadForBattle(QString::fromUtf8(TEST_ASSETS_ROOT), minibossState, false, true);
        minibossNames.insert(miniboss.name());
        ok &= require(!miniboss.sprite().isNull(), "every regional miniboss must have readable battle art");
    }
    ok &= require(minibossNames.size() == 4, "each story region must have a distinct miniboss");

    QSet<QString> bossIds;
    QSet<QString> bossNames;
    QSet<QString> bossMapSprites;
    QSet<QString> attackDecks;
    for (int bossNumber : {1, 4, 7, 10, 13, 14, 15, 16}) {
        const BossDefinition boss = bossDefinitionForNumber(bossNumber);
        bossIds.insert(boss.scriptedId(bossNumber));
        bossNames.insert(boss.displayName);
        bossMapSprites.insert(boss.mapSpriteFile);
        QString deck;
        for (int pattern : boss.attackPatterns) deck += QString::number(pattern) + QLatin1Char(',');
        attackDecks.insert(deck);
        const QFileInfo sprite(QString::fromUtf8(TEST_ASSETS_ROOT)
                               + QStringLiteral("/characters/") + boss.mapSpriteFile);
        ok &= require(sprite.isFile() && sprite.size() > 0,
                      "every catalog boss must have a packaged map sprite");
        for (const QString &emotion : {QStringLiteral("sad"), QStringLiteral("angry"), QStringLiteral("hurt")}) {
            const QFileInfo emotionSprite(QString::fromUtf8(TEST_ASSETS_ROOT)
                                          + QStringLiteral("/battle/emotions/%1_%2.png")
                                                .arg(boss.idPrefix, emotion));
            ok &= require(emotionSprite.isFile() && emotionSprite.size() > 0,
                          "every catalog boss must have packaged emotion PNGs");
        }
        GameState bossState;
        bossState.setBossNumber(bossNumber);
        Enemy loadedBoss;
        loadedBoss.loadForBattle(QString::fromUtf8(TEST_ASSETS_ROOT), bossState, true);
        ok &= require(loadedBoss.id() == boss.scriptedId(bossNumber),
                      "battle loading must use the same boss ID as map progression");
        ok &= require(loadedBoss.name() == boss.displayName,
                      "battle loading must use the same boss name as the overworld");
        ok &= require(!loadedBoss.sprite().isNull() && !loadedBoss.hitSprite().isNull(),
                      "every catalog boss must have readable battle art");
        ok &= require(!loadedBoss.sadSprite().isNull(),
                      "every catalog boss must have readable SAD battle art");
        ok &= require(!loadedBoss.angrySprite().isNull(),
                      "every catalog boss must have readable ANGRY battle art");
        ok &= require(!loadedBoss.hurtSprite().isNull(),
                      "every catalog boss must have readable HURT battle art");
    }
    ok &= require(bossIds.size() == 8, "scripted bosses must have unique progression IDs");
    ok &= require(bossNames.size() == 8, "the first eight encounters must have unique names");
    ok &= require(bossMapSprites.size() == 8, "the first eight encounters must have unique map art");
    ok &= require(attackDecks.size() == 8, "every boss archetype must have a distinct attack deck");

    Enemy timingEnemy;
    const int hpBeforeMiss = timingEnemy.hp();
    QString timingMessage;
    ok &= require(timingEnemy.receiveFightDamage(0.0, 1, &timingMessage) == 0,
                  "timing attacks outside the target must deal zero damage");
    ok &= require(timingEnemy.hp() == hpBeforeMiss,
                  "a missed timing attack must not reduce enemy HP");
    const int goodDamage = timingEnemy.receiveFightDamage(0.56, 1, &timingMessage);
    const int perfectDamage = timingEnemy.receiveFightDamage(0.50, 1, &timingMessage);
    ok &= require(goodDamage > 0 && perfectDamage > goodDamage,
                  "timing accuracy must scale damage from good to perfect");

    // Drive one full enemy turn into its adaptive segments. Deliberate right
    // then down movement exercises prediction, trail sampling and route-copy
    // hazards without reaching into BattleSystem's private implementation.
    GameState adaptiveBattleState;
    adaptiveBattleState.setPlayerMaxHp(500);
    adaptiveBattleState.setPlayerHp(500);
    adaptiveBattleState.completeSideQuest(QStringLiteral("area1_temple_offering"));
    adaptiveBattleState.addItem(QStringLiteral("Ganesh's Protective Thread"));
    BattleSystem adaptiveBattle(adaptiveBattleState);
    adaptiveBattle.load(QString::fromUtf8(TEST_ASSETS_ROOT));
    adaptiveBattle.startBattle(true);
    const int guardedEnemyHp = adaptiveBattle.enemyHp();
    ok &= require(adaptiveBattle.vowGuardActive(),
                  "story guardians must begin behind their regional Vow Guard");
    adaptiveBattle.keyPress(Qt::Key_Return);
    for (int elapsed = 0; elapsed < 2700; elapsed += 50) adaptiveBattle.update(50);
    ok &= require(adaptiveBattle.enemyHp() == guardedEnemyHp,
                  "attacks must not bypass the Vow Guard before using the earned utility");
    adaptiveBattle.keyPress(Qt::Key_2);
    ok &= require(!adaptiveBattle.vowGuardActive(),
                  "using the required regional utility must break the Vow Guard");
    adaptiveBattle.keyPress(Qt::Key_D);
    for (int elapsed = 0; elapsed < 2300; elapsed += 50) adaptiveBattle.update(50);
    adaptiveBattle.keyRelease(Qt::Key_D);
    adaptiveBattle.keyPress(Qt::Key_S);
    for (int elapsed = 0; elapsed < 2600; elapsed += 50) adaptiveBattle.update(50);
    adaptiveBattle.keyRelease(Qt::Key_S);
    ok &= require(adaptiveBattle.isActive(),
                  "adaptive boss dodge turn must remain active without crashing");
    ok &= require(adaptiveBattleState.playerHp() >= 0
                      && adaptiveBattleState.playerHp() <= adaptiveBattleState.playerMaxHp(),
                  "adaptive hazards must preserve valid player HP bounds");


    TileMap map;
    map.setVillageHeartlandMap();
    const QPoint decorationTile(10, 10);
    const int terrainBeforeCollision = map.tileAt(decorationTile.x(), decorationTile.y());
    map.addDecorationCollision(decorationTile);
    const QPoint adjacentDecorationTile(11, 10);
    map.addDecorationCollision(adjacentDecorationTile);
    ok &= require(map.tileAt(decorationTile.x(), decorationTile.y()) == terrainBeforeCollision,
                  "decoration collision must not overwrite visible terrain");
    ok &= require(map.collidesWithBlockedTile(QRectF(decorationTile.x() * TileMap::TileSize,
                                                     decorationTile.y() * TileMap::TileSize,
                                                     TileMap::TileSize,
                                                     TileMap::TileSize)),
                  "decoration collision must still block player movement");
    map.clearDecorationCollision();
    ok &= require(!map.collidesWithBlockedTile(QRectF(decorationTile.x() * TileMap::TileSize,
                                                      decorationTile.y() * TileMap::TileSize,
                                                      TileMap::TileSize,
                                                      TileMap::TileSize)),
                  "clearing decoration collision must restore terrain walkability");

    map.addDecorationCollision(decorationTile);
    map.addDecorationCollision(adjacentDecorationTile);
    map.removeDecorationCollision(decorationTile);
    ok &= require(!map.collidesWithBlockedTile(QRectF(decorationTile.x() * TileMap::TileSize,
                                                      decorationTile.y() * TileMap::TileSize,
                                                      TileMap::TileSize,
                                                      TileMap::TileSize)),
                  "an interaction clearing must remove only its requested decoration collision");
    ok &= require(map.collidesWithBlockedTile(QRectF(adjacentDecorationTile.x() * TileMap::TileSize,
                                                     adjacentDecorationTile.y() * TileMap::TileSize,
                                                     TileMap::TileSize,
                                                     TileMap::TileSize)),
                  "clearing one interaction tile must preserve nearby scenery collision");
    map.clearDecorationCollision();

    const QPoint caveWallTile(12, 10);
    map.addDecorationCollision(caveWallTile, true);
    map.removeDecorationCollision(caveWallTile);
    ok &= require(map.hasStructuralDecorationCollision(caveWallTile)
                      && map.isBlockedAtTile(caveWallTile),
                  "interaction cleanup must never erase structural cave or building collision");
    map.clearDecorationCollision();
    ok &= require(!map.hasDecorationCollision(caveWallTile),
                  "a full map reload must clear structural decoration collision");
    ok &= require(map.isBlockedTile(9999),
                  "unknown future tile IDs must fail closed until explicitly classified");

    NPC routineNpc(QStringLiteral("Routine Test"), QPoint(12, 12), QStringLiteral("player_male.png"), QStringList{}, NPC::Role::Villager);
    routineNpc.load(QString::fromUtf8(TEST_ASSETS_ROOT));
    routineNpc.setRoutine({QPoint(12, 12), QPoint(15, 12), QPoint(15, 14), QPoint(12, 14)},
                          NPC::Activity::Sweep, 24.0);
    const QPointF routineStart = routineNpc.center();
    bool routineStayedWalkable = true;
    for (int elapsed = 0; elapsed < 12000; elapsed += 50) {
        routineNpc.update(50, map, QPointF(-1000.0, -1000.0));
        routineStayedWalkable &= !map.collidesWithBlockedTile(routineNpc.collisionRect());
    }
    ok &= require(routineStayedWalkable && routineNpc.center() != routineStart,
                  "villager routines must move while keeping their feet out of blocked terrain");

    AmbientAnimal routineGoat(AmbientAnimal::Kind::Goat, QPoint(18, 12),
                              {QPoint(18, 12), QPoint(20, 12), QPoint(20, 14), QPoint(18, 14)});
    bool animalStayedWalkable = true;
    for (int elapsed = 0; elapsed < 12000; elapsed += 50) {
        routineGoat.update(50, map, QPointF(-1000.0, -1000.0));
        animalStayedWalkable &= !map.collidesWithBlockedTile(routineGoat.collisionRect());
    }
    ok &= require(animalStayedWalkable,
                  "ambient animals must remain inside walkable habitats");

    Player collisionPlayer;
    collisionPlayer.resetToSpawn(map);
    const QRectF villagerBlocker = collisionPlayer.collisionRect().translated(27.0, 0.0);
    collisionPlayer.keyPress(Qt::Key_D);
    for (int elapsed = 0; elapsed < 1000; elapsed += 16) {
        collisionPlayer.update(16, map, QSize(800, 800), 1.0, {villagerBlocker});
    }
    collisionPlayer.keyRelease(Qt::Key_D);
    ok &= require(!collisionPlayer.collisionRect().intersects(villagerBlocker),
                  "the player must not pass through a moving villager collider");

    map.setFrozenShrineMap();
    const QPoint shelterTestTile(10, 10);
    const int shelterOriginal = map.tileAt(shelterTestTile.x(), shelterTestTile.y());
    map.markShelter(shelterTestTile);
    map.clearTemporaryDisasterTiles();
    ok &= require(map.tileAt(shelterTestTile.x(), shelterTestTile.y()) == shelterOriginal,
                  "temporary disaster markers must restore the exact original terrain");

    map.setVillageHeartlandMap();
    QVector<QVector<int>> beforeFlood(map.mapHeight(), QVector<int>(map.mapWidth()));
    for (int y = 0; y < map.mapHeight(); ++y) {
        for (int x = 0; x < map.mapWidth(); ++x) beforeFlood[y][x] = map.tileAt(x, y);
    }
    const int waterBefore = map.waterTiles().size();
    map.expandWaterOnce();
    ok &= require(map.waterTiles().size() > waterBefore,
                  "the flood fixture should expand onto neighboring walkable terrain");
    map.clearTemporaryDisasterTiles();
    bool floodRestored = true;
    for (int y = 0; y < map.mapHeight(); ++y) {
        for (int x = 0; x < map.mapWidth(); ++x) floodRestored &= map.tileAt(x, y) == beforeFlood[y][x];
    }
    ok &= require(floodRestored, "ending a flood must restore every converted terrain tile");

    GameState disasterState;
    disasterState.setBossNumber(16); // boss 15 has just been completed
    map.setAreaMap(5, disasterState.bossNumber());
    DisasterSystem disasters;
    disasters.maybeStartForBoss(disasterState, map);
    ok &= require(disasters.isActive() && disasterState.lastDisasterBoss() == 15,
                  "a milestone boss should start exactly one persistent disaster challenge");
    disasters.reset(disasterState, map);
    disasters.maybeStartForBoss(disasterState, map);
    ok &= require(!disasters.isActive(),
                  "reloading a completed milestone must not repeat the same disaster trigger");

    for (int area = 1; area <= 4; ++area) {
        map.setAreaMap(area, (area - 1) * 3 + 1);
        ok &= require(!map.isBlockedTile(map.tileAt(map.spawnTile().x(), map.spawnTile().y())),
                      "handcrafted map spawn must be walkable");
        ok &= require(map.tileAt(map.exitTile().x(), map.exitTile().y()) == TileMap::ExitTile,
                      "handcrafted map must contain its exit marker");
        ok &= require(hasPathToExit(map),
                      "handcrafted map must have a walkable spawn-to-exit route");
        ok &= require(!containsTile(map, TileMap::NatureTile),
                      "handcrafted maps must not contain the old tree-icon placeholder tile");
    }

    for (int area = 1; area <= 4; ++area) {
        GameState decoratedState;
        decoratedState.setBossNumber((area - 1) * 3 + 1);
        DisasterSystem decoratedDisasters;
        OverworldScene decoratedScene(decoratedState, decoratedDisasters);
        decoratedScene.load(QString::fromUtf8(TEST_ASSETS_ROOT));
        ok &= require(decoratedScene.hasCollisionSafeSpawnToExitRoute(),
                      "every handcrafted area must keep a route after final scenery collision is applied");
        ok &= require(decoratedScene.requiredInteractionApproachesReachable(),
                      "every cave, sanctum, quest object, and NPC must have a collision-safe approach");
        QString actorProblem = decoratedScene.ambientActorCollisionProblem();
        bool actorsStayedSafe = actorProblem.isEmpty();
        for (int elapsed = 0; elapsed < 12000; elapsed += 50) {
            decoratedScene.update(50, QSize(800, 800), true);
            const QString currentProblem = decoratedScene.ambientActorCollisionProblem();
            if (actorProblem.isEmpty() && !currentProblem.isEmpty()) actorProblem = currentProblem;
            actorsStayedSafe &= currentProblem.isEmpty();
        }
        if (!actorsStayedSafe) {
            std::cerr << "Actor collision area " << area << ": "
                      << actorProblem.toStdString() << '\n';
        }
        ok &= require(actorsStayedSafe,
                      "authored villager and animal routines must stay out of final scenery collision");
    }

    for (int bossNumber : {13, 14, 25, 50}) {
        map.setAreaMap(5, bossNumber);
        ok &= require(hasPathToExit(map),
                      "procedural map must have a walkable spawn-to-exit route");
        ok &= require(!containsTile(map, TileMap::NatureTile),
                      "procedural maps must not contain the old tree-icon placeholder tile");
    }

    const QStringList animalSheets{
        QStringLiteral("dog_sheet.png"), QStringLiteral("horse_sheet.png"),
        QStringLiteral("cow_sheet.png"), QStringLiteral("chicken_sheet.png"),
        QStringLiteral("bird_sheet.png")
    };
    for (const QString &fileName : animalSheets) {
        const QString path = QString::fromUtf8(TEST_ASSETS_ROOT)
                             + QStringLiteral("/animals/") + fileName;
        const QImage sheet(path);
        ok &= require(!sheet.isNull() && sheet.hasAlphaChannel(),
                      "animal sprite sheets must be readable transparent PNGs");
        ok &= require(sheet.width() % 4 == 0 && sheet.height() % 4 == 0,
                      "animal sprite sheets must contain an even four-by-four frame grid");
        if (sheet.isNull() || sheet.width() % 4 != 0 || sheet.height() % 4 != 0) continue;

        const int frameWidth = sheet.width() / 4;
        const int frameHeight = sheet.height() / 4;
        bool everyFrameVisible = true;
        for (int row = 0; row < 4; ++row) {
            for (int column = 0; column < 4; ++column) {
                bool hasVisiblePixel = false;
                for (int y = row * frameHeight; y < (row + 1) * frameHeight && !hasVisiblePixel; ++y) {
                    for (int x = column * frameWidth; x < (column + 1) * frameWidth; ++x) {
                        if (sheet.pixelColor(x, y).alpha() > 32) {
                            hasVisiblePixel = true;
                            break;
                        }
                    }
                }
                everyFrameVisible &= hasVisiblePixel;
            }
        }
        ok &= require(everyFrameVisible,
                      "every direction and movement cell in an animal sheet must contain artwork");
    }

    int pngCount = 0;
    QDirIterator assets(QString::fromUtf8(TEST_ASSETS_ROOT),
                        QStringList{QStringLiteral("*.png")},
                        QDir::Files,
                        QDirIterator::Subdirectories);
    while (assets.hasNext()) {
        const QString path = assets.next();
        QImageReader reader(path);
        ok &= require(reader.canRead(), "every PNG asset must be readable by Qt");
        ok &= require(reader.size().isValid(), "every PNG asset must have valid dimensions");
        ++pngCount;
    }
    ok &= require(pngCount >= 50, "the packaged visual asset library should be present");

    const QStringList audioFiles{
        QStringLiteral("music/village.mp3"), QStringLiteral("music/battle.mp3"),
        QStringLiteral("music/boss.mp3"), QStringLiteral("sfx/step.wav"),
        QStringLiteral("sfx/hit.wav"), QStringLiteral("sfx/heal.wav"),
        QStringLiteral("sfx/bell.wav")
    };
    for (const QString &relativePath : audioFiles) {
        const QFileInfo audio(QString::fromUtf8(TEST_ASSETS_ROOT) + QLatin1Char('/') + relativePath);
        ok &= require(audio.isFile() && audio.size() > 44,
                      "required audio assets must exist and contain data");
    }

    const QString cinzelPath = QString::fromUtf8(TEST_ASSETS_ROOT)
                               + QStringLiteral("/fonts/Cinzel-Variable.ttf");
    const QFileInfo cinzelLicense(QString::fromUtf8(TEST_ASSETS_ROOT)
                                  + QStringLiteral("/fonts/OFL-Cinzel.txt"));
    const int cinzelFontId = QFontDatabase::addApplicationFont(cinzelPath);
    ok &= require(cinzelFontId >= 0 && QFontDatabase::applicationFontFamilies(cinzelFontId).contains(QStringLiteral("Cinzel")),
                  "the bundled Cinzel display font must load through Qt");
    ok &= require(cinzelLicense.isFile() && cinzelLicense.size() > 1000,
                  "the bundled Cinzel font must include its OFL license");

    return ok ? 0 : 1;
}
