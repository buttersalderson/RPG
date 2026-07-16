/*
    GameState.h
    Holds all long-term progress for Gauley Ko Byatha.
    It also implements "The World Remembers" JSON save/load system.
*/

#ifndef GAMESTATE_H
#define GAMESTATE_H

#include <QMap>
#include <QSet>
#include <QString>
#include <QStringList>

class GameState
{
public:
    GameState();

    void resetForNewGame();
    bool loadWorldMemory(const QString &folderPath);
    bool saveWorldMemory(const QString &folderPath) const;

    QString playerName() const;
    void setPlayerName(const QString &name);
    int avatarIndex() const;
    int skinToneIndex() const;
    int outfitColorIndex() const;
    int hairStyleIndex() const;
    void setCharacterAppearance(int avatarIndex, int skinToneIndex, int outfitColorIndex, int hairStyleIndex);

    int karma() const;
    void addKarma(int amount);
    void setKarma(int value);

    int worldDarkness() const;
    void addWorldDarkness(int amount);
    void setWorldDarkness(int value);

    bool npcsRemember() const;
    void setNpcsRemember(bool remember);

    int playerHp() const;
    int playerStrength() const;
    void addPlayerStrength(int amount);
    void setPlayerStrength(int value);
    int playerMaxHp() const;
    void setPlayerHp(int value);
    void setPlayerMaxHp(int value);
    void healPlayer(int amount);
    void damagePlayer(int amount);
    bool isPlayerDefeated() const;

    int spiritFragments() const;
    void addSpiritFragments(int amount);
    bool spendSpiritFragments(int amount);
    int upgradeRank(const QString &path) const;
    bool purchaseUpgrade(const QString &path);
    int upgradeCost(const QString &path) const;
    int damageReductionPercent() const;
    int fightPowerBonus() const;
    int actPowerBonus() const;
    bool hasUtility(const QString &utilityId) const;
    QStringList unlockedUtilities() const;

    QStringList inventory() const;
    bool hasItem(const QString &itemName) const;
    void addItem(const QString &itemName);
    bool removeItem(const QString &itemName);
    QString removeRandomItem();

    void markVisited(const QString &areaName);
    bool hasVisited(const QString &areaName) const;
    QStringList visitedAreas() const;

    int bossNumber() const;
    void setBossNumber(int value);
    void advanceBossNumber();
    int currentAreaNumber() const;
    QString currentAreaName() const;
    QString currentScriptedBossId() const;
    bool currentScriptedBossDefeated() const;

    int totalBossKills() const;
    int totalBossSpares() const;
    int bossKills(const QString &bossId) const;
    int bossSpares(const QString &bossId) const;
    void recordBossKill(const QString &bossId);
    void recordBossSpare(const QString &bossId);
    QMap<QString, int> allBossKills() const;
    QMap<QString, int> allBossSpares() const;
    QStringList bossKillHistory() const;
    QStringList bossSpareHistory() const;

    void recordItemCollected(const QString &itemName);
    QStringList itemsCollected() const;
    void recordNpcHelped(const QString &npcName);
    QStringList npcsHelped() const;
    bool hasCompletedSideQuest(const QString &questId) const;
    void completeSideQuest(const QString &questId);
    QStringList completedSideQuests() const;
    int sideQuestStage(const QString &questId) const;
    void setSideQuestStage(const QString &questId, int stage);
    QMap<QString, int> allSideQuestStages() const;
    QString equippedRelic() const;
    void setEquippedRelic(const QString &itemName);
    void collectFolklorePage(const QString &pageId);
    QStringList folklorePages() const;
    void markDungeonCleared(const QString &dungeonId);
    bool hasClearedDungeon(const QString &dungeonId) const;
    QStringList clearedDungeons() const;
    void addPermanentBlessing(const QString &blessingId);
    bool hasPermanentBlessing(const QString &blessingId) const;
    QStringList permanentBlessings() const;
    int spiritRunsCompleted() const;
    void completeSpiritRun();
    QString spiritRealmModifier() const;
    QString endingType() const;
    void setEndingType(const QString &ending);
    int newGamePlusCycle() const;
    void beginNewGamePlus();
    void recordDisasterSurvived(const QString &disasterName);
    QStringList disastersSurvived() const;
    int lastDisasterBoss() const;
    void setLastDisasterBoss(int bossNumber);

    QString activeDisasterName() const;
    void setActiveDisasterName(const QString &name);
    QString lastLoreMessage() const;
    void setLastLoreMessage(const QString &message);

private:
    QString m_playerName;
    int m_avatarIndex;
    int m_skinToneIndex;
    int m_outfitColorIndex;
    int m_hairStyleIndex;

    int m_karma;
    int m_worldDarkness;
    bool m_npcsRemember;
    int m_playerHp;
    int m_playerMaxHp;
    int m_playerStrength;
    int m_bossNumber;
    int m_spiritFragments;
    QMap<QString, int> m_upgradeRanks;

    QStringList m_inventory;
    QSet<QString> m_visitedAreas;
    QMap<QString, int> m_bossKills;
    QMap<QString, int> m_bossSpares;
    QStringList m_bossKillHistory;
    QStringList m_bossSpareHistory;
    QStringList m_itemsCollected;
    QSet<QString> m_npcsHelped;
    QSet<QString> m_completedSideQuests;
    QMap<QString, int> m_sideQuestStages;
    QString m_equippedRelic;
    QSet<QString> m_folklorePages;
    QSet<QString> m_clearedDungeons;
    QSet<QString> m_permanentBlessings;
    int m_spiritRunsCompleted;
    QString m_endingType;
    int m_newGamePlusCycle;
    QStringList m_disastersSurvived;
    int m_lastDisasterBoss;
    QString m_activeDisasterName;
    QString m_lastLoreMessage;

    QString saveFilePath(const QString &folderPath) const;
    QStringList sortedSetValues(const QSet<QString> &set) const;
};

#endif // GAMESTATE_H
