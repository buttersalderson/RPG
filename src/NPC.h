/*
    NPC.h
    Defines interactable overworld characters and boss triggers.
*/

#ifndef NPC_H
#define NPC_H

#include <QPixmap>
#include <QColor>
#include <QPoint>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QStringList>
#include <QVector>

class GameState;
class QPainter;
class TileMap;

class NPC
{
public:
    enum class Role
    {
        Villager,
        Elder,
        Monk,
        Boss,
        Shelter,
        QuestGiver,
        Shrine
    };

    enum class Activity
    {
        Idle,
        Walk,
        Sweep,
        TendHerbs,
        Hammer,
        Pray,
        Carry
    };

    enum class HeldProp
    {
        None,
        Broom,
        HerbBasket,
        Hammer,
        PrayerMala,
        Firewood,
        GrainSack,
        TeaTray,
        TravelPack
    };

    NPC();
    NPC(const QString &name,
        const QPoint &tilePosition,
        const QString &spriteFile,
        const QStringList &dialogLines,
        Role role,
        bool startsBattle = false,
        const QColor &auraColor = QColor(),
        int visualVariant = 0);

    void load(const QString &assetsRootPath);
    void setRoutine(const QVector<QPoint> &route, Activity activity, double speedPixelsPerSecond = 22.0);
    void setHeldProp(HeldProp prop);
    void update(int deltaMs, const TileMap &tileMap, const QPointF &playerCenter);
    void draw(QPainter &painter, const QPointF &cameraOffset) const;
    bool isNear(const QPointF &playerCenter, double rangePixels) const;

    QString name() const;
    QString spriteFile() const;
    QPoint tilePosition() const;
    QPointF worldPosition() const;
    QPointF center() const;
    QRectF collisionRect() const;
    double feetY() const;
    QStringList dialogForState(const GameState &state) const;
    Role role() const;
    bool startsBattle() const;
    HeldProp heldProp() const;

private:
    QString m_name;
    QPoint m_tilePosition;
    QString m_spriteFile;
    QStringList m_dialogLines;
    Role m_role;
    bool m_startsBattle;
    QColor m_auraColor;
    int m_visualVariant;
    QPixmap m_sprite;
    QPointF m_worldPosition;
    QVector<QPoint> m_route;
    int m_routeIndex;
    int m_waitTimerMs;
    int m_activityPhaseMs;
    double m_moveSpeed;
    Activity m_activity;
    HeldProp m_heldProp;
    bool m_isMoving;
    bool m_isSpriteSheet;
    int m_directionRow;

};

#endif // NPC_H
