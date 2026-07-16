/*
    ProceduralMap.h
    Generates repeatable Spirit Realm maps for Area 5+ using boss number as seed.
*/

#ifndef PROCEDURALMAP_H
#define PROCEDURALMAP_H

#include <QVector>

class ProceduralMap
{
public:
    ProceduralMap();
    QVector<QVector<int>> generate(int bossNumber, int width, int height) const;

private:
    void carveGuaranteedPath(QVector<QVector<int>> &tiles, int seed) const;
};

#endif // PROCEDURALMAP_H
