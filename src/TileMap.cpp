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
        {HighGroundTile, QStringLiteral("high ground")},
        {SafeZoneTile, QStringLiteral("safe zone")},
        {ShelterTile, QStringLiteral("shelter")},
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
    m_fallbackColors.insert(HighGroundTile, QColor(235, 200, 55));
    m_fallbackColors.insert(SafeZoneTile, QColor(80, 220, 100));
    m_fallbackColors.insert(ShelterTile, QColor(225, 225, 255));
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
    loadTile(HighGroundTile, QStringLiteral("high_ground.png"), assetsRootPath);
    loadTile(SafeZoneTile, QStringLiteral("safe_zone.png"), assetsRootPath);
    loadTile(ShelterTile, QStringLiteral("shelter.png"), assetsRootPath);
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

    // Lower foothill hamlet and upper snow shelf are distinct terrain zones.
    for (int y = 10; y < mapHeight() - 1; ++y) {
        for (int x = 1; x <= 20; ++x) {
            setTileAt(x, y, ((x + y) % 7 == 0) ? FlowerGrassTile : GrassTile);
        }
    }
    for (int y = 1; y <= 10; ++y) {
        for (int x = 24; x < mapWidth() - 1; ++x) {
            setTileAt(x, y, ((x + y) % 5 == 0) ? IceTile : SnowTile);
        }
    }
    for (int y = 14; y <= 22; ++y) {
        for (int x = 29; x <= 35; ++x) {
            setTileAt(x, y, (x >= 32) ? CaveFloorTile : DarkGroundTile);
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
            const int groveX = x / 3;
            const int groveY = y / 3;
            const int groveNoise = (groveX * 17 + groveY * 31 + groveX * groveY * 7) % 11;
            setTileAt(x, y, groveNoise < 6 ? DarkGroundTile : GrassTile);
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
            if ((x * 3 + y * 5) % 13 < 3) setTileAt(x, y, IceTile);
            if (x > 27 && y > 16) setTileAt(x, y, CaveFloorTile);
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
    for (int x = 30; x <= 34; ++x) {
        for (int yy = 9; yy <= 14; ++yy) {
            setTileAt(x, yy, IceTile);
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
    m_temporaryDisasterOriginalTiles.clear();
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
            drawOneTile(imagePainter, id, targetRect);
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
    case HighGroundTile:
    case SafeZoneTile:
    case ShelterTile:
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

void TileMap::clearTemporaryDisasterTiles()
{
    for (auto it = m_temporaryDisasterOriginalTiles.constBegin();
         it != m_temporaryDisasterOriginalTiles.constEnd(); ++it) {
        const QPoint tile = it.key();
        if (tile.x() >= 0 && tile.x() < mapWidth() && tile.y() >= 0 && tile.y() < mapHeight()) {
            m_tiles[tile.y()][tile.x()] = it.value();
        }
    }
    m_temporaryDisasterOriginalTiles.clear();
}

void TileMap::rememberTemporaryTile(const QPoint &tile)
{
    if (tile.x() < 0 || tile.x() >= mapWidth() || tile.y() < 0 || tile.y() >= mapHeight()) return;
    if (!m_temporaryDisasterOriginalTiles.contains(tile)) {
        m_temporaryDisasterOriginalTiles.insert(tile, tileAt(tile.x(), tile.y()));
    }
}

void TileMap::markSafeZone(const QPoint &tile)
{
    rememberTemporaryTile(tile);
    setTileAt(tile.x(), tile.y(), SafeZoneTile);
}
void TileMap::markHighGrounds(const QVector<QPoint> &tiles)
{
    for (const QPoint &tile : tiles) {
        rememberTemporaryTile(tile);
        setTileAt(tile.x(), tile.y(), HighGroundTile);
    }
}
void TileMap::markShelter(const QPoint &tile)
{
    rememberTemporaryTile(tile);
    setTileAt(tile.x(), tile.y(), ShelterTile);
}

void TileMap::expandWaterOnce(const QRectF &protectedWorldRect)
{
    QVector<QPoint> additions;
    const QVector<QPoint> waters = waterTiles();
    const QVector<QPoint> dirs{QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1)};
    for (const QPoint &water : waters) {
        for (const QPoint &dir : dirs) {
            const QPoint next = water + dir;
            const int id = tileAt(next.x(), next.y());
            const QRectF tileRect(next.x() * TileSize, next.y() * TileSize,
                                  TileSize, TileSize);
            // Never flood the tiles currently occupied by the player's feet.
            // Turning the ground under them into a blocked water tile made
            // every attempted step collide, permanently trapping the player.
            if (!protectedWorldRect.isEmpty() && tileRect.intersects(protectedWorldRect)) continue;
            if (id == GrassTile || id == DirtTile || id == TempleFloorTile || id == FlowerGrassTile || id == SnowTile) {
                additions << next;
            }
        }
    }
    for (const QPoint &tile : additions) {
        rememberTemporaryTile(tile);
        setTileAt(tile.x(), tile.y(), WaterTile);
    }
}

QVector<QPoint> TileMap::waterTiles() const
{
    QVector<QPoint> waters;
    for (int y = 0; y < mapHeight(); ++y) {
        for (int x = 0; x < mapWidth(); ++x) {
            if (tileAt(x, y) == WaterTile) {
                waters << QPoint(x, y);
            }
        }
    }
    return waters;
}

void TileMap::resizeAndFill(int width, int height, int tileId)
{
    m_tiles = QVector<QVector<int>>(qMax(1, height), QVector<int>(qMax(1, width), tileId));
    m_decorationCollisionTiles.clear();
    m_structuralDecorationCollisionTiles.clear();
    m_temporaryDisasterOriginalTiles.clear();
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
        qDebug() << "Tile loaded from PNG:" << "id=" << id << "name=" << m_tileNames.value(id) << "file=" << fullPath;
    } else {
        qWarning() << "Tile PNG missing. Using fallback rectangle:" << "id=" << id << "name=" << m_tileNames.value(id) << "file=" << fullPath;
    }
}

QColor TileMap::fallbackColorFor(int tileId) const
{
    return m_fallbackColors.value(tileId, QColor(255, 0, 255));
}

void TileMap::drawOneTile(QPainter &painter, int tileId, const QRect &targetRect) const
{
    if (m_pixmaps.contains(tileId)) {
        painter.drawPixmap(targetRect, m_pixmaps.value(tileId));
        return;
    }

    painter.fillRect(targetRect, fallbackColorFor(tileId));
    if (tileId == NatureTile) {
        painter.setBrush(QColor(20, 80, 30));
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(targetRect.adjusted(5, 3, -5, -8));
        painter.fillRect(targetRect.center().x() - 3, targetRect.center().y(), 6, 13, QColor(95, 55, 25));
    } else if (tileId == SafeZoneTile) {
        painter.setPen(QPen(Qt::white, 2));
        painter.drawEllipse(targetRect.adjusted(4, 4, -4, -4));
    } else if (tileId == HighGroundTile) {
        painter.setPen(QPen(QColor(120, 80, 10), 2));
        painter.drawLine(targetRect.left() + 5, targetRect.bottom() - 6, targetRect.center().x(), targetRect.top() + 5);
        painter.drawLine(targetRect.center().x(), targetRect.top() + 5, targetRect.right() - 5, targetRect.bottom() - 6);
    } else if (tileId == ShelterTile) {
        painter.setPen(QPen(QColor(80, 80, 120), 2));
        painter.drawRect(targetRect.adjusted(6, 10, -6, -4));
        painter.drawLine(targetRect.left() + 4, targetRect.top() + 12, targetRect.center().x(), targetRect.top() + 3);
        painter.drawLine(targetRect.center().x(), targetRect.top() + 3, targetRect.right() - 4, targetRect.top() + 12);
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
