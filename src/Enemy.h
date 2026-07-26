/*
    Enemy.h
    Defines battle enemies and their visual identity.
*/

#ifndef ENEMY_H
#define ENEMY_H

#include <QPixmap>
#include <QColor>
#include <QString>
#include <QStringList>
#include <QVector>

class GameState;

class Enemy
{
public:
    Enemy();

    void loadForBattle(const QString &assetsRootPath, const GameState &state, bool scriptedBossBattle,
                       bool dungeonMinibossBattle = false);

    QString id() const;
    QString name() const;
    int hp() const;
    int maxHp() const;
    int damage() const;
    int defense() const;
    QString rankName() const;
    QString encounterLine() const;
    QString approachLine() const;
    double projectileSpeed() const;
    int tired() const;
    int tiredMax() const;
    QStringList actOptions() const;
    int patternForTurn(int turnNumber, int phase, int segment = 0) const;
    QColor accentColor() const;
    QString portraitFile() const;
    int visualVariant() const;
    QPixmap sprite() const;
    QPixmap hitSprite() const;
    QPixmap sadSprite() const;
    QPixmap angrySprite() const;
    QPixmap hurtSprite() const;

    bool isDefeated() const;
    bool canSpare() const;
    int phaseForCurrentHealth() const;
    QString killDialog() const;
    QString spareDialog() const;
    QString displayValue(int value) const;

    int receiveFightDamage(double timing01, int playerStrength, QString *message);
    QString performAct(int optionIndex, int resolveBonus = 0);
    QString useItem(const QString &itemName, GameState &state);
    void setPacified();

private:
    QString m_id;
    QString m_name;
    int m_hp;
    int m_maxHp;
    int m_damage;
    int m_defense;
    int m_phaseCount;
    double m_projectileSpeed;
    int m_tired;
    int m_tiredMax;
    int m_marigoldOffers;
    QStringList m_actOptions;
    QStringList m_actResponses;
    QVector<int> m_actTiredness;
    QVector<int> m_attackPatterns;
    QString m_killDialog;
    QString m_spareDialog;
    QColor m_accentColor;
    QString m_portraitFile;
    QString m_rankName;
    QString m_encounterLine;
    QString m_approachLine;
    int m_visualVariant;
    QPixmap m_sprite;
    QPixmap m_hitSprite;
    QPixmap m_sadSprite;
    QPixmap m_angrySprite;
    QPixmap m_hurtSprite;
};

#endif // ENEMY_H
