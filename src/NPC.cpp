/*
    NPC.cpp
    Loads/cleans NPC sprites, draws full-body characters instead of tiny heads,
    and returns memory-aware dialog.
*/

#include "NPC.h"
#include "GameState.h"
#include "TileMap.h"

#include <QColor>
#include <QDebug>
#include <QDir>
#include <QFont>
#include <QImage>
#include <QPainter>
#include <QPen>
#include <QPolygon>
#include <QVector>
#include <QtGlobal>

namespace
{
bool isFlatWhiteBackgroundPixel(const QColor &c)
{
    if (c.alpha() == 0) return false;
    const int maxChannel = qMax(c.red(), qMax(c.green(), c.blue()));
    const int minChannel = qMin(c.red(), qMin(c.green(), c.blue()));
    return c.red() >= 225 && c.green() >= 225 && c.blue() >= 225 && (maxChannel - minChannel) <= 35;
}

bool imageLooksLikeWhiteBackground(const QImage &image)
{
    if (image.isNull()) return false;
    const QVector<QPoint> samples{
        QPoint(0, 0), QPoint(image.width() - 1, 0),
        QPoint(0, image.height() - 1), QPoint(image.width() - 1, image.height() - 1),
        QPoint(image.width() / 2, 0), QPoint(image.width() / 2, image.height() - 1)
    };

    int whiteSamples = 0;
    for (const QPoint &p : samples) {
        if (isFlatWhiteBackgroundPixel(QColor::fromRgba(image.pixel(p.x(), p.y())))) {
            ++whiteSamples;
        }
    }
    return whiteSamples >= 2;
}

QPixmap removeWhiteBackgroundIfNeeded(const QPixmap &pixmap)
{
    if (pixmap.isNull()) return pixmap;
    QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
    if (!imageLooksLikeWhiteBackground(image)) return pixmap;

    for (int y = 0; y < image.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        for (int x = 0; x < image.width(); ++x) {
            const QColor c = QColor::fromRgba(line[x]);
            if (isFlatWhiteBackgroundPixel(c)) {
                line[x] = qRgba(c.red(), c.green(), c.blue(), 0);
            }
        }
    }
    return QPixmap::fromImage(image);
}

QPixmap trimTransparentBorder(const QPixmap &pixmap)
{
    if (pixmap.isNull()) return pixmap;
    const QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
    int left = image.width();
    int right = -1;
    int top = image.height();
    int bottom = -1;

    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(image.pixel(x, y)) > 10) {
                left = qMin(left, x);
                right = qMax(right, x);
                top = qMin(top, y);
                bottom = qMax(bottom, y);
            }
        }
    }

    if (right < left || bottom < top) return pixmap;
    return QPixmap::fromImage(image.copy(QRect(QPoint(left, top), QPoint(right, bottom))));
}

QColor roleColor(NPC::Role role)
{
    QColor color(180, 120, 65);
    if (role == NPC::Role::Elder) color = QColor(150, 115, 170);
    if (role == NPC::Role::Monk) color = QColor(230, 150, 40);
    if (role == NPC::Role::Boss) color = QColor(100, 180, 220);
    if (role == NPC::Role::Shelter) color = QColor(220, 220, 245);
    if (role == NPC::Role::QuestGiver) color = QColor(235, 190, 80);
    if (role == NPC::Role::Shrine) color = QColor(120, 210, 230);
    return color;
}
}

NPC::NPC()
    : m_role(Role::Villager),
      m_startsBattle(false),
      m_visualVariant(0),
      m_routeIndex(0),
      m_waitTimerMs(0),
      m_activityPhaseMs(0),
      m_moveSpeed(22.0),
      m_activity(Activity::Idle),
      m_isMoving(false),
      m_isSpriteSheet(false),
      m_directionRow(0)
{
}

NPC::NPC(const QString &name,
         const QPoint &tilePosition,
         const QString &spriteFile,
         const QStringList &dialogLines,
         Role role,
         bool startsBattle,
         const QColor &auraColor,
         int visualVariant)
    : m_name(name),
      m_tilePosition(tilePosition),
      m_spriteFile(spriteFile),
      m_dialogLines(dialogLines),
      m_role(role),
      m_startsBattle(startsBattle),
      m_auraColor(auraColor),
      m_visualVariant(qMax(0, visualVariant)),
      m_worldPosition(tilePosition.x() * TileMap::TileSize, tilePosition.y() * TileMap::TileSize),
      m_routeIndex(0),
      m_waitTimerMs(700 + (tilePosition.x() * 97 + tilePosition.y() * 53) % 900),
      m_activityPhaseMs(0),
      m_moveSpeed(22.0),
      m_activity(Activity::Idle),
      m_isMoving(false),
      m_isSpriteSheet(false),
      m_directionRow(0)
{
}

void NPC::load(const QString &assetsRootPath)
{
    const QString path = QDir(assetsRootPath).filePath(QStringLiteral("characters/%1").arg(m_spriteFile));
    const QPixmap loaded(path);
    m_isSpriteSheet = (m_spriteFile == QStringLiteral("player_male.png")
                       || m_spriteFile == QStringLiteral("player_female.png"))
                      && !loaded.isNull() && loaded.width() % 4 == 0 && loaded.height() % 4 == 0;
    m_sprite = m_isSpriteSheet ? loaded : trimTransparentBorder(removeWhiteBackgroundIfNeeded(loaded));
    if (!m_sprite.isNull()) {
        qDebug() << "NPC sprite loaded and cleaned:" << m_name << path;
    } else {
        qWarning() << "NPC sprite missing, using full-body fallback:" << m_name << path;
    }
}

void NPC::setRoutine(const QVector<QPoint> &route, Activity activity, double speedPixelsPerSecond)
{
    m_route = route;
    if (m_route.isEmpty()) m_route << m_tilePosition;
    if (!m_route.contains(m_tilePosition)) m_route.prepend(m_tilePosition);
    m_routeIndex = qMax(0, m_route.indexOf(m_tilePosition));
    m_activity = activity;
    m_moveSpeed = qBound(10.0, speedPixelsPerSecond, 44.0);
    m_waitTimerMs = 800 + (m_tilePosition.x() * 97 + m_tilePosition.y() * 53) % 1200;
}

void NPC::update(int deltaMs, const TileMap &tileMap, const QPointF &playerCenter)
{
    m_activityPhaseMs = (m_activityPhaseMs + deltaMs) % 120000;
    m_isMoving = false;
    if (m_route.size() < 2 || m_role == Role::Boss || m_role == Role::Shrine) return;
    // Only genuine four-direction sheets patrol. Sliding a single portrait
    // across the ground looks worse than a named villager working in place.
    if (!m_isSpriteSheet) return;

    const QPointF playerDelta = center() - playerCenter;
    if (playerDelta.x() * playerDelta.x() + playerDelta.y() * playerDelta.y() < 58.0 * 58.0) {
        m_waitTimerMs = qMax(m_waitTimerMs, 450);
        return;
    }
    if (m_waitTimerMs > 0) {
        m_waitTimerMs = qMax(0, m_waitTimerMs - deltaMs);
        return;
    }

    const int targetIndex = (m_routeIndex + 1) % m_route.size();
    const QPoint targetTile = m_route.at(targetIndex);
    const QPointF target(targetTile.x() * TileMap::TileSize, targetTile.y() * TileMap::TileSize);
    const QPointF delta = target - m_worldPosition;
    const double distance = qSqrt(delta.x() * delta.x() + delta.y() * delta.y());
    if (distance < 1.0) {
        m_worldPosition = target;
        m_routeIndex = targetIndex;
        m_waitTimerMs = 1300 + (targetTile.x() * 83 + targetTile.y() * 61) % 1900;
        return;
    }

    // Walk one map axis at a time. Cardinal animation frames otherwise look
    // like sideways sliding on diagonal authored routes.
    QPointF axisDelta;
    double axisDistance = 0.0;
    if (qAbs(delta.x()) >= 1.0) {
        axisDelta = QPointF(delta.x(), 0.0);
        axisDistance = qAbs(delta.x());
        m_directionRow = delta.x() < 0.0 ? 1 : 2;
    } else {
        axisDelta = QPointF(0.0, delta.y());
        axisDistance = qAbs(delta.y());
        m_directionRow = delta.y() < 0.0 ? 3 : 0;
    }
    const double step = qMin(axisDistance, m_moveSpeed * deltaMs / 1000.0);
    const QPointF candidate = m_worldPosition + axisDelta / axisDistance * step;
    const QRectF feet(candidate.x() + 7.0, candidate.y() + 23.0, 18.0, 8.0);
    if (tileMap.collidesWithBlockedTile(feet)) {
        // Authored routines should be clear; if weather or a layout change blocks
        // one stop, wait and try the next stop instead of sliding through scenery.
        m_routeIndex = targetIndex;
        m_waitTimerMs = 1800;
        return;
    }
    m_worldPosition = candidate;
    m_isMoving = true;
}

void NPC::draw(QPainter &painter, const QPointF &cameraOffset) const
{
    const QPointF base = worldPosition() + QPointF(TileMap::TileSize / 2.0, TileMap::TileSize);
    const int width = (m_role == Role::Boss) ? 56 : ((m_role == Role::Shrine) ? 42 : 40);
    const int height = (m_role == Role::Boss) ? 58 : ((m_role == Role::Shrine) ? 46 : 48);
    // Walk sheets already contain their own weight shift. Extra bobbing made
    // generic villagers jitter while named single-image NPCs still benefit.
    const int stepBob = (m_isMoving && !m_isSpriteSheet)
                            ? static_cast<int>(qRound(qSin(m_activityPhaseMs / 85.0) * 1.5))
                            : 0;
    const QRect target(static_cast<int>(qRound(base.x() - cameraOffset.x())) - width / 2,
                       static_cast<int>(qRound(base.y() - cameraOffset.y())) - height - stepBob,
                       width,
                       height);

    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(20, 18, 14, 70));
    painter.drawEllipse(QRect(target.center().x() - 11, target.bottom() - 5 + stepBob, 22, 8));

    if (m_startsBattle && m_auraColor.isValid()) {
        QColor outer = m_auraColor;
        outer.setAlpha(32);
        painter.setPen(QPen(QColor(m_auraColor.red(), m_auraColor.green(), m_auraColor.blue(), 110), 2));
        painter.setBrush(outer);
        painter.drawEllipse(target.adjusted(-8, -7, 8, 5));
        for (int ring = 0; ring < qMin(3, m_visualVariant); ++ring) {
            painter.setBrush(Qt::NoBrush);
            painter.drawEllipse(target.adjusted(-12 - ring * 4, -11 - ring * 3,
                                                12 + ring * 4, 9 + ring * 3));
        }
    }

    if (m_isSpriteSheet && !m_sprite.isNull()) {
        const int frameWidth = m_sprite.width() / 4;
        const int frameHeight = m_sprite.height() / 4;
        const int frame = m_isMoving ? (m_activityPhaseMs / 170) % 4 : 0;
        painter.drawPixmap(target, m_sprite,
                           QRect(frame * frameWidth, m_directionRow * frameHeight, frameWidth, frameHeight));
    } else if (!m_sprite.isNull()) {
        QSize drawSize = m_sprite.size();
        drawSize.scale(target.size(), Qt::KeepAspectRatio);
        const QRect fitted(target.left() + (target.width() - drawSize.width()) / 2,
                           target.bottom() - drawSize.height() + 1,
                           drawSize.width(), drawSize.height());
        painter.drawPixmap(fitted, m_sprite);
    } else {
        const QColor color = roleColor(m_role);
        painter.setPen(QPen(Qt::black, 2));
        painter.setBrush(color);
        painter.drawRoundedRect(QRect(target.left() + 9, target.top() + 25, target.width() - 18, target.height() - 27), 6, 6);
        painter.setBrush(color.lighter(128));
        painter.drawEllipse(QRect(target.left() + 11, target.top() + 8, target.width() - 22, 20));
        painter.setPen(QColor(20, 20, 20));
        painter.setFont(QFont(QStringLiteral("Arial"), 9, QFont::Bold));
        painter.drawText(QRect(target.left(), target.top() + 14, target.width(), 18), Qt::AlignCenter, m_name.left(1));
        if (m_role == Role::Shrine) {
            painter.setBrush(QColor(235, 210, 135));
            QPolygon roof;
            roof << QPoint(target.center().x(), target.top() + 2)
                 << QPoint(target.right() - 7, target.top() + 20)
                 << QPoint(target.left() + 7, target.top() + 20);
            painter.drawPolygon(roof);
        }
    }

    const QRect markerRect(target.adjusted(-3, -3, 3, 3));
    if (m_role == Role::QuestGiver || m_role == Role::Shrine) {
        painter.setPen(QPen(QColor(255, 235, 120), 2));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(markerRect, 8, 8);
    }

    if (m_startsBattle) {
        painter.setPen(QPen(QColor(160, 235, 255), 2));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(markerRect);
    }

    if (!m_isMoving && m_activity == Activity::Sweep) {
        const int sway = static_cast<int>(qRound(qSin(m_activityPhaseMs / 230.0) * 5.0));
        painter.setPen(QPen(QColor(105, 70, 35), 3));
        painter.drawLine(target.center() + QPoint(8, 4), target.bottomRight() + QPoint(-2 + sway, 5));
        painter.setPen(QPen(QColor(194, 154, 80), 2));
        painter.drawLine(target.bottomRight() + QPoint(-9 + sway, 4), target.bottomRight() + QPoint(4 + sway, 4));
    } else if (!m_isMoving && m_activity == Activity::TendHerbs) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(74, 150, 66));
        painter.drawEllipse(target.bottomLeft() + QPoint(7, 0), 4, 2);
        painter.drawEllipse(target.bottomLeft() + QPoint(13, -2), 4, 2);
    } else if (!m_isMoving && m_activity == Activity::Hammer) {
        const int lift = (m_activityPhaseMs / 220) % 3 == 0 ? -8 : 0;
        painter.setPen(QPen(QColor(90, 65, 45), 3));
        painter.drawLine(target.center() + QPoint(7, 2), target.center() + QPoint(13, -5 + lift));
        painter.setPen(QPen(QColor(220, 205, 180), 4));
        painter.drawLine(target.center() + QPoint(9, -7 + lift), target.center() + QPoint(17, -3 + lift));
        if (lift == 0) {
            painter.setPen(QPen(QColor(255, 190, 70), 2));
            painter.drawPoint(target.bottomRight() + QPoint(-3, -8));
            painter.drawPoint(target.bottomRight() + QPoint(2, -12));
        }
    } else if (!m_isMoving && m_activity == Activity::Pray) {
        const int pulse = 3 + (m_activityPhaseMs / 260) % 3;
        painter.setPen(QPen(QColor(235, 190, 75, 180), 1));
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(target.topRight() + QPoint(-6, 12), pulse, pulse);
    } else if (m_activity == Activity::Carry && !m_isSpriteSheet) {
        // Generic walk sheets already include a shoulder bag. Only static
        // named sprites receive this small woven doko-style load.
        const int basketX = target.right() - 12;
        const int basketY = target.center().y() + 2;
        painter.setPen(QPen(QColor(92, 57, 29), 2));
        painter.drawLine(target.center() + QPoint(1, -8), QPoint(basketX + 2, basketY + 2));
        QPolygon basket;
        basket << QPoint(basketX - 4, basketY)
               << QPoint(basketX + 8, basketY)
               << QPoint(basketX + 5, basketY + 13)
               << QPoint(basketX - 1, basketY + 13);
        painter.setBrush(QColor(166, 112, 52));
        painter.drawPolygon(basket);
        painter.setPen(QPen(QColor(112, 72, 34), 1));
        painter.drawLine(basketX - 2, basketY + 4, basketX + 7, basketY + 4);
        painter.drawLine(basketX - 1, basketY + 8, basketX + 6, basketY + 8);
    }

    painter.restore();
}

bool NPC::isNear(const QPointF &playerCenter, double rangePixels) const
{
    const QPointF c = center();
    const double dx = c.x() - playerCenter.x();
    const double dy = c.y() - playerCenter.y();
    return dx * dx + dy * dy <= rangePixels * rangePixels;
}

QString NPC::name() const { return m_name; }
QString NPC::spriteFile() const { return m_spriteFile; }
QPoint NPC::tilePosition() const { return m_tilePosition; }
QPointF NPC::worldPosition() const { return m_worldPosition; }
QPointF NPC::center() const { return worldPosition() + QPointF(TileMap::TileSize / 2.0, TileMap::TileSize / 2.0); }
QRectF NPC::collisionRect() const { return QRectF(m_worldPosition.x() + 7.0, m_worldPosition.y() + 23.0, 18.0, 8.0); }
double NPC::feetY() const { return collisionRect().bottom(); }
NPC::Role NPC::role() const { return m_role; }
bool NPC::startsBattle() const { return m_startsBattle; }

QStringList NPC::dialogForState(const GameState &state) const
{
    QStringList lines;
    if (state.newGamePlusCycle() > 0) {
        lines << QStringLiteral("Hajur... I know that face. Strange, isn't it? The road feels new, but you have walked it before.");
    }
    if (state.totalBossKills() >= 3) {
        lines << QStringLiteral("Word travels fast in the hills. Three guardians did not return from meeting you. People are frightened, sathi.");
    } else if (state.totalBossSpares() >= 3) {
        lines << QStringLiteral("Namaste! You are the traveler who lets angry spirits go home, ho? Come, warm yourself.");
    }

    if (state.karma() < -30) {
        lines << QStringLiteral("यो के गर्नुभयो, हजुर? Even the sky has turned red, and nobody's children will play outside.");
    } else if (state.karma() > 30) {
        lines << QStringLiteral("तपाईंलाई धेरै धन्यवाद। Flowers are growing beside the road again; the whole village feels it.");
    }

    if (!state.lastLoreMessage().isEmpty() && m_role == Role::Elder) {
        lines << state.lastLoreMessage();
    }

    lines << m_dialogLines;
    return lines;
}
