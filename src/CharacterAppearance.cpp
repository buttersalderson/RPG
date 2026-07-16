#include "CharacterAppearance.h"

#include <QColor>
#include <QDir>
#include <QImage>
#include <QVector>
#include <QtGlobal>

namespace
{
QColor skinColor(int index)
{
    static const QVector<QColor> colors{
        QColor(218, 154, 96), QColor(184, 116, 69),
        QColor(139, 82, 49), QColor(235, 187, 139)
    };
    return colors.at(qBound(0, index, colors.size() - 1));
}

QColor outfitColor(int index)
{
    static const QVector<QColor> colors{
        QColor(226, 154, 43), QColor(45, 132, 78),
        QColor(55, 111, 183), QColor(185, 48, 57)
    };
    return colors.at(qBound(0, index, colors.size() - 1));
}

QColor hairColor(int index)
{
    static const QVector<QColor> colors{
        QColor(42, 27, 20), QColor(23, 22, 24),
        QColor(70, 42, 25), QColor(89, 55, 30)
    };
    return colors.at(qBound(0, index, colors.size() - 1));
}

QRgb shadedTint(QRgb source, const QColor &target, double strength)
{
    const int sourceLuma = qGray(source);
    const int targetLuma = qMax(1, qGray(target.rgb()));
    const int tintedRed = qBound(0, target.red() * sourceLuma / targetLuma, 255);
    const int tintedGreen = qBound(0, target.green() * sourceLuma / targetLuma, 255);
    const int tintedBlue = qBound(0, target.blue() * sourceLuma / targetLuma, 255);
    const int red = qRound(qRed(source) * (1.0 - strength) + tintedRed * strength);
    const int green = qRound(qGreen(source) * (1.0 - strength) + tintedGreen * strength);
    const int blue = qRound(qBlue(source) * (1.0 - strength) + tintedBlue * strength);
    return qRgba(red, green, blue, qAlpha(source));
}
}

QString characterSpriteFile(int avatarIndex)
{
    return avatarIndex == 1 ? QStringLiteral("characters/player_female.png")
                            : QStringLiteral("characters/player_male.png");
}

QPixmap loadCharacterAppearance(const QString &assetsRootPath,
                                int avatarIndex,
                                int skinToneIndex,
                                int outfitColorIndex,
                                int hairShadeIndex)
{
    const QString path = QDir(assetsRootPath).filePath(characterSpriteFile(avatarIndex));
    QImage image(path);
    if (image.isNull()) {
        return QPixmap();
    }

    image = image.convertToFormat(QImage::Format_ARGB32);
    const QColor skin = skinColor(skinToneIndex);
    const QColor outfit = outfitColor(outfitColorIndex);
    const QColor hair = hairColor(hairShadeIndex);

    for (int y = 0; y < image.height(); ++y) {
        QRgb *line = reinterpret_cast<QRgb *>(image.scanLine(y));
        const bool upperFrame = (y % 256) < 142;
        for (int x = 0; x < image.width(); ++x) {
            const QRgb pixel = line[x];
            if (qAlpha(pixel) == 0) continue;

            const int red = qRed(pixel);
            const int green = qGreen(pixel);
            const int blue = qBlue(pixel);
            const int high = qMax(red, qMax(green, blue));
            const int low = qMin(red, qMin(green, blue));

            const bool skinPixel = red >= 105 && green >= 52 && red - green >= 18 &&
                                   green - blue >= 7 && green * 100 >= red * 42;
            const bool redAccent = red >= 80 && red > green * 5 / 4 && red > blue * 6 / 5 &&
                                   !skinPixel;
            const bool hairPixel = upperFrame && high >= 24 && high <= 112 &&
                                   high - low <= 55 && red >= blue;

            if (skinPixel) {
                line[x] = shadedTint(pixel, skin, 0.58);
            } else if (redAccent) {
                line[x] = shadedTint(pixel, outfit, 0.82);
            } else if (hairPixel) {
                line[x] = shadedTint(pixel, hair, 0.34);
            }
        }
    }
    return QPixmap::fromImage(image);
}
