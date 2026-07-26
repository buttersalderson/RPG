#include "DamageSystem.h"

#include <QtMath>
#include <QtGlobal>
#include <cmath>

namespace
{
DamageResult mitigate(StrikeGrade grade, int rawDamage, int defense)
{
    DamageResult result;
    result.grade = grade;
    result.rawDamage = qMax(0, rawDamage);
    if (result.rawDamage <= 0) return result;

    const int safeDefense = qBound(0, defense, 100);
    result.finalDamage = qMax(1, qRound(result.rawDamage * (100.0 / (100.0 + safeDefense))));
    result.absorbedDamage = result.rawDamage - result.finalDamage;
    return result;
}
}

DamageResult DamageSystem::playerStrike(double timing01, int playerPower, int targetMaxHp, int targetDefense)
{
    const double distance = std::abs(timing01 - 0.5);
    if (distance > 0.08) return DamageResult{};

    const int power = qBound(1, playerPower, 10000);
    const bool perfect = distance <= 0.025;
    const StrikeGrade grade = perfect ? StrikeGrade::Perfect : StrikeGrade::Good;
    const double accuracy = perfect ? 1.25 : 0.72 + (0.08 - distance) / 0.055 * 0.28;
    const int baseDamage = 16 + power * 6;
    const double healthShare = perfect ? 0.075 : 0.045;
    const int progressionFloor = qRound(qMax(1, targetMaxHp) * healthShare);
    const int rawDamage = qMax(progressionFloor, qRound(baseDamage * accuracy));
    return mitigate(grade, rawDamage, targetDefense);
}

DamageResult DamageSystem::itemStrike(int baseDamage, int targetMaxHp, int targetDefense)
{
    const int progressionFloor = qRound(qMax(1, targetMaxHp) * 0.055);
    return mitigate(StrikeGrade::Good, qMax(qMax(1, baseDamage), progressionFloor), targetDefense);
}

DamageResult DamageSystem::hazardHit(int attackerPower,
                                    double hazardScale,
                                    int phase,
                                    int reductionPercent,
                                    double vulnerabilityBonus)
{
    DamageResult result;
    result.grade = StrikeGrade::Good;
    const double phaseScale = qBound(0, phase, 2) * 0.05;
    const double totalScale = qMax(0.05, hazardScale + phaseScale + qMax(0.0, vulnerabilityBonus));
    result.rawDamage = qMax(1, qRound(qMax(1, attackerPower) * totalScale));
    const int reduction = qBound(0, reductionPercent, 80);
    result.finalDamage = qMax(1, qRound(result.rawDamage * (1.0 - reduction / 100.0)));
    result.absorbedDamage = result.rawDamage - result.finalDamage;
    return result;
}

DamageResult DamageSystem::scriptedBossHazardHit(int attackerPower,
                                                double hazardScale,
                                                int phase,
                                                int reductionPercent,
                                                int playerMaxHp,
                                                double vulnerabilityBonus)
{
    DamageResult result = hazardHit(attackerPower, hazardScale, phase, reductionPercent,
                                    vulnerabilityBonus);

    // A clean boss hit is always a major mistake: three unblocked hits from
    // full health must be enough to end the battle, even after HP upgrades.
    const int threeHitFloor = qCeil(qMax(1, playerMaxHp) / 3.0);
    if (result.finalDamage < threeHitFloor) {
        result.finalDamage = threeHitFloor;
        result.rawDamage = result.finalDamage + result.absorbedDamage;
    }
    return result;
}
