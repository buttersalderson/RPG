/*
    DamageSystem.h
    Shared player-strike and incoming-hazard damage calculations.
*/

#ifndef DAMAGESYSTEM_H
#define DAMAGESYSTEM_H

enum class StrikeGrade
{
    Miss,
    Good,
    Perfect
};

struct DamageResult
{
    StrikeGrade grade = StrikeGrade::Miss;
    int rawDamage = 0;
    int absorbedDamage = 0;
    int finalDamage = 0;
};

class DamageSystem
{
public:
    static DamageResult playerStrike(double timing01, int playerPower, int targetMaxHp, int targetDefense);
    static DamageResult itemStrike(int baseDamage, int targetMaxHp, int targetDefense);
    static DamageResult hazardHit(int attackerPower,
                                  double hazardScale,
                                  int phase,
                                  int reductionPercent,
                                  double vulnerabilityBonus = 0.0);
    static DamageResult scriptedBossHazardHit(int attackerPower,
                                              double hazardScale,
                                              int phase,
                                              int reductionPercent,
                                              int playerMaxHp,
                                              double vulnerabilityBonus = 0.0);
};

#endif // DAMAGESYSTEM_H
