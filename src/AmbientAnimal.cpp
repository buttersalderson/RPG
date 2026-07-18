#include "AmbientAnimal.h"
#include "TileMap.h"

#include <QColor>
#include <QDir>
#include <QImage>
#include <QPainter>
#include <QPen>
#include <QPolygon>
#include <QtMath>
#include <QtGlobal>

AmbientAnimal::AmbientAnimal(Kind kind, const QPoint &homeTile, const QVector<QPoint> &route)
    : m_kind(kind),
      m_position(homeTile.x() * TileMap::TileSize, homeTile.y() * TileMap::TileSize),
      m_route(route),
      m_routeIndex(0),
      m_routeDirection(1),
      m_waitTimerMs(700 + (homeTile.x() * 71 + homeTile.y() * 43) % 1700),
      m_phaseMs(0),
      m_walkAnimationMs(0),
      m_moving(false),
      m_facingRight(true),
      m_directionRow(0)
{
    if (m_route.isEmpty()) m_route << homeTile;
    if (!m_route.contains(homeTile)) m_route.prepend(homeTile);

    // Turn diagonal authored routes into explicit cardinal legs.  This keeps
    // a vertical walk perfectly vertical and prevents a blocked animal from
    // appearing to slide sideways while using an up/down animation row.
    const QVector<QPoint> authoredRoute = m_route;
    m_route.clear();
    for (int index = 0; index < authoredRoute.size(); ++index) {
        const QPoint current = authoredRoute.at(index);
        const QPoint next = authoredRoute.at((index + 1) % authoredRoute.size());
        if (m_route.isEmpty() || m_route.last() != current) m_route << current;
        if (current.x() != next.x() && current.y() != next.y()) {
            const QPoint verticalCorner(current.x(), next.y());
            if (verticalCorner != current && verticalCorner != next) m_route << verticalCorner;
        }
    }
    m_routeIndex = qMax(0, static_cast<int>(m_route.indexOf(homeTile)));
}

void AmbientAnimal::load(const QString &assetsRootPath)
{
    QString fileName;
    switch (m_kind) {
    case Kind::Dog: fileName = QStringLiteral("dog_sheet.png"); break;
    case Kind::Horse: fileName = QStringLiteral("horse_sheet.png"); break;
    case Kind::Cow: fileName = QStringLiteral("cow_sheet.png"); break;
    case Kind::Chicken: fileName = QStringLiteral("chicken_sheet.png"); break;
    case Kind::Bird: fileName = QStringLiteral("bird_sheet.png"); break;
    case Kind::Goat: fileName = QStringLiteral("mountain_goat_sheet.png"); break;
    case Kind::Yak:
        return;
    }

    QPixmap sheet(QDir(assetsRootPath).filePath(QStringLiteral("animals/%1").arg(fileName)));
    if (!sheet.isNull() && sheet.width() % 4 == 0 && sheet.height() % 4 == 0) {
        m_spriteSheet = sheet;
        m_frameBounds.clear();
        const QImage image = sheet.toImage().convertToFormat(QImage::Format_ARGB32);
        const int frameWidth = image.width() / 4;
        const int frameHeight = image.height() / 4;
        for (int row = 0; row < 4; ++row) {
            for (int column = 0; column < 4; ++column) {
                const QRect cell(column * frameWidth, row * frameHeight, frameWidth, frameHeight);
                int left = cell.right();
                int right = cell.left();
                int top = cell.bottom();
                int bottom = cell.top();
                for (int y = cell.top(); y <= cell.bottom(); ++y) {
                    for (int x = cell.left(); x <= cell.right(); ++x) {
                        if (qAlpha(image.pixel(x, y)) <= 32) continue;
                        left = qMin(left, x);
                        right = qMax(right, x);
                        top = qMin(top, y);
                        bottom = qMax(bottom, y);
                    }
                }
                m_frameBounds << (right >= left && bottom >= top
                                      ? QRect(QPoint(left, top), QPoint(right, bottom))
                                      : cell);
            }
        }
    }
}

double AmbientAnimal::speedPixelsPerSecond() const
{
    if (m_kind == Kind::Chicken || m_kind == Kind::Bird) return 27.0;
    if (m_kind == Kind::Dog) return 25.0;
    if (m_kind == Kind::Horse) return 24.0;
    if (m_kind == Kind::Cow) return 15.0;
    if (m_kind == Kind::Yak) return 14.0;
    return 18.0;
}

void AmbientAnimal::update(int deltaMs, const TileMap &tileMap, const QPointF &playerCenter)
{
    m_phaseMs = (m_phaseMs + deltaMs) % 120000;
    m_moving = false;
    if (m_route.size() < 2) {
        m_walkAnimationMs = 0;
        return;
    }

    const QPointF playerDelta = center() - playerCenter;
    const double playerDistance2 = playerDelta.x() * playerDelta.x() + playerDelta.y() * playerDelta.y();
    if (playerDistance2 < 42.0 * 42.0 && m_kind != Kind::Bird) {
        m_waitTimerMs = qMax(m_waitTimerMs, 350);
        m_walkAnimationMs = 0;
        return;
    }
    if (m_waitTimerMs > 0) {
        m_waitTimerMs = qMax(0, m_waitTimerMs - deltaMs);
        m_walkAnimationMs = 0;
        return;
    }

    const int routeSize = static_cast<int>(m_route.size());
    const int targetIndex = (m_routeIndex + m_routeDirection + routeSize) % routeSize;
    const QPoint targetTile = m_route.at(targetIndex);
    const QPointF target(targetTile.x() * TileMap::TileSize, targetTile.y() * TileMap::TileSize);
    const QPointF delta = target - m_position;
    const double distance = qSqrt(delta.x() * delta.x() + delta.y() * delta.y());
    if (distance < 1.0) {
        m_position = target;
        m_routeIndex = targetIndex;
        m_waitTimerMs = 900 + (targetTile.x() * 59 + targetTile.y() * 101) % 2300;
        m_walkAnimationMs = 0;
        return;
    }

    const double maxStep = speedPixelsPerSecond() * deltaMs / 1000.0;
    QPointF candidate = m_position;
    if (qAbs(delta.x()) > 0.5) {
        const double step = qMin(qAbs(delta.x()), maxStep);
        const double direction = delta.x() > 0.0 ? 1.0 : -1.0;
        candidate.rx() += direction * step;
        m_facingRight = direction > 0.0;
        m_directionRow = m_facingRight ? 2 : 1;
    } else {
        const double step = qMin(qAbs(delta.y()), maxStep);
        const double direction = delta.y() > 0.0 ? 1.0 : -1.0;
        candidate.ry() += direction * step;
        m_directionRow = direction > 0.0 ? 0 : 3;
    }
    if (m_kind != Kind::Bird && tileMap.collidesWithBlockedTile(collisionRectAt(candidate))) {
        // Walk back along the same cardinal leg instead of skipping to a
        // different waypoint and creating an abrupt sideways detour.
        m_routeDirection *= -1;
        m_waitTimerMs = 1400;
        m_walkAnimationMs = 0;
        return;
    }
    m_position = candidate;
    m_moving = true;
    m_walkAnimationMs = (m_walkAnimationMs + deltaMs) % 120000;
}

void AmbientAnimal::draw(QPainter &painter, const QPointF &cameraOffset) const
{
    const QPointF base = m_position + QPointF(16.0, 30.0) - cameraOffset;

    if (!m_spriteSheet.isNull()) {
        const int frameWidth = m_spriteSheet.width() / 4;
        const int frameHeight = m_spriteSheet.height() / 4;
        int frame = m_moving ? (m_walkAnimationMs / 120) % 4 : 0;
        if (m_kind == Kind::Bird) frame = (m_phaseMs / 115) % 4;
        else if (m_kind == Kind::Chicken && !m_moving && (m_phaseMs / 500) % 5 == 0) frame = 2;

        QSizeF targetSize(52.0, 52.0);
        if (m_kind == Kind::Horse || m_kind == Kind::Cow) targetSize = QSizeF(60.0, 60.0);
        else if (m_kind == Kind::Chicken) targetSize = QSizeF(40.0, 40.0);
        else if (m_kind == Kind::Bird) targetSize = QSizeF(48.0, 48.0);

        const qreal hover = m_kind == Kind::Bird
                                ? -3.0 + qSin(m_phaseMs / 110.0) * 1.5
                                : 0.0;
        const int frameIndex = m_directionRow * 4 + frame;
        const QRect source = m_frameBounds.value(frameIndex,
                                                  QRect(frame * frameWidth,
                                                        m_directionRow * frameHeight,
                                                        frameWidth, frameHeight));
        const qreal scale = qMin(targetSize.width() / frameWidth,
                                 targetSize.height() / frameHeight);
        const QSizeF visibleSize(source.width() * scale, source.height() * scale);
        const qreal stepLift = m_moving && (frame == 1 || frame == 3) ? -1.25 : 0.0;
        // Each AI-generated frame has different transparent padding.  Crop
        // that padding and bottom-center the visible pixels so feet stay
        // planted instead of jittering left/right between frames.
        const QRectF target(base.x() - visibleSize.width() / 2.0,
                            base.y() + 4.0 + hover + stepLift - visibleSize.height(),
                            visibleSize.width(), visibleSize.height());

        painter.save();
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(20, 18, 15, m_kind == Kind::Bird ? 35 : 60));
        const qreal shadowWidth = m_kind == Kind::Horse || m_kind == Kind::Cow
                                      ? 34.0
                                      : (m_kind == Kind::Chicken ? 19.0 : 26.0);
        painter.drawEllipse(QRectF(base.x() - shadowWidth / 2.0, base.y() - 3.0,
                                   shadowWidth, 7.0));
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.drawPixmap(target, m_spriteSheet, source);
        painter.restore();
        return;
    }

    const int bob = m_moving ? static_cast<int>(qRound(qSin(m_phaseMs / 80.0))) : 0;
    const int leg = m_moving ? ((m_phaseMs / 150) % 2 == 0 ? 2 : -2) : 0;

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(20, 18, 15, 60));
    painter.drawEllipse(QRectF(base.x() - 13, base.y() - 3, 26, 7));
    painter.translate(base.x(), base.y() + bob);
    if (!m_facingRight) painter.scale(-1.0, 1.0);

    if (m_kind == Kind::Chicken) {
        const int peck = m_moving ? 0 : ((m_phaseMs / 430) % 4 == 0 ? 4 : 0);
        painter.setPen(QPen(QColor(70, 42, 22), 2));
        painter.drawLine(-4, -2, -5 + leg, 3);
        painter.drawLine(2, -2, 3 - leg, 3);
        painter.setPen(QPen(QColor(91, 57, 28), 1));
        painter.setBrush(QColor(202, 151, 77));
        painter.drawEllipse(QRect(-9, -15, 16, 13));
        painter.setBrush(QColor(225, 181, 100));
        painter.drawEllipse(QRect(3, -19 + peck, 9, 9));
        painter.setBrush(QColor(190, 45, 35));
        painter.drawEllipse(QRect(6, -21 + peck, 4, 4));
        painter.setBrush(QColor(230, 180, 55));
        QPolygon beak; beak << QPoint(11, -16 + peck) << QPoint(16, -14 + peck) << QPoint(11, -12 + peck);
        painter.drawPolygon(beak);
    } else if (m_kind == Kind::Dog) {
        const int wag = static_cast<int>(qRound(qSin(m_phaseMs / 90.0) * 4.0));
        painter.setPen(QPen(QColor(80, 50, 28), 3));
        painter.drawLine(-9, -7, -16, -12 + wag);
        painter.drawLine(-6, -3, -7 + leg, 3);
        painter.drawLine(7, -3, 8 - leg, 3);
        painter.setPen(QPen(QColor(78, 48, 27), 1));
        painter.setBrush(QColor(176, 119, 65));
        painter.drawRoundedRect(QRect(-11, -16, 23, 14), 5, 5);
        painter.setBrush(QColor(153, 91, 48));
        painter.drawEllipse(QRect(7, -21, 12, 12));
        painter.drawEllipse(QRect(8, -24, 5, 8));
        painter.setBrush(QColor(35, 28, 22));
        painter.drawEllipse(QRect(17, -16, 3, 3));
    } else if (m_kind == Kind::Yak) {
        painter.setPen(QPen(QColor(62, 43, 31), 3));
        painter.drawLine(-10, -5, -11 + leg, 4);
        painter.drawLine(9, -5, 10 - leg, 4);
        painter.setPen(QPen(QColor(52, 36, 27), 1));
        painter.setBrush(QColor(91, 62, 43));
        painter.drawRoundedRect(QRect(-17, -22, 31, 19), 6, 6);
        painter.setBrush(QColor(72, 50, 38));
        painter.drawEllipse(QRect(9, -25, 15, 15));
        painter.setPen(QPen(QColor(226, 207, 160), 2));
        painter.drawArc(QRect(10, -31, 10, 12), 20 * 16, 130 * 16);
        painter.drawArc(QRect(17, -31, 10, 12), 30 * 16, 130 * 16);
        painter.setPen(QPen(QColor(55, 38, 28), 1));
        for (int x = -14; x <= 11; x += 5) painter.drawLine(x, -8, x - 1, -1);
    } else if (m_kind == Kind::Bird) {
        const int flap = m_moving ? ((m_phaseMs / 120) % 2 == 0 ? 4 : -2) : 0;
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(35, 39, 45));
        painter.drawEllipse(QRect(-8, -17, 16, 12));
        QPolygon wing; wing << QPoint(-2, -14) << QPoint(-13, -13 - flap) << QPoint(-5, -5);
        painter.drawPolygon(wing);
        painter.setBrush(QColor(190, 145, 45));
        QPolygon beak; beak << QPoint(7, -14) << QPoint(13, -12) << QPoint(7, -10);
        painter.drawPolygon(beak);
    } else {
        painter.setPen(QPen(QColor(78, 62, 43), 2));
        painter.drawLine(-8, -4, -9 + leg, 4);
        painter.drawLine(7, -4, 8 - leg, 4);
        painter.setPen(QPen(QColor(91, 73, 49), 1));
        painter.setBrush(QColor(218, 204, 165));
        painter.drawRoundedRect(QRect(-13, -19, 25, 16), 6, 6);
        painter.drawEllipse(QRect(8, -22, 12, 12));
        painter.setPen(QPen(QColor(91, 73, 49), 2));
        painter.drawLine(-12, -14, -18, -18);
        painter.setPen(QPen(QColor(105, 82, 52), 2));
        painter.drawArc(QRect(9, -27, 8, 10), 30 * 16, 120 * 16);
        painter.drawArc(QRect(15, -27, 8, 10), 30 * 16, 120 * 16);
    }
    painter.restore();
}

bool AmbientAnimal::isNear(const QPointF &point, double rangePixels) const
{
    const QPointF delta = center() - point;
    return delta.x() * delta.x() + delta.y() * delta.y() <= rangePixels * rangePixels;
}

QPointF AmbientAnimal::center() const { return m_position + QPointF(16.0, 16.0); }
QRectF AmbientAnimal::collisionRectAt(const QPointF &position) const
{
    qreal width = 19.0;
    qreal height = 8.0;
    if (m_kind == Kind::Chicken) {
        width = 13.0;
        height = 6.0;
    } else if (m_kind == Kind::Dog) {
        width = 21.0;
    } else if (m_kind == Kind::Horse || m_kind == Kind::Cow || m_kind == Kind::Yak) {
        width = 29.0;
        height = 9.0;
    } else if (m_kind == Kind::Bird) {
        return QRectF();
    }
    return QRectF(position.x() + 16.0 - width / 2.0,
                  position.y() + 30.0 - height,
                  width, height);
}

QRectF AmbientAnimal::collisionRect() const { return collisionRectAt(m_position); }
double AmbientAnimal::feetY() const { return collisionRect().bottom(); }
bool AmbientAnimal::isGrounded() const { return m_kind != Kind::Bird; }

QString AmbientAnimal::displayName() const
{
    switch (m_kind) {
    case Kind::Chicken: return QStringLiteral("Village Hen");
    case Kind::Dog: return QStringLiteral("Village Dog");
    case Kind::Yak: return QStringLiteral("Hill Yak");
    case Kind::Bird: return QStringLiteral("Himalayan Hill Bird");
    case Kind::Horse: return QStringLiteral("Mountain Horse");
    case Kind::Cow: return QStringLiteral("Hill Cow");
    case Kind::Goat: default: return QStringLiteral("Village Goat");
    }
}

QString AmbientAnimal::interactionLine() const
{
    switch (m_kind) {
    case Kind::Chicken: return QStringLiteral("The hen clucks, scratches twice at the road, and finds something invisible to you.");
    case Kind::Dog: return QStringLiteral("The village dog sniffs your hand, circles once, and settles beside your feet.");
    case Kind::Yak: return QStringLiteral("The yak exhales a warm cloud and watches you with patient, heavy-lidded eyes.");
    case Kind::Bird: return QStringLiteral("The hill bird tilts its head, gives one bright call, and flutters just out of reach.");
    case Kind::Horse: return QStringLiteral("The horse flicks one ear toward you, then lowers its head to nose the grass.");
    case Kind::Cow: return QStringLiteral("The cow rings its little neck bell and regards you with calm, steady eyes.");
    case Kind::Goat: default: return QStringLiteral("The goat investigates your sleeve, decides it is not food, and returns to grazing.");
    }
}

QString AmbientAnimal::portraitFile() const
{
    switch (m_kind) {
    case Kind::Dog: return QStringLiteral("dog_sheet.png");
    case Kind::Horse: return QStringLiteral("horse_sheet.png");
    case Kind::Cow: return QStringLiteral("cow_sheet.png");
    case Kind::Chicken: return QStringLiteral("chicken_sheet.png");
    case Kind::Bird: return QStringLiteral("bird_sheet.png");
    case Kind::Goat: return QStringLiteral("mountain_goat_sheet.png");
    case Kind::Yak: default: return QStringLiteral("villager.png");
    }
}
