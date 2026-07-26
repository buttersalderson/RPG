#include "TileMap.h"

#include <QDir>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QPointF>
#include <QString>
#include <QVector>

namespace
{
struct RegionOverview
{
    int area;
    int boss;
    QString title;
    QString fileName;
};

void drawMarker(QPainter &painter, const QPoint &tile, const QColor &color,
                const QString &label, const QString &fontFamily)
{
    const QPoint center(tile.x() * TileMap::TileSize + TileMap::TileSize / 2,
                        tile.y() * TileMap::TileSize + TileMap::TileSize / 2);
    painter.setBrush(QColor(color.red(), color.green(), color.blue(), 72));
    painter.setPen(QPen(color, 5));
    painter.drawEllipse(center, 18, 18);
    painter.setPen(QPen(Qt::black, 5));
    painter.setFont(QFont(fontFamily, 12, QFont::Bold));
    painter.drawText(QRect(center.x() - 54, center.y() - 42, 108, 22),
                     Qt::AlignCenter, label);
    painter.setPen(color);
    painter.drawText(QRect(center.x() - 54, center.y() - 42, 108, 22),
                     Qt::AlignCenter, label);
}
}

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    if (argc < 3) return 2;

    const QString assetsRoot = QString::fromLocal8Bit(argv[1]);
    const QString outputRoot = QString::fromLocal8Bit(argv[2]);
    if (!QDir().mkpath(outputRoot)) return 3;
    const int fontId = QFontDatabase::addApplicationFont(
        QDir(assetsRoot).filePath(QStringLiteral("fonts/Cinzel-Variable.ttf")));
    const QString fontFamily = fontId >= 0
        ? QFontDatabase::applicationFontFamilies(fontId).value(0, QStringLiteral("Cinzel"))
        : QStringLiteral("Cinzel");

    const QVector<RegionOverview> regions{
        {1, 1, QStringLiteral("REGION 1 — VILLAGE HEARTLAND"),
         QStringLiteral("01_village_heartland_structure.png")},
        {2, 4, QStringLiteral("REGION 2 — MUSTANG FOOTHILLS"),
         QStringLiteral("02_mustang_foothills_structure.png")},
        {3, 7, QStringLiteral("REGION 3 — SHADOW FOREST PASS"),
         QStringLiteral("03_shadow_forest_pass_structure.png")},
        {4, 10, QStringLiteral("REGION 4 — FROZEN SHRINE OF KIRI"),
         QStringLiteral("04_frozen_shrine_structure.png")},
        {5, 13, QStringLiteral("REGION 5 — SPIRIT REALM / ECHO ROUTE"),
         QStringLiteral("05_spirit_realm_structure.png")}
    };

    TileMap map;
    map.loadDefaultTiles(assetsRoot);
    for (const RegionOverview &region : regions) {
        map.setAreaMap(region.area, region.boss);

        QImage world(map.worldPixelSize(), QImage::Format_ARGB32_Premultiplied);
        world.fill(Qt::black);
        QPainter worldPainter(&world);
        worldPainter.setRenderHint(QPainter::Antialiasing, false);
        worldPainter.setRenderHint(QPainter::SmoothPixmapTransform, false);
        map.draw(worldPainter, QPointF(), map.worldPixelSize());
        worldPainter.setRenderHint(QPainter::Antialiasing, true);
        drawMarker(worldPainter, map.spawnTile(), QColor(95, 235, 135),
                   QStringLiteral("START"), fontFamily);
        drawMarker(worldPainter, map.exitTile(), QColor(255, 205, 75),
                   QStringLiteral("EXIT"), fontFamily);
        worldPainter.end();

        QImage canvas(1000, 720, QImage::Format_ARGB32_Premultiplied);
        canvas.fill(QColor(8, 10, 16));
        QPainter painter(&canvas);
        painter.setRenderHint(QPainter::Antialiasing, true);
        painter.setPen(QColor(238, 216, 157));
        painter.setFont(QFont(fontFamily, 19, QFont::Bold));
        painter.drawText(QRect(30, 18, 940, 38), Qt::AlignCenter, region.title);

        const QRect available(28, 67, 944, 604);
        QSize fitted = world.size();
        fitted.scale(available.size(), Qt::KeepAspectRatio);
        const QRect target(available.center().x() - fitted.width() / 2,
                           available.center().y() - fitted.height() / 2,
                           fitted.width(), fitted.height());
        painter.setPen(QPen(QColor(185, 151, 88), 3));
        painter.drawRect(target.adjusted(-2, -2, 2, 2));
        painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
        painter.drawImage(target, world);
        painter.end();

        if (!canvas.save(QDir(outputRoot).filePath(region.fileName))) return 4;
    }
    return 0;
}
