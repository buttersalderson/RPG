/*
    InfiniteProgression.h
    Calculates scaled boss stats and area unlock descriptions.
*/

#ifndef INFINITEPROGRESSION_H
#define INFINITEPROGRESSION_H

#include <QString>

struct BossStats
{
    QString bossId;
    QString displayName;
    int level;
    int maxHp;
    int attack;
    int defense;
    int rewardKarma;
    int bulletCount;
    double bulletSpeed;
};

class InfiniteProgression
{
public:
    InfiniteProgression();
    BossStats statsForBoss(const QString &bossId, int timesDefeated, int playerKarma) const;
    BossStats statsForBossNumber(int bossNumber) const;
    QString describeStats(const BossStats &stats) const;
    QString displayValue(int value) const;
    QString areaNameForBoss(int bossNumber) const;
};

#endif // INFINITEPROGRESSION_H
