/*
    GameState.cpp
    Implements gameplay progress, karma, inventory, boss history,
    and The World Remembers JSON save file.
*/

#include "GameState.h"
#include "BossCatalog.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QtGlobal>

namespace
{
constexpr int MaxKarmaMagnitude = 1000000000;
constexpr int MaxPlayerHp = 1000000;
constexpr int MaxPlayerStrength = 10000;
constexpr int MaxSpiritFragments = 1000000000;
constexpr int MaxBossNumber = 100000;
constexpr int MaxSpiritRuns = 100000;
constexpr int MaxNewGamePlusCycles = 50;

int saturatedAdd(int value, int amount, int minimum, int maximum)
{
    const qint64 sum = static_cast<qint64>(value) + static_cast<qint64>(amount);
    return static_cast<int>(qBound(static_cast<qint64>(minimum), sum,
                                   static_cast<qint64>(maximum)));
}

QJsonArray stringListToJson(const QStringList &values)
{
    QJsonArray array;
    for (const QString &value : values) {
        array.append(value);
    }
    return array;
}

QStringList jsonToStringList(const QJsonArray &array)
{
    QStringList values;
    for (const QJsonValue &value : array) {
        values << value.toString();
    }
    return values;
}

QJsonObject intMapToJson(const QMap<QString, int> &map)
{
    QJsonObject object;
    for (auto it = map.constBegin(); it != map.constEnd(); ++it) {
        object.insert(it.key(), it.value());
    }
    return object;
}

QMap<QString, int> jsonToIntMap(const QJsonObject &object)
{
    QMap<QString, int> map;
    for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
        map.insert(it.key(), it.value().toInt());
    }
    return map;
}
}

GameState::GameState()
{
    resetForNewGame();
}

void GameState::resetForNewGame()
{
    m_playerName = QStringLiteral("Asha");
    m_avatarIndex = 0;
    m_skinToneIndex = 0;
    m_outfitColorIndex = 0;
    m_hairStyleIndex = 0;

    m_karma = 0;
    m_worldDarkness = 0;
    m_npcsRemember = false;
    m_playerMaxHp = 100;
    m_playerHp = m_playerMaxHp;
    m_playerStrength = 1;
    m_bossNumber = 1;
    m_spiritFragments = 0;
    m_upgradeRanks.clear();
    m_upgradeRanks.insert(QStringLiteral("Warrior"), 0);
    m_upgradeRanks.insert(QStringLiteral("Shaman"), 0);
    m_upgradeRanks.insert(QStringLiteral("Guardian"), 0);

    m_inventory.clear();
    m_inventory << QStringLiteral("Sel Roti")
                << QStringLiteral("Sel Roti")
                << QStringLiteral("Marigold Mala");

    m_visitedAreas.clear();
    m_bossKills.clear();
    m_bossSpares.clear();
    m_bossKillHistory.clear();
    m_bossSpareHistory.clear();
    m_itemsCollected.clear();
    m_npcsHelped.clear();
    m_completedSideQuests.clear();
    m_sideQuestStages.clear();
    m_equippedRelic.clear();
    m_folklorePages.clear();
    m_clearedDungeons.clear();
    m_permanentBlessings.clear();
    m_spiritRunsCompleted = 0;
    m_endingType.clear();
    m_newGamePlusCycle = 0;
    m_disastersSurvived.clear();
    m_lastDisasterBoss = 0;
    m_activeDisasterName = QStringLiteral("None");
    m_lastLoreMessage.clear();

    markVisited(currentAreaName());
}

bool GameState::loadWorldMemory(const QString &folderPath)
{
    QFile file(saveFilePath(folderPath));
    if (!file.exists() || !file.open(QIODevice::ReadOnly)) {
        return false;
    }

    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject()) {
        return false;
    }

    const QJsonObject root = document.object();
    // A syntactically valid object is not necessarily a save. Reject empty or
    // unrelated JSON before mutating the live journey; otherwise Continue on
    // "{}" silently behaved like a new game and could later overwrite the
    // player's real progress.
    if (!root.value(QStringLiteral("boss_number")).isDouble()
        || !root.value(QStringLiteral("player_hp")).isDouble()
        || !root.value(QStringLiteral("player_max_hp")).isDouble()) {
        return false;
    }
    m_playerName = root.value(QStringLiteral("player_name")).toString(QStringLiteral("Asha")).trimmed();
    if (m_playerName.isEmpty()) {
        m_playerName = QStringLiteral("Asha");
    }
    m_avatarIndex = qBound(0, root.value(QStringLiteral("avatar_index")).toInt(0), 1);
    m_skinToneIndex = qBound(0, root.value(QStringLiteral("skin_tone_index")).toInt(0), 3);
    m_outfitColorIndex = qBound(0, root.value(QStringLiteral("outfit_color_index")).toInt(0), 3);
    m_hairStyleIndex = qBound(0, root.value(QStringLiteral("hair_style_index")).toInt(0), 3);

    m_karma = qBound(-MaxKarmaMagnitude, root.value(QStringLiteral("karma_score")).toInt(0),
                     MaxKarmaMagnitude);
    m_worldDarkness = qBound(0, root.value(QStringLiteral("world_darkness")).toInt(0),
                             MaxKarmaMagnitude);
    m_npcsRemember = root.value(QStringLiteral("npcs_remember")).toBool(false);
    m_playerMaxHp = qBound(1, root.value(QStringLiteral("player_max_hp")).toInt(100), MaxPlayerHp);
    m_playerHp = qBound(1, root.value(QStringLiteral("player_hp")).toInt(m_playerMaxHp), m_playerMaxHp);
    m_playerStrength = qBound(1, root.value(QStringLiteral("player_strength")).toInt(1), MaxPlayerStrength);
    m_bossNumber = qBound(1, root.value(QStringLiteral("boss_number")).toInt(1), MaxBossNumber);
    m_spiritFragments = qBound(0, root.value(QStringLiteral("spirit_fragments")).toInt(0), MaxSpiritFragments);
    m_upgradeRanks = jsonToIntMap(root.value(QStringLiteral("upgrade_ranks")).toObject());
    for (const QString &path : {QStringLiteral("Warrior"), QStringLiteral("Shaman"), QStringLiteral("Guardian")}) {
        m_upgradeRanks[path] = qBound(0, m_upgradeRanks.value(path, 0), 5);
    }

    m_inventory.clear();
    if (root.contains(QStringLiteral("inventory"))) {
        for (const QString &item : jsonToStringList(root.value(QStringLiteral("inventory")).toArray())) {
            QString clean = item.trimmed();
            // Save migration for the original disaster reward name, which did
            // not match the battle item's usable name.
            if (clean.compare(QStringLiteral("Mala"), Qt::CaseInsensitive) == 0) {
                clean = QStringLiteral("Marigold Mala");
            }
            if (!clean.isEmpty()) m_inventory << clean;
        }
    } else {
        // Backward compatibility for saves created before inventory existed.
        m_inventory << QStringLiteral("Sel Roti") << QStringLiteral("Marigold Mala");
    }

    const QStringList visitedAreas = jsonToStringList(root.value(QStringLiteral("areas_visited")).toArray());
    m_visitedAreas.clear();
    for (const QString &area : visitedAreas) {
        if (!area.trimmed().isEmpty()) {
            m_visitedAreas.insert(area.trimmed());
        }
    }
    m_bossKills = jsonToIntMap(root.value(QStringLiteral("boss_kills_by_id")).toObject());
    m_bossSpares = jsonToIntMap(root.value(QStringLiteral("boss_spares_by_id")).toObject());
    m_bossKillHistory = jsonToStringList(root.value(QStringLiteral("boss_kills")).toArray());
    m_bossSpareHistory = jsonToStringList(root.value(QStringLiteral("boss_spares")).toArray());
    m_itemsCollected = jsonToStringList(root.value(QStringLiteral("items_collected")).toArray());
    const QStringList helpedNpcs = jsonToStringList(root.value(QStringLiteral("npcs_helped")).toArray());
    m_npcsHelped.clear();
    for (const QString &npc : helpedNpcs) {
        if (!npc.trimmed().isEmpty()) {
            m_npcsHelped.insert(npc.trimmed());
        }
    }
    const QStringList completedSideQuests = jsonToStringList(root.value(QStringLiteral("side_quests_completed")).toArray());
    m_completedSideQuests.clear();
    for (const QString &quest : completedSideQuests) {
        if (!quest.trimmed().isEmpty()) {
            m_completedSideQuests.insert(quest.trimmed());
        }
    }
    m_sideQuestStages = jsonToIntMap(root.value(QStringLiteral("side_quest_stages")).toObject());
    for (auto it = m_sideQuestStages.begin(); it != m_sideQuestStages.end(); ++it) {
        it.value() = qBound(0, it.value(), 3);
    }
    // Early builds allowed disaster loss to remove the temple offering after
    // its one-time marker had disappeared. Repair those existing saves by
    // reopening the pickup step instead of leaving the first vow impossible
    // to finish.
    const QString templeQuestId = QStringLiteral("area1_temple_offering");
    if (m_sideQuestStages.value(templeQuestId) == 2
        && !hasItem(QStringLiteral("Recovered Temple Offering"))) {
        m_sideQuestStages[templeQuestId] = 1;
    }
    const QString savedRelic = root.value(QStringLiteral("equipped_relic")).toString().trimmed();
    m_equippedRelic = savedRelic.isEmpty() || hasItem(savedRelic) ? savedRelic : QString();
    m_folklorePages.clear();
    m_clearedDungeons.clear();
    m_permanentBlessings.clear();
    for (const QString &page : jsonToStringList(root.value(QStringLiteral("folklore_pages")).toArray())) m_folklorePages.insert(page);
    for (const QString &dungeon : jsonToStringList(root.value(QStringLiteral("dungeons_cleared")).toArray())) m_clearedDungeons.insert(dungeon);
    for (const QString &blessing : jsonToStringList(root.value(QStringLiteral("permanent_blessings")).toArray())) m_permanentBlessings.insert(blessing);
    m_spiritRunsCompleted = qBound(0, root.value(QStringLiteral("spirit_runs_completed")).toInt(0), MaxSpiritRuns);
    m_endingType = root.value(QStringLiteral("ending_type")).toString();
    m_newGamePlusCycle = qBound(0, root.value(QStringLiteral("new_game_plus_cycle")).toInt(0), MaxNewGamePlusCycles);
    m_disastersSurvived = jsonToStringList(root.value(QStringLiteral("disaster_survived")).toArray());
    m_lastDisasterBoss = qBound(0, root.value(QStringLiteral("last_disaster_boss")).toInt(0), MaxBossNumber);
    m_activeDisasterName = QStringLiteral("None");
    m_lastLoreMessage = root.value(QStringLiteral("last_lore_message")).toString();

    markVisited(currentAreaName());
    return true;
}

bool GameState::saveWorldMemory(const QString &folderPath) const
{
    if (!QDir().mkpath(folderPath)) return false;
    QSaveFile file(saveFilePath(folderPath));
    if (!file.open(QIODevice::WriteOnly)) {
        return false;
    }

    QJsonObject root;
    root.insert(QStringLiteral("save_version"), 3);
    root.insert(QStringLiteral("player_name"), m_playerName);
    root.insert(QStringLiteral("avatar_index"), m_avatarIndex);
    root.insert(QStringLiteral("skin_tone_index"), m_skinToneIndex);
    root.insert(QStringLiteral("outfit_color_index"), m_outfitColorIndex);
    root.insert(QStringLiteral("hair_style_index"), m_hairStyleIndex);
    root.insert(QStringLiteral("boss_number"), m_bossNumber);
    root.insert(QStringLiteral("boss_kills"), stringListToJson(m_bossKillHistory));
    root.insert(QStringLiteral("boss_spares"), stringListToJson(m_bossSpareHistory));
    root.insert(QStringLiteral("boss_kills_by_id"), intMapToJson(m_bossKills));
    root.insert(QStringLiteral("boss_spares_by_id"), intMapToJson(m_bossSpares));
    root.insert(QStringLiteral("items_collected"), stringListToJson(m_itemsCollected));
    root.insert(QStringLiteral("npcs_helped"), stringListToJson(sortedSetValues(m_npcsHelped)));
    root.insert(QStringLiteral("side_quests_completed"), stringListToJson(sortedSetValues(m_completedSideQuests)));
    root.insert(QStringLiteral("side_quest_stages"), intMapToJson(m_sideQuestStages));
    root.insert(QStringLiteral("karma_score"), m_karma);
    root.insert(QStringLiteral("world_darkness"), m_worldDarkness);
    root.insert(QStringLiteral("npcs_remember"), m_npcsRemember);
    root.insert(QStringLiteral("areas_visited"), stringListToJson(visitedAreas()));
    root.insert(QStringLiteral("disaster_survived"), stringListToJson(m_disastersSurvived));
    root.insert(QStringLiteral("last_disaster_boss"), m_lastDisasterBoss);
    root.insert(QStringLiteral("inventory"), stringListToJson(m_inventory));
    root.insert(QStringLiteral("player_hp"), m_playerHp);
    root.insert(QStringLiteral("player_max_hp"), m_playerMaxHp);
    root.insert(QStringLiteral("player_strength"), m_playerStrength);
    root.insert(QStringLiteral("spirit_fragments"), m_spiritFragments);
    root.insert(QStringLiteral("upgrade_ranks"), intMapToJson(m_upgradeRanks));
    root.insert(QStringLiteral("equipped_relic"), m_equippedRelic);
    root.insert(QStringLiteral("folklore_pages"), stringListToJson(sortedSetValues(m_folklorePages)));
    root.insert(QStringLiteral("dungeons_cleared"), stringListToJson(sortedSetValues(m_clearedDungeons)));
    root.insert(QStringLiteral("permanent_blessings"), stringListToJson(sortedSetValues(m_permanentBlessings)));
    root.insert(QStringLiteral("spirit_runs_completed"), m_spiritRunsCompleted);
    root.insert(QStringLiteral("ending_type"), m_endingType);
    root.insert(QStringLiteral("new_game_plus_cycle"), m_newGamePlusCycle);
    root.insert(QStringLiteral("last_lore_message"), m_lastLoreMessage);

    const QByteArray data = QJsonDocument(root).toJson(QJsonDocument::Indented);
    if (file.write(data) != data.size()) {
        file.cancelWriting();
        return false;
    }
    return file.commit();
}

QString GameState::playerName() const { return m_playerName; }

void GameState::setPlayerName(const QString &name)
{
    const QString clean = name.trimmed().left(18);
    m_playerName = clean.isEmpty() ? QStringLiteral("Gaule") : clean;
}

int GameState::avatarIndex() const { return m_avatarIndex; }
int GameState::skinToneIndex() const { return m_skinToneIndex; }
int GameState::outfitColorIndex() const { return m_outfitColorIndex; }
int GameState::hairStyleIndex() const { return m_hairStyleIndex; }

void GameState::setCharacterAppearance(int avatarIndex, int skinToneIndex, int outfitColorIndex, int hairStyleIndex)
{
    m_avatarIndex = qBound(0, avatarIndex, 1);
    m_skinToneIndex = qBound(0, skinToneIndex, 3);
    m_outfitColorIndex = qBound(0, outfitColorIndex, 3);
    m_hairStyleIndex = qBound(0, hairStyleIndex, 3);
}

int GameState::karma() const { return m_karma; }
void GameState::addKarma(int amount) { m_karma = saturatedAdd(m_karma, amount, -MaxKarmaMagnitude, MaxKarmaMagnitude); }
void GameState::setKarma(int value) { m_karma = qBound(-MaxKarmaMagnitude, value, MaxKarmaMagnitude); }

int GameState::worldDarkness() const { return m_worldDarkness; }
void GameState::addWorldDarkness(int amount) { m_worldDarkness = saturatedAdd(m_worldDarkness, amount, 0, MaxKarmaMagnitude); }
void GameState::setWorldDarkness(int value) { m_worldDarkness = qBound(0, value, MaxKarmaMagnitude); }

bool GameState::npcsRemember() const { return m_npcsRemember; }
void GameState::setNpcsRemember(bool remember) { m_npcsRemember = remember; }

int GameState::playerHp() const { return m_playerHp; }
int GameState::playerStrength() const { return m_playerStrength; }
void GameState::addPlayerStrength(int amount) { m_playerStrength = saturatedAdd(m_playerStrength, amount, 1, MaxPlayerStrength); }
void GameState::setPlayerStrength(int value) { m_playerStrength = qBound(1, value, MaxPlayerStrength); }
int GameState::playerMaxHp() const { return m_playerMaxHp; }
void GameState::setPlayerHp(int value) { m_playerHp = qBound(0, value, m_playerMaxHp); }
void GameState::setPlayerMaxHp(int value)
{
    m_playerMaxHp = qBound(1, value, MaxPlayerHp);
    m_playerHp = qBound(0, m_playerHp, m_playerMaxHp);
}
void GameState::healPlayer(int amount) { m_playerHp = saturatedAdd(m_playerHp, qMax(0, amount), 0, m_playerMaxHp); }
void GameState::damagePlayer(int amount) { m_playerHp = saturatedAdd(m_playerHp, -qMax(0, amount), 0, m_playerMaxHp); }
bool GameState::isPlayerDefeated() const { return m_playerHp <= 0; }

int GameState::spiritFragments() const { return m_spiritFragments; }
void GameState::addSpiritFragments(int amount) { m_spiritFragments = saturatedAdd(m_spiritFragments, amount, 0, MaxSpiritFragments); }
bool GameState::spendSpiritFragments(int amount)
{
    const int cost = qMax(0, amount);
    if (m_spiritFragments < cost) return false;
    m_spiritFragments -= cost;
    return true;
}
int GameState::upgradeRank(const QString &path) const { return m_upgradeRanks.value(path.trimmed(), 0); }
int GameState::upgradeCost(const QString &path) const
{
    const int rank = upgradeRank(path);
    return rank >= 5 ? 0 : (rank + 1) * 3;
}
bool GameState::purchaseUpgrade(const QString &path)
{
    const QString clean = path.trimmed();
    if (!m_upgradeRanks.contains(clean) || m_upgradeRanks.value(clean) >= 5) return false;
    if (!spendSpiritFragments(upgradeCost(clean))) return false;
    m_upgradeRanks[clean] += 1;
    if (clean == QStringLiteral("Guardian")) {
        setPlayerMaxHp(m_playerMaxHp + 4);
        healPlayer(4);
    }
    return true;
}
int GameState::damageReductionPercent() const
{
    int reduction = upgradeRank(QStringLiteral("Guardian")) * 6;
    if (m_equippedRelic == QStringLiteral("Stone Ward Mask")) reduction += 10;
    if (m_equippedRelic == QStringLiteral("Snow Pilgrim Coat")) reduction += 8;
    if (m_equippedRelic == QStringLiteral("Folklore Weaver Cloak")) reduction += 5;
    if (hasPermanentBlessing(QStringLiteral("Blessing of Grace"))) reduction += 5;
    return qMin(55, reduction);
}
int GameState::fightPowerBonus() const
{
    int bonus = upgradeRank(QStringLiteral("Warrior")) * 2;
    if (m_equippedRelic == QStringLiteral("Windforged Khukuri")) bonus += 3;
    if (m_equippedRelic == QStringLiteral("Birkha's Tempered Khukuri")) bonus += 2;
    if (m_equippedRelic == QStringLiteral("Folklore Weaver Cloak")) bonus += 1;
    if (hasPermanentBlessing(QStringLiteral("Blessing of Precision"))) bonus += 2;
    return bonus;
}
int GameState::actPowerBonus() const
{
    int bonus = upgradeRank(QStringLiteral("Shaman")) / 2;
    if (m_equippedRelic == QStringLiteral("Moonlit Mala")) bonus += 1;
    if (m_equippedRelic == QStringLiteral("Forest Spirit Charm")) bonus += 1;
    if (m_equippedRelic == QStringLiteral("Folklore Weaver Cloak")) bonus += 1;
    return bonus;
}

bool GameState::hasUtility(const QString &utilityId) const
{
    const QString id = utilityId.trimmed().toLower();
    if (id == QStringLiteral("thread_ward")) {
        return hasCompletedSideQuest(QStringLiteral("area1_temple_offering"));
    }
    if (id == QStringLiteral("wind_step")) {
        return hasCompletedSideQuest(QStringLiteral("area2_repair_shrine"));
    }
    if (id == QStringLiteral("spirit_sight")) {
        return hasCompletedSideQuest(QStringLiteral("area3_investigate_spirit"));
    }
    if (id == QStringLiteral("hearth_prayer")) {
        return hasCompletedSideQuest(QStringLiteral("area4_rescue_pilgrim"));
    }
    return false;
}

QStringList GameState::unlockedUtilities() const
{
    QStringList utilities;
    if (hasUtility(QStringLiteral("thread_ward"))) utilities << QStringLiteral("Thread Ward");
    if (hasUtility(QStringLiteral("wind_step"))) utilities << QStringLiteral("Wind Step");
    if (hasUtility(QStringLiteral("spirit_sight"))) utilities << QStringLiteral("Spirit Sight");
    if (hasUtility(QStringLiteral("hearth_prayer"))) utilities << QStringLiteral("Hearth Prayer");
    return utilities;
}

QStringList GameState::inventory() const { return m_inventory; }
bool GameState::hasItem(const QString &itemName) const
{
    return m_inventory.contains(itemName, Qt::CaseInsensitive);
}
void GameState::addItem(const QString &itemName)
{
    const QString clean = itemName.trimmed();
    if (!clean.isEmpty()) {
        m_inventory << clean;
        recordItemCollected(clean);
    }
}
bool GameState::removeItem(const QString &itemName)
{
    for (int i = 0; i < static_cast<int>(m_inventory.size()); ++i) {
        if (QString::compare(m_inventory.at(i), itemName, Qt::CaseInsensitive) == 0) {
            m_inventory.removeAt(i);
            if (QString::compare(m_equippedRelic, itemName, Qt::CaseInsensitive) == 0
                && !hasItem(itemName)) {
                m_equippedRelic.clear();
            }
            return true;
        }
    }
    return false;
}
QString GameState::removeRandomItem()
{
    QVector<int> removableIndices;
    const QStringList consumables{QStringLiteral("Sel Roti"), QStringLiteral("Forest Herb"),
                                   QStringLiteral("Marigold Mala"), QStringLiteral("Mala"),
                                   QStringLiteral("Khukuri")};
    for (int i = 0; i < static_cast<int>(m_inventory.size()); ++i) {
        if (QString::compare(m_inventory.at(i), m_equippedRelic, Qt::CaseInsensitive) == 0) continue;
        for (const QString &consumable : consumables) {
            if (QString::compare(m_inventory.at(i), consumable, Qt::CaseInsensitive) == 0) {
                removableIndices << i;
                break;
            }
        }
    }
    // Quest objects, permanent rewards, cosmetics, and equipped relics must
    // never be removed by a random disaster penalty. Several quest markers
    // disappear after pickup, so losing their item made the story unwinnable.
    if (removableIndices.isEmpty()) return QString();
    const int chosen = QRandomGenerator::global()->bounded(static_cast<int>(removableIndices.size()));
    const int index = removableIndices.at(chosen);
    const QString item = m_inventory.at(index);
    m_inventory.removeAt(index);
    return item;
}

void GameState::markVisited(const QString &areaName)
{
    const QString clean = areaName.trimmed();
    if (!clean.isEmpty()) {
        m_visitedAreas.insert(clean);
    }
}
bool GameState::hasVisited(const QString &areaName) const { return m_visitedAreas.contains(areaName); }
QStringList GameState::visitedAreas() const { return sortedSetValues(m_visitedAreas); }

int GameState::bossNumber() const { return m_bossNumber; }
void GameState::setBossNumber(int value) { m_bossNumber = qBound(1, value, MaxBossNumber); }
void GameState::advanceBossNumber() { m_bossNumber = qMin(MaxBossNumber, m_bossNumber + 1); }

int GameState::currentAreaNumber() const
{
    if (m_bossNumber >= 13) {
        return 5;
    }
    return ((m_bossNumber - 1) / 3) + 1;
}

QString GameState::currentAreaName() const
{
    switch (currentAreaNumber()) {
    case 1: return QStringLiteral("Village Heartland");
    case 2: return QStringLiteral("Mustang Foothills");
    case 3: return QStringLiteral("Shadow Forest Pass");
    case 4: return QStringLiteral("Frozen Shrine of Kiri");
    case 5: default: return QStringLiteral("Spirit Realm");
    }
}

QString GameState::currentScriptedBossId() const
{
    return bossDefinitionForNumber(m_bossNumber).scriptedId(m_bossNumber);
}

bool GameState::currentScriptedBossDefeated() const
{
    const QString bossId = currentScriptedBossId();
    const QString legacyId = QStringLiteral("mountain_spirit_kiri_%1").arg(m_bossNumber);
    return m_bossKills.value(bossId, 0) > 0 || m_bossSpares.value(bossId, 0) > 0
        || m_bossKills.value(legacyId, 0) > 0 || m_bossSpares.value(legacyId, 0) > 0;
}

int GameState::totalBossKills() const { return static_cast<int>(m_bossKillHistory.size()); }
int GameState::totalBossSpares() const { return static_cast<int>(m_bossSpareHistory.size()); }
int GameState::bossKills(const QString &bossId) const { return m_bossKills.value(bossId, 0); }
int GameState::bossSpares(const QString &bossId) const { return m_bossSpares.value(bossId, 0); }
void GameState::recordBossKill(const QString &bossId)
{
    const QString clean = bossId.trimmed().isEmpty() ? QStringLiteral("unknown") : bossId.trimmed();
    m_bossKills[clean] = m_bossKills.value(clean, 0) + 1;
    m_bossKillHistory << clean;
    addKarma(-10);
    addWorldDarkness(1);
    addSpiritFragments(2);
    // The map exit owns progression. Retaining this number also makes the
    // cleared-boss state recoverable after saving and loading.
}
void GameState::recordBossSpare(const QString &bossId)
{
    const QString clean = bossId.trimmed().isEmpty() ? QStringLiteral("unknown") : bossId.trimmed();
    m_bossSpares[clean] = m_bossSpares.value(clean, 0) + 1;
    m_bossSpareHistory << clean;
    addKarma(10);
    if (m_equippedRelic == QStringLiteral("Moonlit Mala")
        || m_equippedRelic == QStringLiteral("Folklore Weaver Cloak")) addKarma(2);
    addSpiritFragments(3);
    m_npcsRemember = true;
    // The map exit owns progression; see recordBossKill().
}
QMap<QString, int> GameState::allBossKills() const { return m_bossKills; }
QMap<QString, int> GameState::allBossSpares() const { return m_bossSpares; }
QStringList GameState::bossKillHistory() const { return m_bossKillHistory; }
QStringList GameState::bossSpareHistory() const { return m_bossSpareHistory; }

void GameState::recordItemCollected(const QString &itemName)
{
    const QString clean = itemName.trimmed();
    if (!clean.isEmpty() && !m_itemsCollected.contains(clean)) {
        m_itemsCollected << clean;
    }
}
QStringList GameState::itemsCollected() const { return m_itemsCollected; }
void GameState::recordNpcHelped(const QString &npcName)
{
    const QString clean = npcName.trimmed();
    if (!clean.isEmpty()) {
        m_npcsHelped.insert(clean);
    }
}
QStringList GameState::npcsHelped() const { return sortedSetValues(m_npcsHelped); }
bool GameState::hasCompletedSideQuest(const QString &questId) const
{
    return m_completedSideQuests.contains(questId.trimmed());
}
void GameState::completeSideQuest(const QString &questId)
{
    const QString clean = questId.trimmed();
    if (!clean.isEmpty()) {
        m_completedSideQuests.insert(clean);
    }
}
QStringList GameState::completedSideQuests() const { return sortedSetValues(m_completedSideQuests); }
int GameState::sideQuestStage(const QString &questId) const
{
    return m_sideQuestStages.value(questId.trimmed(), 0);
}
void GameState::setSideQuestStage(const QString &questId, int stage)
{
    const QString clean = questId.trimmed();
    if (clean.isEmpty()) return;
    m_sideQuestStages.insert(clean, qBound(0, stage, 3));
}
QMap<QString, int> GameState::allSideQuestStages() const { return m_sideQuestStages; }
QString GameState::equippedRelic() const { return m_equippedRelic; }
void GameState::setEquippedRelic(const QString &itemName)
{
    const QString clean = itemName.trimmed();
    if (clean.isEmpty() || hasItem(clean)) m_equippedRelic = clean;
}
void GameState::collectFolklorePage(const QString &pageId)
{
    const QString clean = pageId.trimmed();
    if (!clean.isEmpty()) m_folklorePages.insert(clean);
}
QStringList GameState::folklorePages() const { return sortedSetValues(m_folklorePages); }
void GameState::markDungeonCleared(const QString &dungeonId)
{
    const QString clean = dungeonId.trimmed();
    if (!clean.isEmpty()) m_clearedDungeons.insert(clean);
}
bool GameState::hasClearedDungeon(const QString &dungeonId) const { return m_clearedDungeons.contains(dungeonId.trimmed()); }
QStringList GameState::clearedDungeons() const { return sortedSetValues(m_clearedDungeons); }
void GameState::addPermanentBlessing(const QString &blessingId)
{
    const QString clean = blessingId.trimmed();
    if (!clean.isEmpty() && !m_permanentBlessings.contains(clean)) {
        m_permanentBlessings.insert(clean);
        if (clean == QStringLiteral("Blessing of Vigor")) {
            setPlayerMaxHp(m_playerMaxHp + 5);
            healPlayer(5);
        }
    }
}
bool GameState::hasPermanentBlessing(const QString &blessingId) const { return m_permanentBlessings.contains(blessingId.trimmed()); }
QStringList GameState::permanentBlessings() const { return sortedSetValues(m_permanentBlessings); }
int GameState::spiritRunsCompleted() const { return m_spiritRunsCompleted; }
void GameState::completeSpiritRun()
{
    m_spiritRunsCompleted = qMin(MaxSpiritRuns, m_spiritRunsCompleted + 1);
    addSpiritFragments(4 + qMin(8, m_spiritRunsCompleted));
}
QString GameState::spiritRealmModifier() const
{
    const QStringList modifiers{QStringLiteral("Monsoon Rush"), QStringLiteral("Fragile Ground"),
                                QStringLiteral("Elite Spirits"), QStringLiteral("Treasure Wind")};
    return modifiers.at((qMax(13, m_bossNumber) + m_spiritRunsCompleted) % modifiers.size());
}
QString GameState::endingType() const { return m_endingType; }
void GameState::setEndingType(const QString &ending) { m_endingType = ending.trimmed(); }
int GameState::newGamePlusCycle() const { return m_newGamePlusCycle; }
void GameState::beginNewGamePlus()
{
    const QString keptName = m_playerName;
    const int keptAvatar = m_avatarIndex;
    const int keptSkin = m_skinToneIndex;
    const int keptOutfit = m_outfitColorIndex;
    const int keptHair = m_hairStyleIndex;
    const QMap<QString, int> keptRanks = m_upgradeRanks;
    const QString keptRelic = m_equippedRelic;
    const QStringList keptInventory = m_inventory;
    const QSet<QString> keptBlessings = m_permanentBlessings;
    const QSet<QString> keptPages = m_folklorePages;
    const int nextCycle = qMin(MaxNewGamePlusCycles, m_newGamePlusCycle + 1);
    resetForNewGame();
    m_playerName = keptName;
    setCharacterAppearance(keptAvatar, keptSkin, keptOutfit, keptHair);
    m_upgradeRanks = keptRanks;
    m_equippedRelic = keptRelic;
    m_permanentBlessings = keptBlessings;
    m_folklorePages = keptPages;
    m_newGamePlusCycle = nextCycle;
    // Preserve consumable quantities while retaining the fresh-cycle starter
    // minimum. The old contains() check collapsed every stack to one item.
    QMap<QString, int> retainedCounts;
    QMap<QString, QString> retainedNames;
    for (const QString &item : keptInventory) {
        if (item == QStringLiteral("Recovered Temple Offering")) continue;
        const QString key = item.toCaseFolded();
        retainedCounts[key] += 1;
        retainedNames[key] = item;
    }
    for (auto it = retainedCounts.constBegin(); it != retainedCounts.constEnd(); ++it) {
        int currentCount = 0;
        for (const QString &item : m_inventory) {
            if (item.toCaseFolded() == it.key()) ++currentCount;
        }
        while (currentCount < it.value()) {
            m_inventory << retainedNames.value(it.key());
            ++currentCount;
        }
    }
    setPlayerMaxHp(100 + nextCycle * 10 + upgradeRank(QStringLiteral("Guardian")) * 4
                   + (hasPermanentBlessing(QStringLiteral("Blessing of Vigor")) ? 5 : 0));
    setPlayerHp(m_playerMaxHp);
}
void GameState::recordDisasterSurvived(const QString &disasterName)
{
    const QString clean = disasterName.trimmed();
    if (!clean.isEmpty() && !m_disastersSurvived.contains(clean)) {
        m_disastersSurvived << clean;
    }
}
QStringList GameState::disastersSurvived() const { return m_disastersSurvived; }
int GameState::lastDisasterBoss() const { return m_lastDisasterBoss; }
void GameState::setLastDisasterBoss(int bossNumber) { m_lastDisasterBoss = qBound(0, bossNumber, MaxBossNumber); }

QString GameState::activeDisasterName() const { return m_activeDisasterName; }
void GameState::setActiveDisasterName(const QString &name)
{
    m_activeDisasterName = name.trimmed().isEmpty() ? QStringLiteral("None") : name.trimmed();
}
QString GameState::lastLoreMessage() const { return m_lastLoreMessage; }
void GameState::setLastLoreMessage(const QString &message) { m_lastLoreMessage = message; }

QString GameState::saveFilePath(const QString &folderPath) const
{
    return QDir(folderPath).filePath(QStringLiteral("world_remembers.json"));
}

QStringList GameState::sortedSetValues(const QSet<QString> &set) const
{
    QStringList values = set.values();
    values.sort(Qt::CaseInsensitive);
    return values;
}
