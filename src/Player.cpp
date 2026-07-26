/*
    Player.cpp
    Fixes:
      - Explicit spriteRowForDirection() so row↔direction mapping is obvious and easy to tune.
      - Animation frame resets to 0 when the player changes direction (no mid-stride glitch).
      - Up/Down rows were previously relying on enum cast, which silently broke on sheets that
        don't use Down=0,Left=1,Right=2,Up=3 order. Now fully explicit.
      - Diagonal movement no longer picks the wrong dominant axis due to floating-point equality.
*/

#include "Player.h"
#include "CharacterAppearance.h"
#include "TileMap.h"

#include <QColor>
#include <QDebug>
#include <QDir>
#include <QImage>
#include <QKeyEvent>
#include <QPainter>
#include <QPen>
#include <QPolygon>
#include <QSize>
#include <QVector>
#include <QtGlobal>
#include <cmath>

namespace
{
QColor playerSkinColor(int index)
{
    static const QVector<QColor> colors{
        QColor(198, 139, 86), QColor(154, 95, 55), QColor(111, 68, 43), QColor(226, 177, 128)
    };
    return colors.at(qBound(0, index, colors.size() - 1));
}

QColor playerOutfitColor(int index)
{
    static const QVector<QColor> colors{
        QColor(235, 176, 54), QColor(42, 130, 79), QColor(54, 118, 190), QColor(185, 55, 62)
    };
    return colors.at(qBound(0, index, colors.size() - 1));
}

QColor playerHairColor(int index)
{
    static const QVector<QColor> colors{
        QColor(45, 29, 22), QColor(32, 28, 25), QColor(34, 22, 16), QColor(58, 38, 23)
    };
    return colors.at(qBound(0, index, colors.size() - 1));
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
} // namespace

// ---------------------------------------------------------------------------
// spriteRowForDirection
// ---------------------------------------------------------------------------
// Edit the return values here if your sprite sheet has a different row order.
// Common layouts:
//   LPC / RPG Maker:  Down=0, Left=1, Right=2, Up=3   ← default below
//   Some sheets:      Down=0, Up=1, Left=2, Right=3
//   Some sheets:      Up=0, Down=1, Left=2, Right=3
//
// To figure out your sheet: open it in an image viewer, count from the top (row 0).
// Walk your character down — whichever row animates correctly is row 0.
int Player::spriteRowForDirection(Direction dir) const
{
    switch (dir) {
    case Direction::Down:  return 0;  // row 0 = walking toward camera
    case Direction::Left:  return 1;  // row 1 = walking left
    case Direction::Right: return 2;  // row 2 = walking right
    case Direction::Up:    return 3;  // row 3 = walking away from camera
    }
    return 0;
}

// ---------------------------------------------------------------------------
// Constructor
// ---------------------------------------------------------------------------
Player::Player()
    : m_hasSpriteSheet(false),
      m_hasSingleSprite(false),
      m_position(12 * 32, 14 * 32),
      m_cameraOffset(0, 0),
      m_direction(Direction::Down),
      m_lastDirection(Direction::Down),
      m_lastPressedDirection(Direction::Down),
      m_frame(0),
      m_animationTimerMs(0),
      m_stepFrameCounter(0),
      m_stepSoundRequested(false),
      m_avatarIndex(0),
      m_skinToneIndex(0),
      m_outfitColorIndex(0),
      m_hairStyleIndex(0)
{
}

void Player::load(const QString &assetsRootPath)
{
    m_assetsRootPath = assetsRootPath;
    m_loadedAppearanceKey.clear();
    const QString playerPath = QDir(assetsRootPath).filePath(characterSpriteFile(0));
    const QPixmap loaded = loadCharacterAppearance(assetsRootPath, 0, 0, 0, 0);

    m_spriteSheet = QPixmap();
    m_singleSprite = QPixmap();
    m_hasSpriteSheet = false;
    m_hasSingleSprite = false;

    if (!loaded.isNull() && loaded.width() >= 16 && loaded.height() >= 16) {
        m_spriteSheet = loaded;
        m_hasSpriteSheet = true;
        m_loadedAppearanceKey = QStringLiteral("%1|0|0|0|0").arg(m_assetsRootPath);
        qDebug() << "Player 4x4 sprite sheet loaded:" << playerPath;
    } else if (!loaded.isNull()) {
        m_singleSprite = trimTransparentBorder(loaded);
        m_hasSingleSprite = !m_singleSprite.isNull();
        if (m_hasSingleSprite) {
            m_loadedAppearanceKey = QStringLiteral("%1|0|0|0|0").arg(m_assetsRootPath);
        }
        qDebug() << "Player single sprite loaded as full-body fallback:" << playerPath;
    } else {
        qWarning() << "Missing assets/characters/player.png. Using generated Nepali character fallback:" << playerPath;
    }
}

void Player::resetToSpawn(const TileMap &tileMap)
{
    setPositionFromTile(tileMap.spawnTile().x(), tileMap.spawnTile().y());
    m_cameraOffset = QPointF(0, 0);
    m_direction = Direction::Down;
    m_lastDirection = Direction::Down;
    m_lastPressedDirection = Direction::Down;
    m_frame = 0;
    m_animationTimerMs = 0;
    clearInput();
}

// ---------------------------------------------------------------------------
// update
// ---------------------------------------------------------------------------
void Player::update(int deltaMs, const TileMap &tileMap, const QSize &viewportSize, double speedMultiplier,
                    const QVector<QRectF> &dynamicBlockers)
{
    QPointF dir(0.0, 0.0);
    if (m_pressedKeys.contains(Qt::Key_Left)  || m_pressedKeys.contains(Qt::Key_A)) dir.rx() -= 1.0;
    if (m_pressedKeys.contains(Qt::Key_Right) || m_pressedKeys.contains(Qt::Key_D)) dir.rx() += 1.0;
    if (m_pressedKeys.contains(Qt::Key_Up)    || m_pressedKeys.contains(Qt::Key_W)) dir.ry() -= 1.0;
    if (m_pressedKeys.contains(Qt::Key_Down)  || m_pressedKeys.contains(Qt::Key_S)) dir.ry() += 1.0;

    const bool moving = !qFuzzyIsNull(dir.x()) || !qFuzzyIsNull(dir.y());

    if (moving) {
        // --- Determine facing direction ---
        // When two keyboard axes overlap, face the most recently pressed one.
        // This keeps a new Down press on the down row instead of briefly
        // continuing a left/right animation.
        const double absX = std::abs(dir.x());
        const double absY = std::abs(dir.y());

        Direction newDirection;
        if (absX > 0.0 && absY > 0.0) {
            newDirection = m_lastPressedDirection;
        } else if (absX >= absY) {
            newDirection = (dir.x() < 0.0) ? Direction::Left : Direction::Right;
        } else {
            // Vertical dominant
            newDirection = (dir.y() < 0.0) ? Direction::Up : Direction::Down;
        }

        // Reset animation frame when the player turns so we never start
        // mid-stride in the new direction.
        if (newDirection != m_lastDirection) {
            m_frame = 0;
            m_animationTimerMs = 0;
        }
        m_direction = newDirection;
        m_lastDirection = newDirection;

        // --- Normalize and move ---
        const double length = std::sqrt(dir.x() * dir.x() + dir.y() * dir.y());
        if (length > 0.0) {
            dir.rx() /= length;
            dir.ry() /= length;
        }

        double pixels = SpeedPixelsPerFrame * (static_cast<double>(deltaMs) / 16.0) * qMax(0.0, speedMultiplier);
        if (m_pressedKeys.contains(Qt::Key_Shift)) {
            pixels *= 0.55;
        }
        attemptMove(dir * pixels, tileMap, dynamicBlockers);

        // --- Advance animation ---
        m_animationTimerMs += deltaMs;
        while (m_animationTimerMs >= AnimationStepMs) {
            m_animationTimerMs -= AnimationStepMs;
            m_frame = (m_frame + 1) % 4;
            ++m_stepFrameCounter;
            if (m_stepFrameCounter % 5 == 0) {
                m_stepSoundRequested = true;
            }
        }
    } else {
        // Standing still: show idle pose (frame 0) and reset everything.
        m_frame = 0;
        m_animationTimerMs = 0;
        m_stepFrameCounter = 0;
    }

    updateCamera(tileMap, viewportSize);
}

// ---------------------------------------------------------------------------
// draw
// ---------------------------------------------------------------------------
void Player::draw(QPainter &painter, const QPointF &cameraOffset, const QSize &viewportSize) const
{
    Q_UNUSED(viewportSize);

    const int cameraX = static_cast<int>(qRound(cameraOffset.x()));
    const int cameraY = static_cast<int>(qRound(cameraOffset.y()));
    const int targetX = static_cast<int>(qRound(m_position.x())) - cameraX + FrameSize / 2 - VisualWidth / 2;
    const int targetY = static_cast<int>(qRound(m_position.y())) - cameraY + FrameSize - VisualHeight;
    const QRect target(targetX, targetY, VisualWidth, VisualHeight);

    painter.save();
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);

    if (m_hasSpriteSheet) {
        // Use integer division so frame boundaries are pixel-perfect.
        const int sheetW = m_spriteSheet.width();
        const int sheetH = m_spriteSheet.height();
        const int frameW = sheetW / 4;   // 4 animation columns
        const int frameH = sheetH / 4;   // 4 direction rows

        const int col = m_frame % 4;                          // 0..3 animation frame
        const int row = spriteRowForDirection(m_direction);    // 0..3 sprite sheet row

        const QRect source(col * frameW, row * frameH, frameW, frameH);
        painter.drawPixmap(target, m_spriteSheet, source);
        painter.restore();
        return;
    }

    if (m_hasSingleSprite) {
        QSize drawSize = m_singleSprite.size();
        drawSize.scale(target.size(), Qt::KeepAspectRatio);
        QRect fitted(target.left() + (target.width() - drawSize.width()) / 2,
                     target.bottom() - drawSize.height() + 1,
                     drawSize.width(), drawSize.height());
        painter.drawPixmap(fitted, m_singleSprite);
        painter.restore();
        return;
    }

    // --- Generated Nepali character fallback ---
    const QColor skin   = playerSkinColor(m_skinToneIndex);
    const QColor outfit = playerOutfitColor(m_outfitColorIndex);
    const QColor hair   = playerHairColor(m_hairStyleIndex);

    painter.setPen(QPen(QColor(25, 20, 15), 2));
    painter.setBrush(outfit);
    painter.drawRoundedRect(QRect(target.left() + 9, target.top() + 26, 24, 22), 6, 6);

    painter.setBrush(skin);
    painter.drawEllipse(QRect(target.left() + 11, target.top() + 11, 20, 20));

    painter.setBrush(hair);
    if (m_hairStyleIndex == 1) {
        QPolygon topi;
        topi << QPoint(target.left() + 8,  target.top() + 15)
             << QPoint(target.center().x(), target.top() + 5)
             << QPoint(target.left() + 34,  target.top() + 15)
             << QPoint(target.left() + 30,  target.top() + 22)
             << QPoint(target.left() + 12,  target.top() + 22);
        painter.drawPolygon(topi);
    } else {
        painter.drawPie(QRect(target.left() + 9, target.top() + 8, 24, 16), 0, 180 * 16);
    }

    painter.setPen(QPen(QColor(35, 25, 18), 2));
    painter.drawLine(target.left() + 14, target.bottom() - 1, target.left() + 14, target.bottom() - 8);
    painter.drawLine(target.right() - 14, target.bottom() - 1, target.right() - 14, target.bottom() - 8);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(190, 30, 42));
    painter.drawEllipse(QPoint(target.center().x(), target.top() + 22), 2, 2);
    painter.restore();
}

void Player::setCustomization(int avatarIndex, int skinToneIndex, int outfitColorIndex, int hairStyleIndex)
{
    const int boundedAvatar = qBound(0, avatarIndex, 1);
    const int boundedSkin = qBound(0, skinToneIndex, 3);
    const int boundedOutfit = qBound(0, outfitColorIndex, 3);
    const int boundedHair = qBound(0, hairStyleIndex, 3);
    const QString appearanceKey = QStringLiteral("%1|%2|%3|%4|%5")
                                      .arg(m_assetsRootPath)
                                      .arg(boundedAvatar)
                                      .arg(boundedSkin)
                                      .arg(boundedOutfit)
                                      .arg(boundedHair);

    m_avatarIndex = boundedAvatar;
    m_skinToneIndex = boundedSkin;
    m_outfitColorIndex = boundedOutfit;
    m_hairStyleIndex = boundedHair;

    if (appearanceKey == m_loadedAppearanceKey
        && (m_hasSpriteSheet || m_hasSingleSprite)) {
        return;
    }

    if (!m_assetsRootPath.isEmpty()) {
        const QPixmap loaded = loadCharacterAppearance(m_assetsRootPath,
                                                       m_avatarIndex,
                                                       m_skinToneIndex,
                                                       m_outfitColorIndex,
                                                       m_hairStyleIndex);

        if (!loaded.isNull()) {
            if (loaded.width() >= 16 && loaded.height() >= 16) {
                m_spriteSheet = loaded;
                m_hasSpriteSheet = true;
                m_hasSingleSprite = false;
                m_loadedAppearanceKey = appearanceKey;
            } else {
                m_singleSprite = trimTransparentBorder(loaded);
                m_hasSingleSprite = !m_singleSprite.isNull();
                m_hasSpriteSheet = false;
                m_loadedAppearanceKey = m_hasSingleSprite ? appearanceKey : QString();
            }
        }
    }
}

void Player::keyPress(int key)
{
    if (movementKey(key)) {
        if (!m_pressedKeys.contains(key)) {
            switch (key) {
            case Qt::Key_Left:
            case Qt::Key_A:    m_lastPressedDirection = Direction::Left; break;
            case Qt::Key_Right:
            case Qt::Key_D:    m_lastPressedDirection = Direction::Right; break;
            case Qt::Key_Up:
            case Qt::Key_W:    m_lastPressedDirection = Direction::Up; break;
            case Qt::Key_Down:
            case Qt::Key_S:    m_lastPressedDirection = Direction::Down; break;
            default: break;
            }
        }
        m_pressedKeys.insert(key);
    }
}

void Player::keyRelease(int key)
{
    m_pressedKeys.remove(key);
}

void Player::clearInput()
{
    m_pressedKeys.clear();
}

QPointF Player::position() const { return m_position; }
QPointF Player::center() const { return QPointF(m_position.x() + FrameSize / 2.0, m_position.y() + FrameSize / 2.0); }
QPointF Player::cameraOffset() const { return m_cameraOffset; }

QRectF Player::collisionRectAt(const QPointF &position) const
{
    return QRectF(position.x() + 7.0, position.y() + 23.0, 18.0, 8.0);
}

QRectF Player::collisionRect() const { return collisionRectAt(m_position); }

bool Player::consumeStepSoundRequest()
{
    const bool requested = m_stepSoundRequested;
    m_stepSoundRequested = false;
    return requested;
}

void Player::setPositionFromTile(int tileX, int tileY)
{
    m_position = QPointF(tileX * TileMap::TileSize, tileY * TileMap::TileSize);
}

QPointF Player::clampedToMap(const QPointF &position, const TileMap &tileMap) const
{
    const QSize world = tileMap.worldPixelSize();
    return QPointF(qBound(0.0, position.x(), qMax(0.0, static_cast<double>(world.width() - FrameSize))),
                   qBound(0.0, position.y(), qMax(0.0, static_cast<double>(world.height() - FrameSize))));
}

void Player::attemptMove(const QPointF &delta, const TileMap &tileMap, const QVector<QRectF> &dynamicBlockers)
{
    const auto isBlocked = [&](const QRectF &rect) {
        if (tileMap.collidesWithBlockedTile(rect)) return true;
        const QRectF currentRect = collisionRect();
        for (const QRectF &blocker : dynamicBlockers) {
            const QRectF nextOverlap = rect.intersected(blocker);
            if (nextOverlap.isEmpty()) continue;
            const QRectF currentOverlap = currentRect.intersected(blocker);
            const qreal nextArea = nextOverlap.width() * nextOverlap.height();
            const qreal currentArea = currentOverlap.width() * currentOverlap.height();
            // If a moving actor happens to touch the player, allow movement
            // that reduces the overlap; only movement deeper into it blocks.
            if (currentOverlap.isEmpty() || nextArea > currentArea + 0.01) return true;
        }
        return false;
    };
    QPointF next = m_position;
    next.rx() += delta.x();
    next = clampedToMap(next, tileMap);
    if (!isBlocked(collisionRectAt(next))) {
        m_position.setX(next.x());
    }

    next = m_position;
    next.ry() += delta.y();
    next = clampedToMap(next, tileMap);
    if (!isBlocked(collisionRectAt(next))) {
        m_position.setY(next.y());
    }
    m_position = clampedToMap(m_position, tileMap);
}

void Player::updateCamera(const TileMap &tileMap, const QSize &viewportSize)
{
    const QSize world = tileMap.worldPixelSize();
    const double maxX = qMax(0.0, static_cast<double>(world.width() - viewportSize.width()));
    const double maxY = qMax(0.0, static_cast<double>(world.height() - viewportSize.height()));

    QPointF target(center().x() - viewportSize.width() / 2.0,
                   center().y() - viewportSize.height() / 2.0);
    target.setX(qBound(0.0, target.x(), maxX));
    target.setY(qBound(0.0, target.y(), maxY));

    const double smooth = 0.28;
    m_cameraOffset.rx() += (target.x() - m_cameraOffset.x()) * smooth;
    m_cameraOffset.ry() += (target.y() - m_cameraOffset.y()) * smooth;

    if (std::abs(target.x() - m_cameraOffset.x()) < 0.05) m_cameraOffset.setX(target.x());
    if (std::abs(target.y() - m_cameraOffset.y()) < 0.05) m_cameraOffset.setY(target.y());

    m_cameraOffset.setX(qBound(0.0, m_cameraOffset.x(), maxX));
    m_cameraOffset.setY(qBound(0.0, m_cameraOffset.y(), maxY));
}

bool Player::movementKey(int key) const
{
    return key == Qt::Key_Left || key == Qt::Key_Right || key == Qt::Key_Up || key == Qt::Key_Down ||
           key == Qt::Key_A    || key == Qt::Key_D     || key == Qt::Key_W  || key == Qt::Key_S   ||
           key == Qt::Key_Shift;
}
