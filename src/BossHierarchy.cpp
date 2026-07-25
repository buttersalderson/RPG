/*
    BossHierarchy.cpp
    Keeps encounter difficulty predictable and prevents separate systems from
    silently calculating different stats for the same guardian.
*/

#include "BossHierarchy.h"

#include "BossCatalog.h"

#include <QtMath>
#include <QtGlobal>
#include <cmath>

namespace
{
int baseDefense(BossRank rank)
{
    switch (rank) {
    case BossRank::WanderingSpirit: return 0;
    case BossRank::DungeonWarden: return 3;
    case BossRank::Guardian: return 4;
    case BossRank::HighGuardian: return 7;
    case BossRank::ElderGuardian: return 10;
    case BossRank::MythicGuardian: return 13;
    case BossRank::EchoLord: return 16;
    case BossRank::AscendantEcho: return 20;
    }
    return 0;
}

int phaseCount(BossRank rank)
{
    switch (rank) {
    case BossRank::WanderingSpirit: return 1;
    case BossRank::DungeonWarden:
    case BossRank::Guardian: return 2;
    default: return 3;
    }
}
}

BossRank bossRankForNumber(int bossNumber)
{
    const int number = qMax(1, bossNumber);
    if (number <= 3) return BossRank::Guardian;
    if (number <= 6) return BossRank::HighGuardian;
    if (number <= 9) return BossRank::ElderGuardian;
    if (number <= 12) return BossRank::MythicGuardian;
    if (number <= 20) return BossRank::EchoLord;
    return BossRank::AscendantEcho;
}

QString bossRankName(BossRank rank)
{
    switch (rank) {
    case BossRank::WanderingSpirit: return QStringLiteral("Wandering Spirit");
    case BossRank::DungeonWarden: return QStringLiteral("Dungeon Warden");
    case BossRank::Guardian: return QStringLiteral("Guardian");
    case BossRank::HighGuardian: return QStringLiteral("High Guardian");
    case BossRank::ElderGuardian: return QStringLiteral("Elder Guardian");
    case BossRank::MythicGuardian: return QStringLiteral("Mythic Guardian");
    case BossRank::EchoLord: return QStringLiteral("Echo Lord");
    case BossRank::AscendantEcho: return QStringLiteral("Ascendant Echo");
    }
    return QStringLiteral("Spirit");
}

BossCombatStats wanderingSpiritStats(int bossNumber, int newGamePlusCycle)
{
    BossCombatStats stats;
    stats.rank = BossRank::WanderingSpirit;
    stats.rankName = bossRankName(stats.rank);
    stats.level = qMax(1, bossNumber);
    stats.maxHp = qBound(1, 40 + stats.level * 9 + qMax(0, newGamePlusCycle) * 28, 1800);
    stats.attack = qBound(1, 7 + stats.level + qMax(0, newGamePlusCycle) * 3, 90);
    stats.defense = qMin(12, stats.level / 8);
    stats.rewardKarma = 1;
    stats.phaseCount = phaseCount(stats.rank);
    stats.projectileSpeed = qMin(6.2, 1.9 + 0.13 * stats.level + qMax(0, newGamePlusCycle) * 0.15);
    return stats;
}

BossCombatStats dungeonWardenStats(int areaNumber, int newGamePlusCycle)
{
    BossCombatStats stats;
    stats.rank = BossRank::DungeonWarden;
    stats.rankName = bossRankName(stats.rank);
    stats.level = qBound(1, areaNumber, 4);
    stats.maxHp = 105 + stats.level * 45 + qMax(0, newGamePlusCycle) * 35;
    stats.attack = 10 + stats.level * 4 + qMax(0, newGamePlusCycle) * 2;
    stats.defense = baseDefense(stats.rank) + stats.level;
    stats.rewardKarma = 3;
    stats.phaseCount = phaseCount(stats.rank);
    stats.projectileSpeed = 2.1 + stats.level * 0.25;
    return stats;
}

BossCombatStats scriptedBossStats(int bossNumber,
                                  const BossDefinition &definition,
                                  int newGamePlusCycle,
                                  const QString &spiritRealmModifier)
{
    BossCombatStats stats;
    stats.level = qMax(1, bossNumber);
    stats.rank = bossRankForNumber(stats.level);
    stats.rankName = bossRankName(stats.rank);

    const int storyExponent = qMin(12, stats.level - 1);
    const int echoLevel = qMax(0, stats.level - 13);
    const int cycle = qMax(0, newGamePlusCycle);
    const double echoHpScale = 1.0 + qMin(8.0, echoLevel * 0.085);
    const double echoAttackScale = 1.0 + qMin(1.5, echoLevel * 0.025);
    const double newGameHpScale = 1.0 + qMin(2.2, cycle * 0.22);
    const double newGameAttackScale = 1.0 + qMin(1.4, cycle * 0.14);

    stats.maxHp = qBound(1, qRound(120.0 * std::pow(1.17, storyExponent)
                                   * definition.hpScale * echoHpScale * newGameHpScale), 6000);
    stats.attack = qBound(1, qRound(12.0 * std::pow(1.10, storyExponent)
                                   * definition.damageScale * echoAttackScale * newGameAttackScale), 180);
    stats.defense = qMin(40, baseDefense(stats.rank) + storyExponent / 3
                              + echoLevel / 10 + cycle);
    stats.rewardKarma = 5 + static_cast<int>(stats.rank) * 2;
    stats.phaseCount = phaseCount(stats.rank);
    stats.projectileSpeed = qMin(7.5, 2.35 + 0.22 * storyExponent + definition.speedBonus
                                      + qMin(2.0, echoLevel * 0.035)
                                      + qMin(0.8, cycle * 0.16));

    if (spiritRealmModifier == QStringLiteral("Elite Spirits")) {
        stats.maxHp = qMin(6000, qRound(stats.maxHp * 1.28));
        stats.attack = qMin(180, qRound(stats.attack * 1.18));
        stats.defense = qMin(40, stats.defense + 3);
    } else if (spiritRealmModifier == QStringLiteral("Monsoon Rush")) {
        stats.projectileSpeed = qMin(7.5, stats.projectileSpeed + 0.35);
    }
    return stats;
}

int bossPhaseForHealth(const BossCombatStats &stats, int hp)
{
    return bossPhaseForHealth(stats.phaseCount, hp, stats.maxHp);
}

int bossPhaseForHealth(int phases, int hp, int maxHp)
{
    if (phases <= 1) return 0;
    const double ratio = static_cast<double>(qMax(0, hp)) / qMax(1, maxHp);
    if (phases == 2) return ratio <= 0.45 ? 1 : 0;
    if (ratio <= 0.25) return 2;
    if (ratio <= 0.60) return 1;
    return 0;
}

double bossStrikeTolerance(int bossNumber)
{
    // The original timing window was 0.08 on either side of center. Preserve
    // that onboarding window, then progressively narrow it to a fair floor.
    const int level = qMax(1, bossNumber);
    return qMax(0.045, 0.08 - qMin(0.035, (level - 1) * 0.0025));
}

int bossObstacleRandomChancePercent(int bossNumber)
{
    const int level = qMax(1, bossNumber);
    return qBound(10, 10 + (level - 1) * 4, 74);
}

int bossUnlockedObstaclePatternCount(int bossNumber)
{
    const int level = qMax(1, bossNumber);
    return qBound(4, 4 + (level - 1) / 2, 12);
}

double bossLowHealthDamageMultiplier(int bossNumber, int hp, int maxHp)
{
    const double healthRatio = static_cast<double>(qMax(0, hp)) / qMax(1, maxHp);
    if (healthRatio > 0.40) return 1.0;

    const int level = qMax(1, bossNumber);
    double multiplier = 1.20 + qMin(0.30, (level - 1) * 0.015);
    if (healthRatio <= 0.20) multiplier += 0.15;
    return qMin(1.65, multiplier);
}
