/*
    InfiniteProgression.cpp
    Implements infinite boss scaling using the formulas from the design prompt.
*/

#include "InfiniteProgression.h"
#include "BossCatalog.h"
#include "BossHierarchy.h"

#include <QtGlobal>

InfiniteProgression::InfiniteProgression() = default;

BossStats InfiniteProgression::statsForBoss(const QString &bossId, int timesDefeated, int playerKarma) const
{
    Q_UNUSED(playerKarma);
    BossStats stats = statsForBossNumber(qMax(1, timesDefeated + 1));
    stats.bossId = bossId.trimmed().isEmpty() ? bossDefinitionForNumber(1).idPrefix : bossId.trimmed();
    return stats;
}

BossStats InfiniteProgression::statsForBossNumber(int bossNumber) const
{
    const int n = qMax(1, bossNumber);
    const BossDefinition boss = bossDefinitionForNumber(n);
    const BossCombatStats combat = scriptedBossStats(n, boss);
    BossStats stats;
    stats.bossId = boss.scriptedId(n);
    stats.displayName = boss.displayName;
    stats.level = n;
    stats.maxHp = combat.maxHp;
    stats.attack = combat.attack;
    stats.defense = combat.defense;
    stats.rewardKarma = combat.rewardKarma;
    stats.bulletCount = static_cast<int>(boss.attackPatterns.size()) + n;
    stats.bulletSpeed = combat.projectileSpeed;
    return stats;
}

QString InfiniteProgression::describeStats(const BossStats &stats) const
{
    return QStringLiteral("%1 Boss %2  HP:%3  DMG:%4  SPD:%5")
        .arg(stats.displayName)
        .arg(stats.level)
        .arg(displayValue(stats.maxHp))
        .arg(displayValue(stats.attack))
        .arg(stats.bulletSpeed, 0, 'f', 1);
}

QString InfiniteProgression::displayValue(int value) const
{
    return value > 9999 ? QStringLiteral("???") : QString::number(value);
}

QString InfiniteProgression::areaNameForBoss(int bossNumber) const
{
    if (bossNumber <= 3) return QStringLiteral("Kathmandu Durbar Square");
    if (bossNumber <= 6) return QStringLiteral("Mountain Village - Mustang");
    if (bossNumber <= 9) return QStringLiteral("Himalayan Forest Pass");
    if (bossNumber <= 12) return QStringLiteral("Ancient Temple Ruins");
    return QStringLiteral("Spirit Realm");
}
