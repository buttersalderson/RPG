/*
    BossCatalog.h
    Shared identity, presentation, and attack-deck data for every scripted boss.
*/

#ifndef BOSSCATALOG_H
#define BOSSCATALOG_H

#include <QColor>
#include <QString>
#include <QStringList>
#include <QVector>

struct BossDefinition
{
    QString idPrefix;
    QString displayName;
    QString mapSpriteFile;
    QString battleSpriteFile;
    QString hitSpriteFile;
    QString portraitFile;
    QString encounterLine;
    QString approachLine;
    QString killDialog;
    QString spareDialog;
    QStringList actOptions;
    QStringList actResponses;
    QVector<int> actTiredness;
    QVector<int> attackPatterns;
    QColor accentColor;
    double hpScale;
    double damageScale;
    double speedBonus;
    int tiredMax;
    int visualVariant;

    QString scriptedId(int bossNumber) const;
};

BossDefinition bossDefinitionForNumber(int bossNumber);
QStringList bossPreludeForNumber(int bossNumber);
QStringList bossEpilogueForNumber(int bossNumber, bool spared);

#endif // BOSSCATALOG_H
