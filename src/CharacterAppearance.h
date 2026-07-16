#ifndef CHARACTERAPPEARANCE_H
#define CHARACTERAPPEARANCE_H

#include <QPixmap>
#include <QString>

QString characterSpriteFile(int avatarIndex);
QPixmap loadCharacterAppearance(const QString &assetsRootPath,
                                int avatarIndex,
                                int skinToneIndex,
                                int outfitColorIndex,
                                int hairShadeIndex);

#endif // CHARACTERAPPEARANCE_H
