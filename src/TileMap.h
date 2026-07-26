/*
    TileMap.h
    Loads and renders PNG tiles, stores map layout, handles collision,
    handcrafted Nepal-inspired area layouts and procedural maps.
*/

#ifndef TILEMAP_H
#define TILEMAP_H

#include <QColor>
#include <QHash>
#include <QPainter>
#include <QPixmap>
#include <QPoint>
#include <QPointF>
#include <QRectF>
#include <QSet>
#include <QSize>
#include <QString>
#include <QVector>

class GameState;

class TileMap
{
public:
    static constexpr int TileSize = 32;
    static constexpr int DefaultMapWidth = 28;
    static constexpr int DefaultMapHeight = 20;

    static constexpr int EmptyTile = 0;
    static constexpr int GrassTile = 1;
    static constexpr int DirtTile = 2;
    static constexpr int WallTile = 3;
    static constexpr int WaterTile = 4;
    static constexpr int TempleFloorTile = 5;
    static constexpr int NatureTile = 6;
    static constexpr int ExitTile = 7;
    static constexpr int FlowerGrassTile = 8;
    static constexpr int StonePathTile = 9;
    static constexpr int CliffTile = 10;
    static constexpr int MountainPathTile = 11;
    static constexpr int DarkGroundTile = 12;
    static constexpr int CaveFloorTile = 13;
    static constexpr int SnowTile = 14;
    static constexpr int IceTile = 15;

    TileMap();

    void loadDefaultTiles(const QString &assetsRootPath);
    void setAreaMap(int areaNumber, int bossNumber);
    void setVillageHeartlandMap();
    void setMustangFoothillsMap();
    void setShadowForestMap();
    void setFrozenShrineMap();
    void setProceduralMap(const QVector<QVector<int>> &tiles);

    void draw(QPainter &painter, const QPointF &cameraOffset, const QSize &viewportSize, const GameState &state) const;
    void draw(QPainter &painter, const QPointF &cameraOffset, const QSize &viewportSize) const;

    int tileAt(int tileX, int tileY) const;
    void setTileAt(int tileX, int tileY, int tileId);
    bool isBlockedTile(int tileId) const;
    bool isBlockedAtTile(const QPoint &tile) const;
    bool collidesWithBlockedTile(const QRectF &worldRect) const;
    void clearDecorationCollision();
    void addDecorationCollision(const QPoint &tile, bool structural = false);
    void removeDecorationCollision(const QPoint &tile);
    bool hasDecorationCollision(const QPoint &tile) const;
    bool hasStructuralDecorationCollision(const QPoint &tile) const;

    int mapWidth() const;
    int mapHeight() const;
    QSize worldPixelSize() const;
    QPoint spawnTile() const;
    QPoint exitTile() const;
    QPoint tileFromWorldPoint(const QPointF &worldPoint) const;
    QPointF tileCenterWorld(int tileX, int tileY) const;

private:
    QVector<QVector<int>> m_tiles;
    QHash<int, QPixmap> m_pixmaps;
    QHash<int, QVector<QPixmap>> m_tileVariants;
    QHash<int, QColor> m_fallbackColors;
    QHash<int, QString> m_tileNames;
    QSet<QPoint> m_decorationCollisionTiles;
    QSet<QPoint> m_structuralDecorationCollisionTiles;
    QPoint m_spawnTile;
    QPoint m_exitTile;

    void resizeAndFill(int width, int height, int tileId);
    void loadTile(int id, const QString &fileName, const QString &assetsRootPath);
    QColor fallbackColorFor(int tileId) const;
    void drawOneTile(QPainter &painter, int tileId, const QRect &targetRect,
                     int tileX, int tileY) const;
    void drawFlowers(QPainter &painter, const QRect &targetRect, int tileX, int tileY) const;
};

#endif // TILEMAP_H
