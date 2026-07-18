/*
    DisasterSystem.cpp
    Implements timed disasters, objectives, penalties, rewards, and overlays.
*/

#include "DisasterSystem.h"
#include "GameState.h"
#include "TileMap.h"

#include <QFont>
#include <QPainter>
#include <QPen>
#include <QQueue>
#include <QSet>
#include <QtGlobal>
#include <QRandomGenerator>

namespace
{
QPoint reachableTileNear(const TileMap &tileMap, const QPoint &preferred)
{
    QQueue<QPoint> open;
    QSet<QPoint> visited;
    const QPoint start = tileMap.spawnTile();
    open.enqueue(start);
    visited.insert(start);
    QPoint best = start;
    int bestDistance = qAbs(start.x() - preferred.x()) + qAbs(start.y() - preferred.y());
    const QPoint directions[]{QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1)};
    while (!open.isEmpty()) {
        const QPoint current = open.dequeue();
        const int distance = qAbs(current.x() - preferred.x()) + qAbs(current.y() - preferred.y());
        if (distance < bestDistance) {
            best = current;
            bestDistance = distance;
        }
        for (const QPoint &direction : directions) {
            const QPoint next = current + direction;
            if (visited.contains(next) || tileMap.isBlockedAtTile(next)) continue;
            visited.insert(next);
            open.enqueue(next);
        }
    }
    return best;
}
}

DisasterSystem::DisasterSystem()
    : m_activeType(DisasterType::None),
      m_remainingMs(0),
      m_elapsedMs(0),
      m_waterTimerMs(0),
      m_boulderTimerMs(0),
      m_landslideHits(0),
      m_blizzardDamageStep(0),
      m_triggerBoss(0),
      m_damageSoundRequested(false),
      m_rewardSoundRequested(false)
{
}

void DisasterSystem::maybeStartForBoss(GameState &state, TileMap &tileMap)
{
    const int currentBoss = state.bossNumber();
    int completedMilestone = 0;
    // Handcrafted chapters jump 1 -> 4 -> 7 -> 10 -> 13, so checking only
    // bossNumber - 1 silently skipped the boss-10 milestone. Endless routes
    // still use the previous-number form after advancing through an exit.
    if (currentBoss % 5 == 0 && state.currentScriptedBossDefeated()) {
        completedMilestone = currentBoss;
    } else if (currentBoss > 1 && (currentBoss - 1) % 5 == 0) {
        completedMilestone = currentBoss - 1;
    }
    if (m_activeType == DisasterType::None && completedMilestone > 0
        && state.lastDisasterBoss() != completedMilestone) {
        forceStart(typeForBoss(completedMilestone), state, tileMap);
        m_triggerBoss = completedMilestone;
    }
}

void DisasterSystem::reset(GameState &state, TileMap &tileMap)
{
    m_activeType = DisasterType::None;
    m_remainingMs = 0;
    m_elapsedMs = 0;
    m_waterTimerMs = 0;
    m_boulderTimerMs = 0;
    m_landslideHits = 0;
    m_blizzardDamageStep = 0;
    m_triggerBoss = 0;
    m_boulders.clear();
    m_damageSoundRequested = false;
    m_rewardSoundRequested = false;
    tileMap.clearTemporaryDisasterTiles();
    state.setActiveDisasterName(QStringLiteral("None"));
}

void DisasterSystem::forceStart(DisasterType type, GameState &state, TileMap &tileMap)
{
    tileMap.clearTemporaryDisasterTiles();
    m_triggerBoss = 0;
    m_activeType = type;
    m_elapsedMs = 0;
    m_waterTimerMs = 0;
    m_boulderTimerMs = 0;
    m_landslideHits = 0;
    m_blizzardDamageStep = 0;
    m_boulders.clear();
    if (type == DisasterType::Earthquake) m_remainingMs = 10000;
    else if (type == DisasterType::Flood) m_remainingMs = 14000;
    else if (type == DisasterType::Blizzard) m_remainingMs = 20000;
    else if (type == DisasterType::Landslide) m_remainingMs = 15000;
    else m_remainingMs = 0;
    prepareChallenge(tileMap);
    state.setActiveDisasterName(activeName());
}

void DisasterSystem::update(int deltaMs, GameState &state, TileMap &tileMap, const QPointF &playerCenter, const QRectF &playerRect)
{
    if (m_activeType == DisasterType::None) {
        state.setActiveDisasterName(QStringLiteral("None"));
        return;
    }

    m_elapsedMs += deltaMs;
    m_remainingMs -= deltaMs;
    if (m_activeType == DisasterType::Earthquake) updateEarthquake(state, tileMap, playerCenter);
    else if (m_activeType == DisasterType::Flood) updateFlood(deltaMs, state, tileMap, playerCenter, playerRect);
    else if (m_activeType == DisasterType::Blizzard) updateBlizzard(state, tileMap, playerCenter);
    else if (m_activeType == DisasterType::Landslide) updateLandslide(deltaMs, state, tileMap, playerRect);

    if (m_remainingMs <= 0) {
        if (m_activeType == DisasterType::Landslide) stop(state, tileMap, m_landslideHits < 3);
        else stop(state, tileMap, false);
    }
}

void DisasterSystem::stop(GameState &state, TileMap &tileMap, bool success)
{
    const DisasterType ended = m_activeType;
    if (ended == DisasterType::None) return;

    if (success) {
        const QString item = rewardItem();
        state.addItem(item);
        state.recordDisasterSurvived(activeName());
        state.setLastLoreMessage(loreFor(ended));
        m_rewardSoundRequested = true;
    } else {
        if (ended == DisasterType::Earthquake) {
            state.damagePlayer(15);
            state.removeRandomItem();
        } else if (ended == DisasterType::Flood) {
            state.damagePlayer(20);
        } else if (ended == DisasterType::Blizzard) {
            state.damagePlayer(10);
        }
        m_damageSoundRequested = true;
    }

    // Mark the milestone only after the challenge actually resolves. If the
    // player quits or changes maps halfway through, reset() leaves it pending
    // so Continue cannot be used to erase the disaster permanently.
    if (m_triggerBoss > 0) state.setLastDisasterBoss(m_triggerBoss);

    m_activeType = DisasterType::None;
    m_remainingMs = 0;
    m_elapsedMs = 0;
    m_boulders.clear();
    m_triggerBoss = 0;
    tileMap.clearTemporaryDisasterTiles();
    state.setActiveDisasterName(QStringLiteral("None"));
}

DisasterSystem::DisasterType DisasterSystem::activeType() const { return m_activeType; }

QString DisasterSystem::activeName() const
{
    switch (m_activeType) {
    case DisasterType::Earthquake: return QStringLiteral("Bhukampa");
    case DisasterType::Flood: return QStringLiteral("Baadhpani");
    case DisasterType::Blizzard: return QStringLiteral("Hiu Toofan");
    case DisasterType::Landslide: return QStringLiteral("Pahiro");
    case DisasterType::None: default: return QStringLiteral("None");
    }
}

bool DisasterSystem::isActive() const { return m_activeType != DisasterType::None; }

double DisasterSystem::movementMultiplier() const
{
    if (m_activeType == DisasterType::Flood) return 0.68;
    if (m_activeType == DisasterType::Blizzard) return 0.78;
    return 1.0;
}

int DisasterSystem::screenShakeOffset() const
{
    if (m_activeType != DisasterType::Earthquake) return 0;
    return QRandomGenerator::global()->bounded(11) - 5;
}

bool DisasterSystem::consumeDamageSoundRequest()
{
    const bool v = m_damageSoundRequested;
    m_damageSoundRequested = false;
    return v;
}

bool DisasterSystem::consumeRewardSoundRequest()
{
    const bool v = m_rewardSoundRequested;
    m_rewardSoundRequested = false;
    return v;
}

void DisasterSystem::drawWorldEffects(QPainter &painter, const QPointF &cameraOffset, const QSize &viewportSize) const
{
    Q_UNUSED(viewportSize);
    if (m_activeType == DisasterType::Earthquake) {
        painter.setPen(QPen(QColor(25, 20, 20, 180), 3));
        for (int i = 0; i < 8; ++i) {
            const int y = 80 + i * 62;
            painter.drawLine(40 - static_cast<int>(cameraOffset.x()) % 70, y,
                             220 - static_cast<int>(cameraOffset.x()) % 70, y + 35);
            painter.drawLine(420 - static_cast<int>(cameraOffset.x()) % 90, y + 20,
                             690 - static_cast<int>(cameraOffset.x()) % 90, y - 15);
        }
    }

    if (m_activeType == DisasterType::Landslide) {
        painter.setPen(QPen(Qt::black, 2));
        painter.setBrush(QColor(95, 75, 55));
        for (const Boulder &boulder : m_boulders) {
            painter.drawEllipse(QPointF(boulder.position.x() - cameraOffset.x(), boulder.position.y() - cameraOffset.y()), 14, 14);
        }
    }
}

void DisasterSystem::drawOverlay(QPainter &painter, const QSize &viewportSize) const
{
    if (m_activeType == DisasterType::None) return;
    painter.save();
    if (m_activeType == DisasterType::Flood) {
        painter.fillRect(QRect(QPoint(0, 0), viewportSize), QColor(30, 80, 180, 65));
    } else if (m_activeType == DisasterType::Blizzard) {
        painter.fillRect(QRect(QPoint(0, 0), viewportSize), QColor(235, 245, 255, 205));
        painter.setPen(QPen(QColor(255, 255, 255), 2));
        for (int y = -20; y < viewportSize.height(); y += 28) {
            const int x = (m_elapsedMs / 10 + y * 3) % (viewportSize.width() + 90) - 70;
            painter.drawLine(x, y, x + 45, y + 16);
            painter.drawLine(x + 190, y + 8, x + 235, y + 24);
        }
    } else if (m_activeType == DisasterType::Earthquake) {
        painter.fillRect(QRect(QPoint(0, 0), viewportSize), QColor(120, 80, 40, 42));
    } else if (m_activeType == DisasterType::Landslide) {
        painter.fillRect(QRect(QPoint(0, 0), viewportSize), QColor(105, 80, 55, 36));
    }

    painter.setPen(Qt::white);
    painter.setFont(QFont(QStringLiteral("Arial"), 13, QFont::Bold));
    const int seconds = qMax(0, (m_remainingMs + 999) / 1000);
    QString objective;
    if (m_activeType == DisasterType::Earthquake) objective = QStringLiteral("Reach the green SAFE ZONE!");
    if (m_activeType == DisasterType::Flood) objective = QStringLiteral("Climb to yellow HIGH GROUND!");
    if (m_activeType == DisasterType::Blizzard) objective = QStringLiteral("Find the white SHELTER tile! Listen for the bell.");
    if (m_activeType == DisasterType::Landslide) objective = QStringLiteral("Dodge falling boulders! Hits: %1/3").arg(m_landslideHits);
    painter.fillRect(QRect(110, 18, viewportSize.width() - 220, 58), QColor(0, 0, 0, 145));
    painter.drawText(QRect(120, 24, viewportSize.width() - 240, 24), Qt::AlignCenter, QStringLiteral("Disaster: %1   %2s").arg(activeName()).arg(seconds));
    painter.setFont(QFont(QStringLiteral("Arial"), 11));
    painter.drawText(QRect(120, 48, viewportSize.width() - 240, 24), Qt::AlignCenter, objective);
    painter.restore();
}

DisasterSystem::DisasterType DisasterSystem::typeForBoss(int bossNumber) const
{
    const int index = ((bossNumber / 5) - 1) % 4;
    if (index == 0) return DisasterType::Earthquake;
    if (index == 1) return DisasterType::Flood;
    if (index == 2) return DisasterType::Blizzard;
    return DisasterType::Landslide;
}

void DisasterSystem::prepareChallenge(TileMap &tileMap)
{
    if (m_activeType == DisasterType::Earthquake) {
        const QPoint preferred(qMax(2, tileMap.mapWidth() - 4), qMax(2, tileMap.mapHeight() - 4));
        tileMap.markSafeZone(reachableTileNear(tileMap, preferred));
    } else if (m_activeType == DisasterType::Flood) {
        const QVector<QPoint> preferred{QPoint(3, 3), QPoint(tileMap.mapWidth() - 4, 3),
                                        QPoint(tileMap.mapWidth() / 2, tileMap.mapHeight() - 4)};
        QVector<QPoint> reachable;
        for (const QPoint &tile : preferred) {
            const QPoint candidate = reachableTileNear(tileMap, tile);
            if (!reachable.contains(candidate)) reachable << candidate;
        }
        tileMap.markHighGrounds(reachable);
    } else if (m_activeType == DisasterType::Blizzard) {
        const QPoint preferred(tileMap.mapWidth() - 4, tileMap.mapHeight() / 2);
        tileMap.markShelter(reachableTileNear(tileMap, preferred));
    }
}

void DisasterSystem::updateEarthquake(GameState &state, TileMap &tileMap, const QPointF &playerCenter)
{
    Q_UNUSED(state);
    const QPoint tile = tileMap.tileFromWorldPoint(playerCenter);
    if (tileMap.tileAt(tile.x(), tile.y()) == TileMap::SafeZoneTile) {
        stop(state, tileMap, true);
    }
}

void DisasterSystem::updateFlood(int deltaMs, GameState &state, TileMap &tileMap,
                                 const QPointF &playerCenter, const QRectF &playerRect)
{
    m_waterTimerMs += deltaMs;
    if (m_waterTimerMs >= 2000) {
        m_waterTimerMs = 0;
        tileMap.expandWaterOnce(playerRect.adjusted(-1.0, -1.0, 1.0, 1.0));
    }
    const QPoint tile = tileMap.tileFromWorldPoint(playerCenter);
    if (tileMap.tileAt(tile.x(), tile.y()) == TileMap::HighGroundTile) {
        stop(state, tileMap, true);
    }
}

void DisasterSystem::updateBlizzard(GameState &state, TileMap &tileMap, const QPointF &playerCenter)
{
    const QPoint tile = tileMap.tileFromWorldPoint(playerCenter);
    if (tileMap.tileAt(tile.x(), tile.y()) == TileMap::ShelterTile) {
        stop(state, tileMap, true);
        return;
    }
    const int damageStep = m_elapsedMs / 5000;
    if (damageStep > m_blizzardDamageStep) {
        m_blizzardDamageStep = damageStep;
        state.damagePlayer(10);
        m_damageSoundRequested = true;
    }
}

void DisasterSystem::updateLandslide(int deltaMs, GameState &state, const TileMap &tileMap,
                                     const QRectF &playerRect)
{
    m_boulderTimerMs += deltaMs;
    while (m_boulderTimerMs >= 500) {
        m_boulderTimerMs -= 500;
        spawnBoulder(tileMap, playerRect);
    }
    for (Boulder &boulder : m_boulders) {
        boulder.position.ry() += boulder.speed * deltaMs / 1000.0;
        if (!boulder.hit && playerRect.adjusted(-8, -8, 8, 8).contains(boulder.position)) {
            boulder.hit = true;
            ++m_landslideHits;
            state.damagePlayer(10);
            m_damageSoundRequested = true;
            if (m_landslideHits >= 3) {
                m_remainingMs = qMin(m_remainingMs, 500);
            }
        }
    }
    for (qsizetype cursor = m_boulders.size(); cursor > 0; --cursor) {
        const qsizetype i = cursor - 1;
        if (m_boulders.at(i).position.y() > 900) m_boulders.removeAt(i);
    }
}

void DisasterSystem::spawnBoulder(const TileMap &tileMap, const QRectF &playerRect)
{
    Boulder b;
    const double worldWidth = qMax(40, tileMap.worldPixelSize().width());
    const double minX = qMax(20.0, playerRect.center().x() - 390.0);
    const double maxX = qMin(worldWidth - 20.0, playerRect.center().x() + 390.0);
    const double span = qMax(1.0, maxX - minX);
    const double x = minX + QRandomGenerator::global()->generateDouble() * span;
    // Spawn above the player's current world-space view rather than at y=-20
    // for every map. Otherwise anyone in the lower half of a region could
    // never be threatened by the landslide.
    const double y = qMax(-20.0, playerRect.top() - 440.0);
    b.position = QPointF(x, y);
    b.speed = 150.0 + (QRandomGenerator::global()->generateDouble() * 160.0);
    b.hit = false;
    m_boulders << b;
}

QString DisasterSystem::rewardItem() const
{
    const int roll = static_cast<int>(QRandomGenerator::global()->bounded(3));
    if (roll == 0) return QStringLiteral("Sel Roti");
    if (roll == 1) return QStringLiteral("Marigold Mala");
    return QStringLiteral("Khukuri");
}

QString DisasterSystem::loreFor(DisasterType type) const
{
    if (type == DisasterType::Earthquake) return QStringLiteral("Bhukampa reminds the village that even stone temples must bow to the earth.");
    if (type == DisasterType::Flood) return QStringLiteral("Baadhpani carries old river spirits; respect water, and it may spare you.");
    if (type == DisasterType::Blizzard) return QStringLiteral("Hiu Toofan is said to be the breath of spirits wandering above the snow line.");
    if (type == DisasterType::Landslide) return QStringLiteral("Pahiro follows careless feet on mountain paths; listen before the stones move.");
    return QString();
}
