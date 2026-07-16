#ifndef AMBIENTANIMAL_H
#define AMBIENTANIMAL_H

#include <QPoint>
#include <QPointF>
#include <QPixmap>
#include <QRectF>
#include <QString>
#include <QVector>

class QPainter;
class TileMap;

class AmbientAnimal
{
public:
    enum class Kind { Goat, Chicken, Dog, Yak, Bird, Horse, Cow };

    AmbientAnimal(Kind kind, const QPoint &homeTile, const QVector<QPoint> &route = {});

    void load(const QString &assetsRootPath);
    void update(int deltaMs, const TileMap &tileMap, const QPointF &playerCenter);
    void draw(QPainter &painter, const QPointF &cameraOffset) const;
    bool isNear(const QPointF &point, double rangePixels) const;

    QPointF center() const;
    QRectF collisionRect() const;
    double feetY() const;
    bool isGrounded() const;
    QString displayName() const;
    QString interactionLine() const;

private:
    Kind m_kind;
    QPointF m_position;
    QVector<QPoint> m_route;
    int m_routeIndex;
    int m_waitTimerMs;
    int m_phaseMs;
    bool m_moving;
    bool m_facingRight;
    int m_directionRow;
    QPixmap m_spriteSheet;

    double speedPixelsPerSecond() const;
};

#endif // AMBIENTANIMAL_H
