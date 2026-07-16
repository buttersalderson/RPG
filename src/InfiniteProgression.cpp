/*
    InfiniteProgression.cpp
    Implements infinite boss scaling using the formulas from the design prompt.
*/

#include "InfiniteProgression.h"
#include "BossCatalog.h"

#include <QtGlobal>
#include <cmath>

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
    BossStats stats;
    stats.bossId = boss.scriptedId(n);
    stats.displayName = boss.displayName;
    stats.level = n;
    stats.maxHp = qRound(80.0 * std::pow(1.15, n - 1) * boss.hpScale);
    stats.attack = qRound(10.0 * std::pow(1.10, n - 1) * boss.damageScale);
    stats.defense = qMax(0, n / 4);
    stats.rewardKarma = 10;
    stats.bulletCount = boss.attackPatterns.size() + n;
    stats.bulletSpeed = 2.0 + (0.2 * (n - 1)) + boss.speedBonus;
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
