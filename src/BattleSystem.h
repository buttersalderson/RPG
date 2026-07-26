/*
    BattleSystem.h
    Undertale-style battle screen: menu turns, timing attack, ACT/ITEM/MERCY,
    bullet hell enemy turns, victory/defeat, and battle particles.
*/

#ifndef BATTLESYSTEM_H
#define BATTLESYSTEM_H

#include "Enemy.h"

#include <QColor>
#include <QHash>
#include <QPointF>
#include <QPixmap>
#include <QRect>
#include <QRectF>
#include <QSet>
#include <QString>
#include <QVector>

class GameState;
class QPainter;
class QSize;

class BattleSystem
{
public:
    enum class Result
    {
        None,
        Killed,
        Spared,
        Fled,
        Defeated
    };

    BattleSystem(GameState &state);

    void load(const QString &assetsRootPath);
    void startBattle(bool scriptedBossBattle, bool dungeonMinibossBattle = false);
    void update(int deltaMs);
    void draw(QPainter &painter, const QSize &viewportSize) const;
    void keyPress(int key);
    void keyRelease(int key);
    void mousePress(const QPointF &logicalPosition, const QSize &viewportSize);

    bool isActive() const;
    bool isFinished() const;
    Result result() const;
    QString resultDialog() const;
    QString enemyId() const;
    QString enemyName() const;
    QString enemyPortraitFile() const;
    int enemyHp() const;
    bool vowGuardActive() const;
    bool mercyAvailable() const;
    bool mercySealedByVowGuard() const;

    bool consumeHitSoundRequest();
    bool consumeHealSoundRequest();

private:
    enum class Phase
    {
        Menu,
        FightBar,
        ActMenu,
        ItemMenu,
        MercyMenu,
        EnemyTurn,
        Victory,
        Defeat
    };

    struct Bullet
    {
        QPointF position;
        QPointF velocity;
        double radius;
        int ageMs;
        QColor color;
        int type = 0;
        int collisionRule = 0; // 0 normal, 1 blue/hurts while moving, 2 orange/hurts while still
        int behavior = 0;      // 0 ballistic, 1 predictive seeker, 2 delayed movement echo
        QPointF target;
        int warningMs = 0;
    };

    struct Particle
    {
        QPointF position;
        QPointF velocity;
        QColor color;
        int lifeMs;
    };

    enum class EnemyMood
    {
        Calm,
        Hurt,
        Angry,
        Sad
    };

    GameState &m_state;
    QString m_assetsRootPath;
    QHash<QString, QPixmap> m_battleBackgrounds;
    Enemy m_enemy;
    Phase m_phase;
    Result m_result;
    bool m_active;
    bool m_scriptedBossBattle;
    bool m_dungeonMinibossBattle;

    QRectF m_dodgeBox;
    QPointF m_heartPosition;
    QVector<Bullet> m_bullets;
    QVector<Particle> m_particles;
    QSet<int> m_pressedKeys;

    int m_menuIndex;
    int m_submenuIndex;
    int m_phaseTimerMs;
    int m_spawnTimerMs;
    int m_patternIndex;
    int m_enemyTurnNumber;
    double m_attackMarker;
    double m_attackMarkerVelocity;
    QString m_message;
    QString m_resultDialog;
    bool m_hitSoundRequested;
    bool m_healSoundRequested;
    int m_enemyFlashMs;
    int m_heartInvincibleMs;
    int m_lastDamageTaken;
    bool m_heartMoving;
    int m_abilityCooldownMs;
    int m_shieldMs;
    int m_dashInvincibleMs;
    int m_lastAnnouncedEnemyPhase;
    int m_utilityGuardCharges;
    bool m_vowUtilityRequired;
    bool m_vowUtilityDemonstrated;
    QVector<QPointF> m_heartTrail;
    QPointF m_recentHeartVelocity;
    int m_trailSampleTimerMs;
    int m_stillnessMs;
    int m_traceSpawnCursor;
    int m_lastAdaptiveSegment;
    bool m_lowHealthEnrageAnnounced;

    void drawTopArea(QPainter &painter, const QSize &viewportSize) const;
    void drawBattleBackdrop(QPainter &painter, const QSize &viewportSize) const;
    const QPixmap *battleBackground() const;
    void drawDodgeBox(QPainter &painter) const;
    void drawBottomMenu(QPainter &painter, const QSize &viewportSize) const;
    void drawFightBar(QPainter &painter, const QSize &viewportSize) const;
    void drawSubmenu(QPainter &painter, const QSize &viewportSize, const QStringList &options, const QString &title) const;
    void drawParticles(QPainter &painter) const;

    QRect battleMenuButtonRect(int index) const;
    QRect fightTimingBarRect(const QSize &viewportSize) const;
    QRect submenuRowRect(int index, const QSize &viewportSize) const;
    int submenuOptionCount() const;
    QStringList currentActOptions() const;
    void confirm();
    void cancelSubmenu();
    EnemyMood enemyMood() const;
    void startEnemyTurn(const QString &message);
    void updateEnemyTurn(int deltaMs);
    int enemyPhase() const;
    int effectiveEnemyDamage() const;
    int randomizedBossPattern(int basePattern) const;
    int enemyTurnDurationMs() const;
    QString patternTelegraph(int pattern) const;
    int adaptivePatternForPlayer(int basePattern, int segment) const;
    QPointF predictedHeartPosition(double secondsAhead) const;
    bool playerIsLooping() const;
    void updateHeart(int deltaMs);
    void spawnPatternBullet();
    void spawnSpreadPattern();
    void spawnCornerPattern();
    void spawnSpiralPattern();
    void spawnExtraPattern();
    void spawnFallingRockPattern();
    void spawnTargetedBurstPattern();
    void spawnWallPattern();
    void spawnCrossfirePattern();
    void spawnPulseRingPattern();
    void spawnFeatherSweepPattern();
    void spawnStillnessPattern();
    void spawnTrailTracePattern();
    void updateBullets(int deltaMs);
    void checkBulletHits();
    bool tryUsePathAbility(int key);
    int requiredUtilityKey() const;
    QString requiredUtilityName() const;
    void markVowUtilityUsed(int key);
    void updateParticles(int deltaMs);
    void finishKilled();
    void finishSpared();
    void finishFled();
    void finishDefeated();
    void createParticles(const QColor &color);
    QStringList itemOptions() const;
    QStringList mercyOptions() const;
};

#endif // BATTLESYSTEM_H
