/*
    DisasterSystem.h
    Implements Bhukampa, Baadhpani, Hiu Toofan, and Pahiro challenges.
*/

#ifndef DISASTERSYSTEM_H
#define DISASTERSYSTEM_H

#include <QPointF>
#include <QRectF>
#include <QString>
#include <QVector>

class GameState;
class QPainter;
class QSize;
class TileMap;

class DisasterSystem
{
public:
    enum class DisasterType
    {
        None,
        Earthquake,
        Flood,
        Blizzard,
        Landslide
    };

    DisasterSystem();

    void maybeStartForBoss(GameState &state, TileMap &tileMap);
    void forceStart(DisasterType type, GameState &state, TileMap &tileMap);
    void update(int deltaMs, GameState &state, TileMap &tileMap, const QPointF &playerCenter, const QRectF &playerRect);
    void stop(GameState &state, TileMap &tileMap, bool success);
    void reset(GameState &state, TileMap &tileMap);

    DisasterType activeType() const;
    QString activeName() const;
    bool isActive() const;
    double movementMultiplier() const;
    int screenShakeOffset() const;
    bool consumeDamageSoundRequest();
    bool consumeRewardSoundRequest();

    void drawWorldEffects(QPainter &painter, const QPointF &cameraOffset, const QSize &viewportSize) const;
    void drawOverlay(QPainter &painter, const QSize &viewportSize) const;

private:
    struct Boulder
    {
        QPointF position;
        double speed;
        bool hit;
    };

    DisasterType m_activeType;
    int m_remainingMs;
    int m_elapsedMs;
    int m_waterTimerMs;
    int m_boulderTimerMs;
    int m_landslideHits;
    int m_blizzardDamageStep;
    int m_triggerBoss;
    QVector<Boulder> m_boulders;
    bool m_damageSoundRequested;
    bool m_rewardSoundRequested;

    DisasterType typeForBoss(int bossNumber) const;
    void prepareChallenge(TileMap &tileMap);
    void updateEarthquake(GameState &state, TileMap &tileMap, const QPointF &playerCenter);
    void updateFlood(int deltaMs, GameState &state, TileMap &tileMap,
                     const QPointF &playerCenter, const QRectF &playerRect);
    void updateBlizzard(GameState &state, TileMap &tileMap, const QPointF &playerCenter);
    void updateLandslide(int deltaMs, GameState &state, const TileMap &tileMap,
                         const QRectF &playerRect);
    void spawnBoulder(const TileMap &tileMap, const QRectF &playerRect);
    QString rewardItem() const;
    QString loreFor(DisasterType type) const;
};

#endif // DISASTERSYSTEM_H
