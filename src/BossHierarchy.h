/*
    BossHierarchy.h
    One authoritative progression ladder for encounter rank, stats, and phases.
*/

#ifndef BOSSHIERARCHY_H
#define BOSSHIERARCHY_H

#include <QString>

struct BossDefinition;

enum class BossRank
{
    WanderingSpirit,
    DungeonWarden,
    Guardian,
    HighGuardian,
    ElderGuardian,
    MythicGuardian,
    EchoLord,
    AscendantEcho
};

struct BossCombatStats
{
    BossRank rank = BossRank::WanderingSpirit;
    QString rankName;
    int level = 1;
    int maxHp = 80;
    int attack = 10;
    int defense = 0;
    int rewardKarma = 0;
    int phaseCount = 1;
    double projectileSpeed = 2.0;
};

BossRank bossRankForNumber(int bossNumber);
QString bossRankName(BossRank rank);
BossCombatStats wanderingSpiritStats(int bossNumber, int newGamePlusCycle);
BossCombatStats dungeonWardenStats(int areaNumber, int newGamePlusCycle);
BossCombatStats scriptedBossStats(int bossNumber,
                                  const BossDefinition &definition,
                                  int newGamePlusCycle = 0,
                                  const QString &spiritRealmModifier = QString());
int bossPhaseForHealth(const BossCombatStats &stats, int hp);
int bossPhaseForHealth(int phaseCount, int hp, int maxHp);
double bossStrikeTolerance(int bossNumber);
int bossObstacleRandomChancePercent(int bossNumber);
int bossUnlockedObstaclePatternCount(int bossNumber);
double bossLowHealthDamageMultiplier(int bossNumber, int hp, int maxHp);

#endif // BOSSHIERARCHY_H
