/*
    ProceduralMap.cpp
    Creates weighted random maps: 80% floor, 15% wall, 5% water.
    A carved path always connects spawn to exit.
*/

#include "ProceduralMap.h"
#include "TileMap.h"

#include <QRandomGenerator>
#include <QtGlobal>
#include <random>

ProceduralMap::ProceduralMap() = default;

QVector<QVector<int>> ProceduralMap::generate(int bossNumber, int width, int height) const
{
    width = qMax(width, 25);
    height = qMax(height, 18);

    QVector<QVector<int>> tiles(height, QVector<int>(width, TileMap::TempleFloorTile));
    std::mt19937 rng(static_cast<unsigned int>(bossNumber * 1337 + 42));
    std::uniform_int_distribution<int> roll(0, 99);

    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            if (x == 0 || y == 0 || x == width - 1 || y == height - 1) {
                tiles[y][x] = TileMap::WallTile;
                continue;
            }
            const int r = roll(rng);
            if (r < 80) {
                tiles[y][x] = TileMap::TempleFloorTile;
            } else if (r < 95) {
                tiles[y][x] = TileMap::WallTile;
            } else {
                tiles[y][x] = TileMap::WaterTile;
            }
        }
    }

    carveGuaranteedPath(tiles, bossNumber);
    return tiles;
}

void ProceduralMap::carveGuaranteedPath(QVector<QVector<int>> &tiles, int seed) const
{
    if (tiles.isEmpty() || tiles.first().isEmpty()) {
        return;
    }

    const int height = static_cast<int>(tiles.size());
    const int width = static_cast<int>(tiles.first().size());
    int x = 2;
    int y = height / 2;
    const int exitX = width - 3;
    const int exitY = height / 2;

    std::mt19937 rng(static_cast<unsigned int>(seed * 291 + 99));
    std::uniform_int_distribution<int> stepRoll(0, 99);

    while (x != exitX || y != exitY) {
        for (int yy = y - 1; yy <= y + 1; ++yy) {
            for (int xx = x - 1; xx <= x + 1; ++xx) {
                if (xx > 0 && yy > 0 && xx < width - 1 && yy < height - 1) {
                    tiles[yy][xx] = TileMap::DirtTile;
                }
            }
        }

        const int r = stepRoll(rng);
        if (x < exitX && r < 70) {
            ++x;
        } else if (y < exitY) {
            ++y;
        } else if (y > exitY) {
            --y;
        } else if (x < exitX) {
            ++x;
        }

        y = qBound(2, y, height - 3);
        x = qBound(2, x, width - 3);
    }

    tiles[height / 2][2] = TileMap::DirtTile;
    tiles[exitY][exitX] = TileMap::ExitTile;
}
