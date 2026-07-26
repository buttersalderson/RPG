/*
    Player.h
    Animated top-down player with slower, grounded movement, real camera placement,
    crisp sprite rendering, optional single-image fallback, and collision.
*/
#ifndef PLAYER_H
#define PLAYER_H
#include <QPixmap>
#include <QPointF>
#include <QRectF>
#include <QSet>
#include <QString>
#include <QVector>
class QPainter;
class QSize;
class TileMap;
class Player
{
public:
    Player();
    void load(const QString &assetsRootPath);
    void resetToSpawn(const TileMap &tileMap);
    void update(int deltaMs, const TileMap &tileMap, const QSize &viewportSize, double speedMultiplier,
                const QVector<QRectF> &dynamicBlockers = QVector<QRectF>());
    void draw(QPainter &painter, const QPointF &cameraOffset, const QSize &viewportSize) const;
    void setCustomization(int avatarIndex, int skinToneIndex, int outfitColorIndex, int hairStyleIndex);
    void keyPress(int key);
    void keyRelease(int key);
    void clearInput();
    QPointF position() const;
    QPointF center() const;
    QPointF cameraOffset() const;
    QRectF collisionRectAt(const QPointF &position) const;
    QRectF collisionRect() const;
    bool consumeStepSoundRequest();
    void setPositionFromTile(int tileX, int tileY);
private:
    // Sprite sheet row order — edit these values to match YOUR sheet:
    //   Row 0 = Down (facing toward camera)
    //   Row 1 = Left
    //   Row 2 = Right
    //   Row 3 = Up   (facing away from camera)
    // If up/down or left/right look swapped, change the numbers in spriteRowForDirection().
    enum class Direction { Down = 0, Left = 1, Right = 2, Up = 3 };
    static constexpr int FrameSize = 32;
    static constexpr int VisualWidth = 42;
    static constexpr int VisualHeight = 52;
    static constexpr double SpeedPixelsPerFrame = 1.72;
    static constexpr int AnimationStepMs = 170;
    QPixmap m_spriteSheet;
    QPixmap m_singleSprite;
    bool m_hasSpriteSheet;
    bool m_hasSingleSprite;
    QString m_assetsRootPath;
    QString m_loadedAppearanceKey;
    QPointF m_position;
    QPointF m_cameraOffset;
    Direction m_direction;
    Direction m_lastDirection;   // used to reset frame when turning
    Direction m_lastPressedDirection; // resolves diagonal keyboard input without row flicker
    int m_frame;
    int m_animationTimerMs;
    int m_stepFrameCounter;
    bool m_stepSoundRequested;
    int m_avatarIndex;
    int m_skinToneIndex;
    int m_outfitColorIndex;
    int m_hairStyleIndex;
    QSet<int> m_pressedKeys;
    int spriteRowForDirection(Direction dir) const;
    QPointF clampedToMap(const QPointF &position, const TileMap &tileMap) const;
    void attemptMove(const QPointF &delta, const TileMap &tileMap, const QVector<QRectF> &dynamicBlockers);
    void updateCamera(const TileMap &tileMap, const QSize &viewportSize);
    bool movementKey(int key) const;
};
#endif // PLAYER_H
