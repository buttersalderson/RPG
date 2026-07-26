/*
    TileMap.cpp
    Implements PNG tile rendering, collision,
    and handmade Nepal-inspired area layouts.
*/

#include "TileMap.h"
#include "GameState.h"
#include "ProceduralMap.h"

#include <QDebug>
#include <QDir>
#include <QPen>
#include <QImage>
#include <QPainter>
#include <QTransform>
#include <QtMath>
#include <QtGlobal>

TileMap::TileMap()
    : m_spawnTile(13, 16),
      m_exitTile(13, 2)
{
    const QVector<QPair<int, QString>> names{
        {EmptyTile, QStringLiteral("empty")},
        {GrassTile, QStringLiteral("grass")},
        {DirtTile, QStringLiteral("dirt path")},
        {WallTile, QStringLiteral("wall/cliff")},
        {WaterTile, QStringLiteral("water")},
        {TempleFloorTile, QStringLiteral("temple floor")},
        {NatureTile, QStringLiteral("dense nature")},
        {ExitTile, QStringLiteral("exit")},
        {FlowerGrassTile, QStringLiteral("flower grass")},
        {StonePathTile, QStringLiteral("stone path")},
        {CliffTile, QStringLiteral("cliff")},
        {MountainPathTile, QStringLiteral("mountain path")},
        {DarkGroundTile, QStringLiteral("dark ground")},
        {CaveFloorTile, QStringLiteral("cave floor")},
        {SnowTile, QStringLiteral("snow")},
        {IceTile, QStringLiteral("ice")}
    };
    for (const auto &pair : names) {
        m_tileNames.insert(pair.first, pair.second);
    }

    m_fallbackColors.insert(EmptyTile, QColor(0, 0, 0));
    m_fallbackColors.insert(GrassTile, QColor(70, 165, 70));
    m_fallbackColors.insert(DirtTile, QColor(154, 112, 72));
    m_fallbackColors.insert(WallTile, QColor(95, 96, 110));
    m_fallbackColors.insert(WaterTile, QColor(38, 105, 194));
    m_fallbackColors.insert(TempleFloorTile, QColor(180, 156, 116));
    m_fallbackColors.insert(NatureTile, QColor(30, 105, 45));
    m_fallbackColors.insert(ExitTile, QColor(170, 120, 220));
    m_fallbackColors.insert(FlowerGrassTile, QColor(95, 180, 82));
    m_fallbackColors.insert(StonePathTile, QColor(132, 132, 138));
    m_fallbackColors.insert(CliffTile, QColor(104, 92, 70));
    m_fallbackColors.insert(MountainPathTile, QColor(146, 128, 100));
    m_fallbackColors.insert(DarkGroundTile, QColor(52, 44, 38));
    m_fallbackColors.insert(CaveFloorTile, QColor(60, 60, 65));
    m_fallbackColors.insert(SnowTile, QColor(228, 235, 245));
    m_fallbackColors.insert(IceTile, QColor(170, 215, 248));

    resizeAndFill(DefaultMapWidth, DefaultMapHeight, GrassTile);
}

void TileMap::loadDefaultTiles(const QString &assetsRootPath)
{
    m_pixmaps.clear();
    loadTile(GrassTile, QStringLiteral("grass.png"), assetsRootPath);
    loadTile(DirtTile, QStringLiteral("dirt.png"), assetsRootPath);
    loadTile(WallTile, QStringLiteral("wall.png"), assetsRootPath);
    loadTile(WaterTile, QStringLiteral("water.png"), assetsRootPath);
    loadTile(TempleFloorTile, QStringLiteral("path.png"), assetsRootPath);
    // NatureTile is retained as a legacy ID, but the old tree-icon placeholder
    // must never appear. If an older/generated layout still contains ID 6,
    // render it as ordinary grass.
    loadTile(NatureTile, QStringLiteral("grass.png"), assetsRootPath);
    loadTile(ExitTile, QStringLiteral("exit.png"), assetsRootPath);
    loadTile(FlowerGrassTile, QStringLiteral("flower_grass.png"), assetsRootPath);
    loadTile(StonePathTile, QStringLiteral("stone_path.png"), assetsRootPath);
    loadTile(CliffTile, QStringLiteral("cliff.png"), assetsRootPath);
    loadTile(MountainPathTile, QStringLiteral("mountain_path.png"), assetsRootPath);
    loadTile(DarkGroundTile, QStringLiteral("dark_ground.png"), assetsRootPath);
    loadTile(CaveFloorTile, QStringLiteral("cave_floor.png"), assetsRootPath);
    loadTile(SnowTile, QStringLiteral("snow.png"), assetsRootPath);
    loadTile(IceTile, QStringLiteral("ice.png"), assetsRootPath);
}

void TileMap::setAreaMap(int areaNumber, int bossNumber)
{
    if (areaNumber <= 1) {
        setVillageHeartlandMap();
    } else if (areaNumber == 2) {
        setMustangFoothillsMap();
    } else if (areaNumber == 3) {
        setShadowForestMap();
    } else if (areaNumber == 4) {
        setFrozenShrineMap();
    } else {
        ProceduralMap generator;
        setProceduralMap(generator.generate(bossNumber, 40, 26));
    }
}

void TileMap::setVillageHeartlandMap()
{
    resizeAndFill(34, 24, FlowerGrassTile);
    m_spawnTile = QPoint(16, 20);
    m_exitTile = QPoint(16, 2);

    for (int x = 0; x < mapWidth(); ++x) {
        setTileAt(x, 0, CliffTile);
        setTileAt(x, mapHeight() - 1, CliffTile);
    }
    for (int y = 0; y < mapHeight(); ++y) {
        setTileAt(0, y, CliffTile);
        setTileAt(mapWidth() - 1, y, CliffTile);
    }

    // A readable two-tile main road joins the south gate, village square,
    // temple, and mountain exit. Side lanes lead to homes and both caves.
    for (int y = 2; y <= 22; ++y) {
        setTileAt(16, y, StonePathTile);
        setTileAt(17, y, StonePathTile);
    }
    for (int y = 7; y <= 13; ++y) {
        for (int x = 10; x <= 23; ++x) {
            setTileAt(x, y, TempleFloorTile);
        }
    }
    for (int y = 17; y <= 19; ++y) {
        for (int x = 3; x <= 31; ++x) {
            setTileAt(x, y, DirtTile);
        }
    }
    for (int x = 5; x <= 16; ++x) {
        setTileAt(x, 11, DirtTile);
        setTileAt(x, 12, DirtTile);
    }
    for (int x = 23; x <= 29; ++x) {
        setTileAt(x, 15, DirtTile);
        setTileAt(x, 16, DirtTile);
    }
    for (int y = 18; y <= 21; ++y) {
        setTileAt(4, y, DirtTile);
        setTileAt(5, y, DirtTile);
        setTileAt(30, y, DirtTile);
        setTileAt(31, y, DirtTile);
    }
    for (int y = 2; y <= 6; ++y) {
        for (int x = 25; x <= 29; ++x) {
            setTileAt(x, y, WaterTile);
        }
    }
    for (int y = 3; y <= 15; ++y) {
        for (int x = 2; x <= 7; ++x) {
            if ((x + y) % 3 != 0) setTileAt(x, y, GrassTile);
        }
    }

    setTileAt(m_exitTile.x(), m_exitTile.y(), ExitTile);
}

void TileMap::setMustangFoothillsMap()
{
    resizeAndFill(38, 26, MountainPathTile);
    m_spawnTile = QPoint(4, 21);
    m_exitTile = QPoint(33, 4);

    for (int x = 0; x < mapWidth(); ++x) {
        setTileAt(x, 0, CliffTile);
        setTileAt(x, mapHeight() - 1, CliffTile);
    }
    for (int y = 0; y < mapHeight(); ++y) {
        setTileAt(0, y, CliffTile);
        setTileAt(mapWidth() - 1, y, CliffTile);
    }

    // Ragged elevation bands replace rectangular grass and snow shelves.
    // The two-tile transition bands let foothill scrub thin naturally into
    // exposed mountain earth and, higher up, wind-packed snow.
    for (int y = 1; y < mapHeight() - 1; ++y) {
        for (int x = 1; x < mapWidth() - 1; ++x) {
            const int terrainNoise = (x * 37 + y * 61 + x * y * 7) % 100;
            const int greenEdge = 18 + ((y * 11 + y * y * 3) % 6);
            if (y >= 9 && (x <= greenEdge || (x <= greenEdge + 2 && terrainNoise < 42))) {
                setTileAt(x, y, terrainNoise < 14 ? FlowerGrassTile : GrassTile);
            }

            const int snowLine = 5 + ((x * 7 + x * x * 3) % 5);
            if (x >= 18 && (y <= snowLine || (y <= snowLine + 2 && terrainNoise < 48))) {
                setTileAt(x, y, terrainNoise < 18 ? IceTile : SnowTile);
            }

            const int caveDx = x - 34;
            const int caveDy = y - 19;
            const int caveDistance = caveDx * caveDx * 2 + caveDy * caveDy * 3;
            if (caveDistance <= 42) {
                setTileAt(x, y, caveDistance <= 20 ? CaveFloorTile : DarkGroundTile);
            }
        }
    }

    // Two-tile caravan road with visible branches into the smithy terrace,
    // regional dungeon, gale shrine, and northern exit.
    for (int x = 3; x <= 28; ++x) {
        setTileAt(x, 20, DirtTile);
        setTileAt(x, 21, DirtTile);
    }
    for (int y = 4; y <= 21; ++y) {
        setTileAt(27, y, DirtTile);
        setTileAt(28, y, DirtTile);
    }
    for (int x = 27; x <= 33; ++x) {
        setTileAt(x, 4, StonePathTile);
        setTileAt(x, 5, StonePathTile);
    }
    for (int y = 14; y <= 21; ++y) {
        setTileAt(31, y, DirtTile);
        setTileAt(32, y, DirtTile);
    }
    for (int x = 5; x <= 27; ++x) {
        setTileAt(x, 12, MountainPathTile);
        setTileAt(x, 13, MountainPathTile);
    }
    for (int y = 14; y <= 19; ++y) {
        for (int x = 3; x <= 13; ++x) {
            setTileAt(x, y, StonePathTile);
        }
    }

    setTileAt(m_exitTile.x(), m_exitTile.y(), ExitTile);
}

void TileMap::setShadowForestMap()
{
    resizeAndFill(40, 28, GrassTile);
    m_spawnTile = QPoint(3, 24);
    m_exitTile = QPoint(35, 4);

    for (int x = 0; x < mapWidth(); ++x) {
        setTileAt(x, 0, CliffTile);
        setTileAt(x, mapHeight() - 1, CliffTile);
    }
    for (int y = 0; y < mapHeight(); ++y) {
        setTileAt(0, y, CliffTile);
        setTileAt(mapWidth() - 1, y, CliffTile);
    }

    for (int y = 1; y < mapHeight() - 1; ++y) {
        for (int x = 1; x < mapWidth() - 1; ++x) {
            const QPoint groveCenters[]{
                QPoint(5, 6), QPoint(17, 5), QPoint(31, 7),
                QPoint(7, 20), QPoint(20, 22), QPoint(34, 21)
            };
            int nearestGrove = 10000;
            for (const QPoint &center : groveCenters) {
                const int dx = x - center.x();
                const int dy = y - center.y();
                nearestGrove = qMin(nearestGrove, dx * dx + dy * dy);
            }
            const int raggedEdge = (x * 17 + y * 29 + x * y * 3) % 13;
            setTileAt(x, y, nearestGrove < 18 + raggedEdge ? DarkGroundTile : GrassTile);
        }
    }

    // The Crowroot road is a deliberate two-tile switchback. Its visible
    // branches lead to the camp, stupa, dungeon cave, sanctum, and exit.
    for (int x = 3; x <= 10; ++x) {
        setTileAt(x, 23, DirtTile);
        setTileAt(x, 24, DirtTile);
    }
    for (int y = 15; y <= 24; ++y) {
        setTileAt(9, y, DirtTile);
        setTileAt(10, y, DirtTile);
    }
    for (int y = 7; y <= 14; ++y) {
        setTileAt(9, y, DirtTile);
        setTileAt(10, y, DirtTile);
    }
    for (int x = 9; x <= 25; ++x) {
        setTileAt(x, 15, DirtTile);
        setTileAt(x, 16, DirtTile);
    }
    for (int y = 10; y <= 16; ++y) {
        setTileAt(24, y, DirtTile);
        setTileAt(25, y, DirtTile);
    }
    for (int x = 24; x <= 32; ++x) {
        setTileAt(x, 10, DirtTile);
        setTileAt(x, 11, DirtTile);
    }
    for (int y = 4; y <= 11; ++y) {
        setTileAt(31, y, DirtTile);
        setTileAt(32, y, DirtTile);
    }
    for (int x = 31; x <= 35; ++x) {
        setTileAt(x, 4, DirtTile);
        setTileAt(x, 5, DirtTile);
    }
    for (int y = 16; y <= 21; ++y) {
        setTileAt(21, y, DirtTile);
        setTileAt(22, y, DirtTile);
    }
    for (int x = 22; x <= 25; ++x) {
        setTileAt(x, 20, CaveFloorTile);
        setTileAt(x, 21, CaveFloorTile);
    }
    for (int y = 10; y <= 17; ++y) {
        setTileAt(32, y, DirtTile);
        setTileAt(33, y, DirtTile);
    }
    for (int x = 33; x <= 36; ++x) {
        setTileAt(x, 16, CaveFloorTile);
        setTileAt(x, 17, CaveFloorTile);
    }
    for (int y = 11; y <= 14; ++y) {
        for (int x = 27; x <= 29; ++x) {
            setTileAt(x, y, StonePathTile);
        }
    }
    for (int x = 34; x <= 37; ++x) {
        for (int yy = 8; yy <= 12; ++yy) {
            setTileAt(x, yy, WaterTile);
        }
    }
    for (int x = 6; x <= 12; ++x) {
        for (int yy = 5; yy <= 9; ++yy) {
            setTileAt(x, yy, FlowerGrassTile);
        }
    }

    setTileAt(m_exitTile.x(), m_exitTile.y(), ExitTile);
}

void TileMap::setFrozenShrineMap()
{
    resizeAndFill(42, 30, SnowTile);
    m_spawnTile = QPoint(4, 25);
    m_exitTile = QPoint(36, 5);

    for (int x = 0; x < mapWidth(); ++x) {
        setTileAt(x, 0, CliffTile);
        setTileAt(x, mapHeight() - 1, CliffTile);
    }
    for (int y = 0; y < mapHeight(); ++y) {
        setTileAt(0, y, CliffTile);
        setTileAt(mapWidth() - 1, y, CliffTile);
    }

    for (int y = 2; y < mapHeight() - 2; ++y) {
        for (int x = 2; x < mapWidth() - 2; ++x) {
            const QPoint iceCenters[]{
                QPoint(8, 7), QPoint(18, 20), QPoint(29, 8), QPoint(36, 17)
            };
            int nearestIce = 10000;
            for (const QPoint &center : iceCenters) {
                const int dx = x - center.x();
                const int dy = y - center.y();
                nearestIce = qMin(nearestIce, dx * dx + dy * dy);
            }
            const int raggedEdge = (x * 11 + y * 23 + x * y) % 9;
            if (nearestIce < 10 + raggedEdge) setTileAt(x, y, IceTile);

            const QPoint cavernCenters[]{QPoint(34, 22), QPoint(30, 27)};
            int nearestCavern = 10000;
            for (const QPoint &center : cavernCenters) {
                const int dx = x - center.x();
                const int dy = y - center.y();
                nearestCavern = qMin(nearestCavern, dx * dx * 2 + dy * dy * 3);
            }
            if (nearestCavern < 38) {
                setTileAt(x, y, nearestCavern < 21 ? CaveFloorTile : DarkGroundTile);
            }
        }
    }

    // Broad pilgrim road and temple approach remain visible through the snow.
    for (int x = 4; x <= 36; ++x) {
        setTileAt(x, 24, MountainPathTile);
        setTileAt(x, 25, MountainPathTile);
    }
    for (int y = 9; y <= 25; ++y) {
        setTileAt(21, y, MountainPathTile);
        setTileAt(22, y, MountainPathTile);
    }
    for (int y = 8; y <= 15; ++y) {
        for (int x = 16; x <= 27; ++x) {
            setTileAt(x, y, TempleFloorTile);
        }
    }
    for (int y = 5; y <= 9; ++y) {
        setTileAt(21, y, StonePathTile);
        setTileAt(22, y, StonePathTile);
    }
    for (int x = 21; x <= 36; ++x) {
        setTileAt(x, 5, StonePathTile);
        setTileAt(x, 6, StonePathTile);
    }
    for (int y = 20; y <= 25; ++y) {
        setTileAt(32, y, MountainPathTile);
        setTileAt(33, y, MountainPathTile);
    }
    for (int y = 7; y <= 16; ++y) {
        for (int x = 27; x <= 37; ++x) {
            const int dx = x - 32;
            const int dy = y - 11;
            const int edgeNoise = (x * 19 + y * 31 + x * y) % 11;
            if (dx * dx * 2 + dy * dy * 3 < 34 + edgeNoise) {
                setTileAt(x, y, IceTile);
            }
        }
    }

    setTileAt(m_exitTile.x(), m_exitTile.y(), ExitTile);
}

void TileMap::setProceduralMap(const QVector<QVector<int>> &tiles)
{
    if (tiles.isEmpty() || tiles.first().isEmpty()) {
        setVillageHeartlandMap();
        return;
    }
    m_tiles = tiles;
    m_decorationCollisionTiles.clear();
    m_structuralDecorationCollisionTiles.clear();
    m_spawnTile = QPoint(2, mapHeight() / 2);
    m_exitTile = QPoint(mapWidth() - 3, mapHeight() / 2);
    setTileAt(m_spawnTile.x(), m_spawnTile.y(), DirtTile);
    setTileAt(m_exitTile.x(), m_exitTile.y(), ExitTile);
}

void TileMap::draw(QPainter &painter, const QPointF &cameraOffset, const QSize &viewportSize, const GameState &state) const
{
    if (viewportSize.isEmpty()) {
        return;
    }

    // Create a 1x resolution image buffer for pixel-perfect tilemap rendering
    QImage tilemapImage(viewportSize, QImage::Format_ARGB32_Premultiplied);
    tilemapImage.fill(Qt::transparent);

    QPainter imagePainter(&tilemapImage);
    imagePainter.setRenderHint(QPainter::Antialiasing, false);
    imagePainter.setRenderHint(QPainter::SmoothPixmapTransform, false);

    const int cameraX = static_cast<int>(qRound(cameraOffset.x()));
    const int cameraY = static_cast<int>(qRound(cameraOffset.y()));
    const int startX = qMax(0, static_cast<int>(qFloor(cameraOffset.x() / TileSize)) - 1);
    const int startY = qMax(0, static_cast<int>(qFloor(cameraOffset.y() / TileSize)) - 1);
    const int endX = qMin(mapWidth() - 1, static_cast<int>(qFloor((cameraOffset.x() + viewportSize.width()) / TileSize)) + 1);
    const int endY = qMin(mapHeight() - 1, static_cast<int>(qFloor((cameraOffset.y() + viewportSize.height()) / TileSize)) + 1);

    for (int y = startY; y <= endY; ++y) {
        for (int x = startX; x <= endX; ++x) {
            const int id = tileAt(x, y);
            // Draw tiles with exact TileSize width and height (no overlap needed at 1x)
            const QRect targetRect(x * TileSize - cameraX,
                                   y * TileSize - cameraY,
                                   TileSize,
                                   TileSize);
            drawOneTile(imagePainter, id, targetRect, x, y);
            if (state.karma() > 24 && (id == DirtTile || id == MountainPathTile) && ((x * 17 + y * 31) % 7 == 0)) {
                drawFlowers(imagePainter, targetRect, x, y);
            }
        }
    }
    imagePainter.end();

    // Now draw the composite image onto the scaled painter
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, false);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter.drawImage(0, 0, tilemapImage);
    painter.restore();
}

void TileMap::draw(QPainter &painter, const QPointF &cameraOffset, const QSize &viewportSize) const
{
    GameState dummy;
    draw(painter, cameraOffset, viewportSize, dummy);
}

int TileMap::tileAt(int tileX, int tileY) const
{
    if (tileY < 0 || tileY >= mapHeight() || tileX < 0 || tileX >= mapWidth()) {
        return EmptyTile;
    }
    return m_tiles.at(tileY).at(tileX);
}

void TileMap::setTileAt(int tileX, int tileY, int tileId)
{
    if (tileY < 0 || tileY >= mapHeight() || tileX < 0 || tileX >= mapWidth()) {
        return;
    }
    m_tiles[tileY][tileX] = tileId;
}

bool TileMap::isBlockedTile(int tileId) const
{
    switch (tileId) {
    case GrassTile:
    case DirtTile:
    case TempleFloorTile:
    case ExitTile:
    case FlowerGrassTile:
    case StonePathTile:
    case MountainPathTile:
    case DarkGroundTile:
    case CaveFloorTile:
    case SnowTile:
    case IceTile:
        return false;
    case EmptyTile:
    case WallTile:
    case WaterTile:
    case NatureTile:
    case CliffTile:
    default:
        // New or malformed tile IDs fail closed until their walkability is
        // deliberately classified, preventing future scenery from becoming
        // an accidental pass-through surface.
        return true;
    }
}

bool TileMap::isBlockedAtTile(const QPoint &tile) const
{
    return isBlockedTile(tileAt(tile.x(), tile.y()))
           || m_decorationCollisionTiles.contains(tile)
           || m_structuralDecorationCollisionTiles.contains(tile);
}

bool TileMap::collidesWithBlockedTile(const QRectF &worldRect) const
{
    const int left = static_cast<int>(qFloor(worldRect.left() / TileSize));
    const int right = static_cast<int>(qFloor((worldRect.right() - 0.01) / TileSize));
    const int top = static_cast<int>(qFloor(worldRect.top() / TileSize));
    const int bottom = static_cast<int>(qFloor((worldRect.bottom() - 0.01) / TileSize));
    for (int y = top; y <= bottom; ++y) {
        for (int x = left; x <= right; ++x) {
            if (isBlockedAtTile(QPoint(x, y))) {
                return true;
            }
        }
    }
    return false;
}

void TileMap::clearDecorationCollision()
{
    m_decorationCollisionTiles.clear();
    m_structuralDecorationCollisionTiles.clear();
}

void TileMap::addDecorationCollision(const QPoint &tile, bool structural)
{
    if (tile.x() < 0 || tile.x() >= mapWidth() || tile.y() < 0 || tile.y() >= mapHeight()) {
        return;
    }
    if (structural) {
        m_structuralDecorationCollisionTiles.insert(tile);
        m_decorationCollisionTiles.remove(tile);
    } else if (!m_structuralDecorationCollisionTiles.contains(tile)) {
        m_decorationCollisionTiles.insert(tile);
    }
}

void TileMap::removeDecorationCollision(const QPoint &tile)
{
    // Interaction and route cleanup may move foliage out of a trail, but
    // structural landmarks such as caves and buildings remain authoritative.
    m_decorationCollisionTiles.remove(tile);
}

bool TileMap::hasDecorationCollision(const QPoint &tile) const
{
    return m_decorationCollisionTiles.contains(tile)
           || m_structuralDecorationCollisionTiles.contains(tile);
}

bool TileMap::hasStructuralDecorationCollision(const QPoint &tile) const
{
    return m_structuralDecorationCollisionTiles.contains(tile);
}

int TileMap::mapWidth() const { return m_tiles.isEmpty() ? 0 : static_cast<int>(m_tiles.first().size()); }
int TileMap::mapHeight() const { return static_cast<int>(m_tiles.size()); }
QSize TileMap::worldPixelSize() const { return QSize(mapWidth() * TileSize, mapHeight() * TileSize); }
QPoint TileMap::spawnTile() const { return m_spawnTile; }
QPoint TileMap::exitTile() const { return m_exitTile; }
QPoint TileMap::tileFromWorldPoint(const QPointF &worldPoint) const
{
    return QPoint(static_cast<int>(qFloor(worldPoint.x() / TileSize)),
                  static_cast<int>(qFloor(worldPoint.y() / TileSize)));
}
QPointF TileMap::tileCenterWorld(int tileX, int tileY) const
{
    return QPointF(tileX * TileSize + TileSize / 2.0, tileY * TileSize + TileSize / 2.0);
}

void TileMap::resizeAndFill(int width, int height, int tileId)
{
    m_tiles = QVector<QVector<int>>(qMax(1, height), QVector<int>(qMax(1, width), tileId));
    m_decorationCollisionTiles.clear();
    m_structuralDecorationCollisionTiles.clear();
}

void TileMap::loadTile(int id, const QString &fileName, const QString &assetsRootPath)
{
    const QString fullPath = QDir(assetsRootPath).filePath(QStringLiteral("tiles/%1").arg(fileName));
    QPixmap pixmap(fullPath);
    if (!pixmap.isNull()) {
        if (pixmap.size() != QSize(TileSize, TileSize)) {
            // FastTransformation keeps pixel-art crisp and prevents blurry/soft tiles.
            pixmap = pixmap.scaled(TileSize, TileSize, Qt::IgnoreAspectRatio, Qt::FastTransformation);
        }
        m_pixmaps.insert(id, pixmap);
        QVector<QPixmap> variants;
        variants << pixmap
                 << pixmap.transformed(QTransform().scale(-1, 1), Qt::FastTransformation)
                 << pixmap.transformed(QTransform().scale(1, -1), Qt::FastTransformation)
                 << pixmap.transformed(QTransform().scale(-1, -1), Qt::FastTransformation);
        m_tileVariants.insert(id, variants);
        qDebug() << "Tile loaded from PNG:" << "id=" << id << "name=" << m_tileNames.value(id) << "file=" << fullPath;
    } else {
        qWarning() << "Tile PNG missing. Using fallback rectangle:" << "id=" << id << "name=" << m_tileNames.value(id) << "file=" << fullPath;
    }
}

QColor TileMap::fallbackColorFor(int tileId) const
{
    return m_fallbackColors.value(tileId, QColor(255, 0, 255));
}

void TileMap::drawOneTile(QPainter &painter, int tileId, const QRect &targetRect,
                          int tileX, int tileY) const
{
    if (m_pixmaps.contains(tileId)) {
        const bool organicTerrain = tileId == GrassTile || tileId == FlowerGrassTile
                                    || tileId == MountainPathTile || tileId == DarkGroundTile
                                    || tileId == CaveFloorTile || tileId == SnowTile
                                    || tileId == IceTile;
        const QVector<QPixmap> variants = m_tileVariants.value(tileId);
        if (organicTerrain && variants.size() >= 4) {
            const quint32 hash = static_cast<quint32>(tileX) * 73856093u
                                 ^ static_cast<quint32>(tileY) * 19349663u;
            painter.drawPixmap(targetRect, variants.at(static_cast<int>(hash & 3u)));
        } else {
            painter.drawPixmap(targetRect, m_pixmaps.value(tileId));
        }
        return;
    }

    painter.fillRect(targetRect, fallbackColorFor(tileId));
    if (tileId == NatureTile) {
        painter.setBrush(QColor(20, 80, 30));
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(targetRect.adjusted(5, 3, -5, -8));
        painter.fillRect(targetRect.center().x() - 3, targetRect.center().y(), 6, 13, QColor(95, 55, 25));
    } else if (tileId == ExitTile) {
        painter.setPen(QPen(Qt::white, 2));
        painter.drawText(targetRect, Qt::AlignCenter, QStringLiteral("⇧"));
    }
}

void TileMap::drawFlowers(QPainter &painter, const QRect &targetRect, int tileX, int tileY) const
{
    painter.setPen(Qt::NoPen);
    const int ox = (tileX * 13 + tileY * 7) % 18 + 6;
    const int oy = (tileX * 5 + tileY * 19) % 18 + 7;
    painter.setBrush(QColor(255, 210, 60));
    painter.drawEllipse(QPoint(targetRect.left() + ox, targetRect.top() + oy), 2, 2);
    painter.setBrush(QColor(230, 95, 150));
    painter.drawEllipse(QPoint(targetRect.left() + ox + 4, targetRect.top() + oy + 2), 2, 2);
}
