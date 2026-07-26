/*
    Enemy.cpp
    Implements enemy stats, infinite scaling, ACT behavior, and item reactions.
*/

#include "Enemy.h"
#include "BossCatalog.h"
#include "BossHierarchy.h"
#include "DamageSystem.h"
#include "GameState.h"

#include <QDebug>
#include <QDir>
#include <QImage>
#include <QtMath>
#include <QtGlobal>

namespace
{
bool looksWhite(const QColor &color)
{
    const int high = qMax(color.red(), qMax(color.green(), color.blue()));
    const int low = qMin(color.red(), qMin(color.green(), color.blue()));
    return color.alpha() > 0 && color.red() >= 225 && color.green() >= 225
        && color.blue() >= 225 && high - low <= 35;
}

QPixmap loadCleanedPixmap(const QString &path)
{
    QPixmap source(path);
    if (source.isNull()) return source;
    QImage image = source.toImage().convertToFormat(QImage::Format_ARGB32);
    int whiteCorners = 0;
    const QPoint corners[] = {QPoint(0, 0), QPoint(image.width() - 1, 0),
                              QPoint(0, image.height() - 1), QPoint(image.width() - 1, image.height() - 1)};
    for (const QPoint &point : corners) {
        if (looksWhite(QColor::fromRgba(image.pixel(point)))) ++whiteCorners;
    }
    if (whiteCorners < 2) return source;

    for (int y = 0; y < image.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const QColor color = QColor::fromRgba(line[x]);
            if (looksWhite(color)) line[x] = qRgba(color.red(), color.green(), color.blue(), 0);
        }
    }
    return QPixmap::fromImage(image);
}
}

Enemy::Enemy()
    : m_hp(80),
      m_maxHp(80),
      m_damage(10),
      m_defense(0),
      m_phaseCount(1),
      m_projectileSpeed(2.0),
      m_tired(0),
      m_tiredMax(2),
      m_marigoldOffers(0),
      m_accentColor(120, 210, 255),
      m_rankName(bossRankName(BossRank::WanderingSpirit)),
      m_visualVariant(0)
{
}

void Enemy::loadForBattle(const QString &assetsRootPath, const GameState &state, bool scriptedBossBattle,
                          bool dungeonMinibossBattle)
{
    m_sprite = QPixmap();
    m_hitSprite = QPixmap();
    m_sadSprite = QPixmap();
    m_angrySprite = QPixmap();
    m_hurtSprite = QPixmap();
    m_encounterLine.clear();
    m_approachLine.clear();

    const int bossNumber = qMax(1, state.bossNumber());
    if (dungeonMinibossBattle) {
        const int area = qBound(1, state.currentAreaNumber(), 4);
        const BossCombatStats combat = dungeonWardenStats(area, state.newGamePlusCycle());
        const QStringList names{QStringLiteral("Landslide Golem"), QStringLiteral("Cave Imp Matriarch"),
                                QStringLiteral("Shadow Crow Alpha"), QStringLiteral("Ice Wraith Keeper")};
        const QStringList sprites{QStringLiteral("landslide_rock_beast.png"), QStringLiteral("cave_imp.png"),
                                  QStringLiteral("shadow_crow_spirit.png"), QStringLiteral("ice_wraith.png")};
        const QVector<QVector<int>> decks{{4, 6, 8}, {1, 3, 7}, {9, 7, 5}, {0, 2, 10}};
        m_id = QStringLiteral("region_%1_miniboss").arg(area);
        m_name = names.at(area - 1);
        m_maxHp = combat.maxHp;
        m_hp = m_maxHp;
        m_damage = combat.attack;
        m_defense = combat.defense;
        m_phaseCount = combat.phaseCount;
        m_rankName = combat.rankName;
        m_projectileSpeed = combat.projectileSpeed;
        m_tired = 0;
        m_tiredMax = 3;
        m_marigoldOffers = 0;
        m_actOptions = QStringList{QStringLiteral("Study Weakness"), QStringLiteral("Offer Peace"), QStringLiteral("Invoke Folklore")};
        m_actResponses = QStringList{QStringLiteral("You notice the rhythm behind its guard."),
                                     QStringLiteral("The miniboss pauses at the unexpected kindness."),
                                     QStringLiteral("An old village story unsettles the guarding spirit.")};
        m_actTiredness = QVector<int>{1, 1, 1};
        m_attackPatterns = decks.at(area - 1);
        m_killDialog = QStringLiteral("The dungeon guardian falls and the sealed cache opens.");
        m_spareDialog = QStringLiteral("The guardian accepts your purpose and opens the sealed cache.");
        m_accentColor = QVector<QColor>{QColor(168, 118, 73), QColor(230, 105, 54),
                                        QColor(92, 73, 145), QColor(115, 198, 238)}.at(area - 1);
        m_portraitFile = sprites.at(area - 1);
        const QStringList encounters{
            QStringLiteral("The cairn explodes upward. A Landslide Golem locks the cache beneath its stone fists."),
            QStringLiteral("Blue fire races around the chamber as the Cave Imp Matriarch drops from the ceiling."),
            QStringLiteral("Every candle dies. The Shadow Crow Alpha unfolds from the gate's reflection."),
            QStringLiteral("The floor freezes underfoot as the Ice Wraith Keeper seals the final lock.")
        };
        const QStringList approaches{
            QStringLiteral("Falling stone telegraphs each lane before impact."),
            QStringLiteral("Khyaak's brood mixes ricocheting fire with sudden charges."),
            QStringLiteral("The crow marks safe ground, then punishes anyone who trusts it too long."),
            QStringLiteral("Blue frost punishes movement; orange frost punishes hesitation.")
        };
        m_encounterLine = encounters.at(area - 1);
        m_approachLine = approaches.at(area - 1);
        m_visualVariant = area;
        const QString path = QDir(assetsRootPath).filePath(QStringLiteral("characters/%1").arg(sprites.at(area - 1)));
        m_sprite = loadCleanedPixmap(path);
        m_hitSprite = m_sprite;
        m_sadSprite = m_sprite;
        m_angrySprite = m_sprite;
        m_hurtSprite = m_sprite;
        return;
    }
    if (!scriptedBossBattle) {
        const BossCombatStats combat = wanderingSpiritStats(bossNumber, state.newGamePlusCycle());
        m_id = QStringLiteral("ban_jhankri_%1").arg(bossNumber);
        m_name = state.currentAreaNumber() >= 4 ? QStringLiteral("Icebound Ban Jhankri") : QStringLiteral("Ban Jhankri");
        m_maxHp = combat.maxHp;
        m_hp = m_maxHp;
        m_damage = combat.attack;
        m_defense = combat.defense;
        m_phaseCount = combat.phaseCount;
        m_rankName = combat.rankName;
        m_projectileSpeed = combat.projectileSpeed;
        m_tired = 0;
        m_tiredMax = 2;
        m_marigoldOffers = 0;
        m_actOptions = QStringList{QStringLiteral("Observe Mask"), QStringLiteral("Offer Rice"), QStringLiteral("Sing Dhun")};
        m_actResponses = QStringList{
            QStringLiteral("You study the mask instead of attacking. It hesitates."),
            QStringLiteral("You leave rice at its feet. The masked spirit calms."),
            QStringLiteral("The dhun confuses the masked spirit. It lowers its claws.")};
        m_actTiredness = QVector<int>{1, 1, 1};
        m_attackPatterns = QVector<int>{1, 3, 5, 7};
        m_killDialog = QStringLiteral("The pines fall still. Even the wind hides.");
        m_spareDialog = QStringLiteral("The Ban Jhankri melts into the shadows and leaves the trail quiet.");
        m_accentColor = QColor(118, 220, 112);
        m_portraitFile = QStringLiteral("ban_jhankri.png");
        m_encounterLine = QStringLiteral("A Ban Jhankri drops from the pines, mask tilted toward your heartbeat.");
        m_approachLine = QStringLiteral("Watch the corners; the trickster attacks from wherever you stop looking.");
        m_visualVariant = 0;

        const QString path = QDir(assetsRootPath).filePath(QStringLiteral("battle/ban_jhankri_battle.png"));
        m_sprite = loadCleanedPixmap(path);
        m_hitSprite = m_sprite;
        if (!m_sprite.isNull()) {
            qDebug() << "Enemy sprite loaded:" << path;
        } else {
            qWarning() << "Enemy sprite missing, using fallback:" << path;
        }
        return;
    }

    const BossDefinition boss = bossDefinitionForNumber(bossNumber);
    const BossCombatStats combat = scriptedBossStats(bossNumber, boss, state.newGamePlusCycle(),
                                                      state.currentAreaNumber() == 5
                                                          ? state.spiritRealmModifier() : QString());
    m_id = boss.scriptedId(bossNumber);
    m_name = boss.displayName;
    m_maxHp = combat.maxHp;
    m_hp = m_maxHp;
    m_damage = combat.attack;
    m_defense = combat.defense;
    m_phaseCount = combat.phaseCount;
    m_rankName = combat.rankName;
    m_projectileSpeed = combat.projectileSpeed;
    m_attackPatterns = boss.attackPatterns;
    m_tired = 0;
    m_tiredMax = boss.tiredMax;
    m_marigoldOffers = 0;
    m_actOptions = boss.actOptions;
    m_actResponses = boss.actResponses;
    m_actTiredness = boss.actTiredness;
    m_killDialog = boss.killDialog;
    m_spareDialog = boss.spareDialog;
    m_accentColor = boss.accentColor;
    m_portraitFile = boss.portraitFile;
    m_encounterLine = boss.encounterLine;
    m_approachLine = boss.approachLine;
    m_visualVariant = boss.visualVariant;

    const QString spritePath = QDir(assetsRootPath).filePath(QStringLiteral("battle/%1").arg(boss.battleSpriteFile));
    const QString hitPath = QDir(assetsRootPath).filePath(QStringLiteral("battle/%1").arg(boss.hitSpriteFile));
    m_sprite = loadCleanedPixmap(spritePath);
    m_hitSprite = loadCleanedPixmap(hitPath);
    const QDir emotionDir(QDir(assetsRootPath).filePath(QStringLiteral("battle/emotions")));
    m_sadSprite = loadCleanedPixmap(emotionDir.filePath(QStringLiteral("%1_sad.png").arg(boss.idPrefix)));
    m_angrySprite = loadCleanedPixmap(emotionDir.filePath(QStringLiteral("%1_angry.png").arg(boss.idPrefix)));
    m_hurtSprite = loadCleanedPixmap(emotionDir.filePath(QStringLiteral("%1_hurt.png").arg(boss.idPrefix)));
    if (m_sadSprite.isNull()) m_sadSprite = m_sprite;
    if (m_angrySprite.isNull()) m_angrySprite = m_sprite;
    if (m_hurtSprite.isNull()) m_hurtSprite = m_hitSprite.isNull() ? m_sprite : m_hitSprite;
    if (!m_sprite.isNull()) {
        qDebug() << "Enemy sprite loaded:" << spritePath;
    } else {
        qWarning() << "Enemy sprite missing, using fallback:" << spritePath;
    }
}

QString Enemy::id() const { return m_id; }
QString Enemy::name() const { return m_name; }
int Enemy::hp() const { return m_hp; }
int Enemy::maxHp() const { return m_maxHp; }
int Enemy::damage() const { return m_damage; }
int Enemy::defense() const { return m_defense; }
QString Enemy::rankName() const { return m_rankName; }
QString Enemy::encounterLine() const { return m_encounterLine; }
QString Enemy::approachLine() const { return m_approachLine; }
double Enemy::projectileSpeed() const { return m_projectileSpeed; }
int Enemy::tired() const { return m_tired; }
int Enemy::tiredMax() const { return m_tiredMax; }
QStringList Enemy::actOptions() const { return m_actOptions; }
int Enemy::patternForTurn(int turnNumber, int phase, int segment) const
{
    if (m_attackPatterns.isEmpty()) return 0;
    const int index = qMax(0, turnNumber - 1) + qMax(0, phase) * 2 + qMax(0, segment);
    return m_attackPatterns.at(index % m_attackPatterns.size());
}
QColor Enemy::accentColor() const { return m_accentColor; }
QString Enemy::portraitFile() const { return m_portraitFile; }
int Enemy::visualVariant() const { return m_visualVariant; }
QPixmap Enemy::sprite() const { return m_sprite; }
QPixmap Enemy::hitSprite() const { return m_hitSprite; }
QPixmap Enemy::sadSprite() const { return m_sadSprite; }
QPixmap Enemy::angrySprite() const { return m_angrySprite; }
QPixmap Enemy::hurtSprite() const { return m_hurtSprite; }
bool Enemy::isDefeated() const { return m_hp <= 0; }
bool Enemy::canSpare() const { return m_tired >= m_tiredMax; }
int Enemy::phaseForCurrentHealth() const
{
    return bossPhaseForHealth(m_phaseCount, m_hp, m_maxHp);
}
QString Enemy::killDialog() const { return m_killDialog; }
QString Enemy::spareDialog() const { return m_spareDialog; }

QString Enemy::displayValue(int value) const
{
    return value > 9999 ? QStringLiteral("???") : QString::number(value);
}

int Enemy::receiveFightDamage(double timing01, int playerStrength, QString *message)
{
    const DamageResult result = DamageSystem::playerStrike(timing01, playerStrength, m_maxHp, m_defense);
    const int damage = result.finalDamage;
    m_hp = qMax(0, m_hp - damage);
    if (message) {
        *message = result.grade == StrikeGrade::Perfect
            ? QStringLiteral("Perfect strike! %1 takes %2 damage (%3 blocked by DEF).")
                  .arg(m_name).arg(damage).arg(result.absorbedDamage)
            : (result.grade == StrikeGrade::Good
               ? QStringLiteral("Good strike! %1 takes %2 damage (%3 blocked by DEF).")
                     .arg(m_name).arg(damage).arg(result.absorbedDamage)
               : QStringLiteral("Miss! The marker was outside the lit target; %1 takes no damage.").arg(m_name));
    }
    return damage;
}

QString Enemy::performAct(int optionIndex, int resolveBonus)
{
    if (optionIndex < 0 || optionIndex >= m_actOptions.size()) {
        return QStringLiteral("You hesitate. The mountain wind grows louder.");
    }

    ++m_marigoldOffers;
    const int tiredness = (optionIndex < m_actTiredness.size() ? qMax(0, m_actTiredness.at(optionIndex)) : 0)
                          + qMax(0, resolveBonus);
    m_tired = qMin(m_tiredMax, m_tired + tiredness);
    const QString response = optionIndex < m_actResponses.size()
        ? m_actResponses.at(optionIndex)
        : QStringLiteral("The spirit watches your choice in silence.");
    if (m_tired >= m_tiredMax) {
        return QStringLiteral("%1  SPARE is ready.").arg(response);
    }
    return QStringLiteral("%1  Resolve %2/%3.").arg(response).arg(m_tired).arg(m_tiredMax);
}

QString Enemy::useItem(const QString &itemName, GameState &state)
{
    if (QString::compare(itemName, QStringLiteral("Sel Roti"), Qt::CaseInsensitive) == 0) {
        if (state.removeItem(QStringLiteral("Sel Roti"))) {
            state.healPlayer(20);
            return QStringLiteral("You eat Sel Roti. HP restored by 20.");
        }
        return QStringLiteral("No Sel Roti left.");
    }

    if (QString::compare(itemName, QStringLiteral("Marigold Mala"), Qt::CaseInsensitive) == 0) {
        if (state.removeItem(QStringLiteral("Marigold Mala"))) {
            setPacified();
            return QStringLiteral("You raise the Marigold Mala. The spirit remembers warmth. SPARE is ready.");
        }
        return QStringLiteral("No Marigold Mala left.");
    }

    if (QString::compare(itemName, QStringLiteral("Khukuri"), Qt::CaseInsensitive) == 0) {
        if (state.removeItem(QStringLiteral("Khukuri"))) {
            const DamageResult result = DamageSystem::itemStrike(35 + state.playerStrength() * 4,
                                                                  m_maxHp, m_defense);
            m_hp = qMax(0, m_hp - result.finalDamage);
            return QStringLiteral("You use the Khukuri carefully. %1 takes %2 damage (%3 blocked by DEF).")
                .arg(m_name).arg(result.finalDamage).arg(result.absorbedDamage);
        }
        return QStringLiteral("No Khukuri left.");
    }

    if (QString::compare(itemName, QStringLiteral("Forest Herb"), Qt::CaseInsensitive) == 0) {
        if (state.removeItem(QStringLiteral("Forest Herb"))) {
            state.healPlayer(12);
            return QStringLiteral("You chew the forest herb. HP restored by 12.");
        }
        return QStringLiteral("No Forest Herb left.");
    }

    return QStringLiteral("That item cannot be used here.");
}

void Enemy::setPacified()
{
    m_tired = m_tiredMax;
}
