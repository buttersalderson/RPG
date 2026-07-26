#ifndef CHARACTERAPPEARANCE_H
#define CHARACTERAPPEARANCE_H

#include <QPixmap>
#include <QString>

QString characterSpriteFile(int avatarIndex);
QString characterOutfitSpriteFile(int avatarIndex, int outfitIndex);
QPixmap loadCharacterAppearance(const QString &assetsRootPath,
                                int avatarIndex,
                                int skinToneIndex,
                                int outfitIndex,
                                int hairShadeIndex);

#endif // CHARACTERAPPEARANCE_H
