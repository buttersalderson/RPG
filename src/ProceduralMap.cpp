/*
    ProceduralMap.cpp
    Creates repeatable Spirit Realm maps from layered terrain fields and
    clustered rifts. A broad, winding echo road always connects spawn to exit.
*/

#include "ProceduralMap.h"
#include "TileMap.h"

#include <QPoint>
#include <QtGlobal>
#include <QtMath>
#include <random>

ProceduralMap::ProceduralMap() = default;

QVector<QVector<int>> ProceduralMap::generate(int bossNumber, int width, int height) const
{
    width = qMax(width, 25);
    height = qMax(height, 18);

    QVector<QVector<int>> tiles(height, QVector<int>(width, TileMap::DarkGroundTile));
    std::mt19937 rng(static_cast<unsigned int>(bossNumber * 1337 + 42));

    // Coherent wave fields replace the old single-tile brown noise. These
    // surfaces are all walkable, so exploration stays open between landmarks.
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (x == 0 || y == 0 || x == width - 1 || y == height - 1) {
                tiles[y][x] = TileMap::CliffTile;
                continue;
            }
            const double phase = qSin((x + bossNumber % 9) * 0.34)
                                 + qCos((y - bossNumber % 7) * 0.47)
                                 + qSin((x + y) * 0.19);
            const double edgeNoise =
                (((x * 41 + y * 67 + bossNumber * 13 + x * y * 3) % 101) - 50) / 260.0;
            if (phase + edgeNoise > 1.05) tiles[y][x] = TileMap::IceTile;
            else if (phase + edgeNoise > 0.20) tiles[y][x] = TileMap::CaveFloorTile;
            else tiles[y][x] = TileMap::DarkGroundTile;
        }
    }

    // Compact cliff islands and water rifts create readable, seed-dependent
    // landmarks instead of a checkerboard of isolated obstacles.
    std::uniform_int_distribution<int> centerX(4, width - 5);
    std::uniform_int_distribution<int> centerY(3, height - 4);
    std::uniform_int_distribution<int> radiusX(1, 3);
    std::uniform_int_distribution<int> radiusY(1, 2);
    const int clusterCount = qMax(10, (width * height) / 75);
    for (int cluster = 0; cluster < clusterCount; ++cluster) {
        const int cx = centerX(rng);
        const int cy = centerY(rng);
        const int rx = radiusX(rng);
        const int ry = radiusY(rng);
        const int terrain = cluster % 3 == 0 ? TileMap::WaterTile : TileMap::CliffTile;
        for (int y = cy - ry; y <= cy + ry; ++y) {
            for (int x = cx - rx; x <= cx + rx; ++x) {
                const double nx = (x - cx) / static_cast<double>(rx);
                const double ny = (y - cy) / static_cast<double>(ry);
                const double distance = nx * nx + ny * ny;
                if (distance <= 1.0) {
                    tiles[y][x] = terrain;
                } else if (distance <= 1.48) {
                    // A narrow rubble/frost fringe softens rift borders without
                    // adding another tile type or changing collision rules.
                    tiles[y][x] = terrain == TileMap::WaterTile
                        ? TileMap::CaveFloorTile : TileMap::DarkGroundTile;
                }
            }
        }
    }

    carveGuaranteedPath(tiles, bossNumber);
    return tiles;
}

void ProceduralMap::carveGuaranteedPath(QVector<QVector<int>> &tiles, int seed) const
{
    if (tiles.isEmpty() || tiles.first().isEmpty()) return;

    const int height = static_cast<int>(tiles.size());
    const int width = static_cast<int>(tiles.first().size());
    const int middleY = height / 2;
    const int exitX = width - 3;
    const int exitY = middleY;
    int x = 2;
    int y = middleY;

    std::mt19937 rng(static_cast<unsigned int>(seed * 291 + 99));
    std::uniform_int_distribution<int> verticalOffset(-qMax(3, height / 4),
                                                      qMax(3, height / 4));
    std::uniform_int_distribution<int> chooseAxis(0, 99);

    QVector<QPoint> waypoints;
    waypoints << QPoint(2, middleY);
    for (int step = 1; step <= 4; ++step) {
        const int waypointX = 2 + (exitX - 2) * step / 5;
        const int waypointY = qBound(3, middleY + verticalOffset(rng), height - 4);
        waypoints << QPoint(waypointX, waypointY);
    }
    waypoints << QPoint(exitX, exitY);

    const auto carveRoadAt = [&tiles, width, height](int roadX, int roadY) {
        for (int yy = roadY - 1; yy <= roadY + 1; ++yy) {
            for (int xx = roadX - 1; xx <= roadX + 1; ++xx) {
                if (xx > 0 && yy > 0 && xx < width - 1 && yy < height - 1) {
                    tiles[yy][xx] = TileMap::StonePathTile;
                }
            }
        }
    };

    carveRoadAt(x, y);
    for (int waypointIndex = 1; waypointIndex < waypoints.size(); ++waypointIndex) {
        const QPoint goal = waypoints.at(waypointIndex);
        while (x != goal.x() || y != goal.y()) {
            const bool moveHorizontally = x != goal.x()
                                          && (y == goal.y() || chooseAxis(rng) < 62);
            if (moveHorizontally) x += goal.x() > x ? 1 : -1;
            else if (y != goal.y()) y += goal.y() > y ? 1 : -1;
            carveRoadAt(x, y);
        }
    }

    // All possible Echo Rift sanctum positions share a ceremonial causeway.
    for (int causewayX = 17; causewayX <= width - 5; ++causewayX) {
        for (int yy = middleY - 1; yy <= middleY + 1; ++yy) {
            tiles[yy][causewayX] = TileMap::StonePathTile;
        }
    }

    // The entrance and treasure get a small safe plaza.
    for (int yy = middleY - 2; yy <= middleY + 2; ++yy) {
        for (int xx = 1; xx <= 5; ++xx) tiles[yy][xx] = TileMap::StonePathTile;
    }

    tiles[middleY][2] = TileMap::StonePathTile;
    tiles[exitY][exitX] = TileMap::ExitTile;
}
