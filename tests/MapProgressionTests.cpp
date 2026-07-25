#include "GameState.h"
#include "Enemy.h"
#include "BattleSystem.h"
#include "BossCatalog.h"
#include "BossHierarchy.h"
#include "CharacterAppearance.h"
#include "DamageSystem.h"
#include "DisasterSystem.h"
#include "AmbientAnimal.h"
#include "NPC.h"
#include "OverworldScene.h"
#include "Player.h"
#include "TileMap.h"

#include <QGuiApplication>
#include <QDirIterator>
#include <QFileInfo>
#include <QFile>
#include <QFontDatabase>
#include <QImage>
#include <QImageReader>
#include <QPoint>
#include <QQueue>
#include <QSet>
#include <QTemporaryDir>

#include <algorithm>
#include <iostream>
#include <limits>

namespace
{
bool hasPathToExit(const TileMap &map)
{
    QQueue<QPoint> open;
    QSet<QPoint> visited;
    open.enqueue(map.spawnTile());
    visited.insert(map.spawnTile());

    const QPoint directions[] = {
        QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1)
    };

    while (!open.isEmpty()) {
        const QPoint current = open.dequeue();
        if (current == map.exitTile()) return true;

        for (const QPoint &direction : directions) {
            const QPoint next = current + direction;
            if (visited.contains(next)) continue;
            if (map.isBlockedAtTile(next)) continue;
            visited.insert(next);
            open.enqueue(next);
        }
    }
    return false;
}

bool require(bool condition, const char *message)
{
    if (!condition) std::cerr << "FAILED: " << message << '\n';
    return condition;
}

bool containsTile(const TileMap &map, int tileId)
{
    for (int y = 0; y < map.mapHeight(); ++y) {
        for (int x = 0; x < map.mapWidth(); ++x) {
            if (map.tileAt(x, y) == tileId) return true;
        }
    }
    return false;
}

bool hasPathToTileType(const TileMap &map, int tileId)
{
    QQueue<QPoint> open;
    QSet<QPoint> visited;
    open.enqueue(map.spawnTile());
    visited.insert(map.spawnTile());
    const QPoint directions[]{QPoint(1, 0), QPoint(-1, 0), QPoint(0, 1), QPoint(0, -1)};
    while (!open.isEmpty()) {
        const QPoint current = open.dequeue();
        if (map.tileAt(current.x(), current.y()) == tileId) return true;
        for (const QPoint &direction : directions) {
            const QPoint next = current + direction;
            if (visited.contains(next) || map.isBlockedAtTile(next)) continue;
            visited.insert(next);
            open.enqueue(next);
        }
    }
    return false;
}
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    bool ok = true;

    GameState state;
    const QString firstBoss = state.currentScriptedBossId();
    ok &= require(firstBoss == QStringLiteral("bhulu_masked_trickster_1"),
                  "new games should start with Bhulu's unique scripted boss ID");
    state.recordBossSpare(firstBoss);
    ok &= require(state.currentScriptedBossDefeated(),
                  "a recorded victory should keep the current map cleared");
    ok &= require(state.bossNumber() == 1,
                  "winning a battle must not skip the map exit");
    state.setBossNumber(4);
    ok &= require(!state.currentScriptedBossDefeated(),
                  "the next area's boss should not inherit the previous victory");

    QTemporaryDir questSave;
    GameState questState;
    questState.setSideQuestStage(QStringLiteral("area1_temple_offering"), 2);
    questState.addItem(QStringLiteral("Recovered Temple Offering"));
    ok &= require(!questState.hasUtility(QStringLiteral("thread_ward")),
                  "finding a quest object must not unlock its boss utility before turn-in");
    questState.addSpiritFragments(12);
    ok &= require(questState.purchaseUpgrade(QStringLiteral("Warrior")),
                  "spirit fragments should purchase path upgrades");
    questState.addItem(QStringLiteral("Stone Ward Mask"));
    questState.setEquippedRelic(QStringLiteral("Stone Ward Mask"));
    questState.collectFolklorePage(QStringLiteral("page_test"));
    questState.markDungeonCleared(QStringLiteral("region_1_dungeon"));
    questState.addPermanentBlessing(QStringLiteral("Blessing of Vigor"));
    questState.completeSpiritRun();
    questState.setEndingType(QStringLiteral("Balanced Ending"));
    ok &= require(questSave.isValid() && questState.saveWorldMemory(questSave.path()),
                  "side-quest progress should save successfully");
    GameState loadedQuestState;
    ok &= require(loadedQuestState.loadWorldMemory(questSave.path()),
                  "side-quest progress should load successfully");
    ok &= require(loadedQuestState.sideQuestStage(QStringLiteral("area1_temple_offering")) == 2,
                  "active side-quest stages must persist across save/load");
    ok &= require(loadedQuestState.hasItem(QStringLiteral("Recovered Temple Offering")),
                  "side-quest items must persist across save/load");
    ok &= require(loadedQuestState.upgradeRank(QStringLiteral("Warrior")) == 1
                      && loadedQuestState.equippedRelic() == QStringLiteral("Stone Ward Mask"),
                  "upgrade paths and equipped relics must persist");
    ok &= require(loadedQuestState.hasClearedDungeon(QStringLiteral("region_1_dungeon"))
                      && loadedQuestState.folklorePages().contains(QStringLiteral("page_test")),
                  "dungeon and folklore progress must persist");
    ok &= require(loadedQuestState.hasPermanentBlessing(QStringLiteral("Blessing of Vigor"))
                      && loadedQuestState.spiritRunsCompleted() == 1,
                  "Spirit Realm blessings and run count must persist");

    GameState stackedInventoryState;
    stackedInventoryState.addItem(QStringLiteral("Sel Roti"));
    stackedInventoryState.addItem(QStringLiteral("Sel Roti"));
    stackedInventoryState.addItem(QStringLiteral("Sel Roti"));
    const int retainedRoti = static_cast<int>(stackedInventoryState.inventory().count(QStringLiteral("Sel Roti")));
    stackedInventoryState.beginNewGamePlus();
    ok &= require(stackedInventoryState.inventory().count(QStringLiteral("Sel Roti")) == retainedRoti,
                  "New Game+ must preserve consumable stack quantities");

    QTemporaryDir legacyItemSave;
    GameState legacyItemState;
    legacyItemState.addItem(QStringLiteral("Mala"));
    ok &= require(legacyItemState.saveWorldMemory(legacyItemSave.path()),
                  "the legacy item migration fixture should save");
    GameState migratedItemState;
    ok &= require(migratedItemState.loadWorldMemory(legacyItemSave.path())
                      && migratedItemState.hasItem(QStringLiteral("Marigold Mala"))
                      && !migratedItemState.hasItem(QStringLiteral("Mala")),
                  "legacy Mala rewards must migrate to the usable Marigold Mala item");

    QTemporaryDir lostOfferingSave;
    GameState lostOfferingState;
    lostOfferingState.setSideQuestStage(QStringLiteral("area1_temple_offering"), 2);
    ok &= require(lostOfferingState.saveWorldMemory(lostOfferingSave.path()),
                  "the lost-offering repair fixture should save");
    GameState repairedOfferingState;
    ok &= require(repairedOfferingState.loadWorldMemory(lostOfferingSave.path())
                      && repairedOfferingState.sideQuestStage(QStringLiteral("area1_temple_offering")) == 1,
                  "legacy saves missing the collected temple offering must reopen its pickup marker");

    GameState utilityState;
    const QStringList utilityQuestIds{QStringLiteral("area1_temple_offering"), QStringLiteral("area2_repair_shrine"),
                                      QStringLiteral("area3_investigate_spirit"), QStringLiteral("area4_rescue_pilgrim")};
    const QStringList utilityItems{QStringLiteral("Ganesh's Protective Thread"), QStringLiteral("Birkha's Tempered Khukuri"),
                                   QStringLiteral("Forest Spirit Charm"), QStringLiteral("Snow Pilgrim Coat")};
    const QStringList utilityIds{QStringLiteral("thread_ward"), QStringLiteral("wind_step"),
                                 QStringLiteral("spirit_sight"), QStringLiteral("hearth_prayer")};
    for (int i = 0; i < utilityIds.size(); ++i) {
        utilityState.completeSideQuest(utilityQuestIds.at(i));
        utilityState.addItem(utilityItems.at(i));
        ok &= require(utilityState.hasUtility(utilityIds.at(i)),
                      "turning in each regional vow must unlock its matching battle utility");
        utilityState.removeItem(utilityItems.at(i));
        ok &= require(utilityState.hasUtility(utilityIds.at(i)),
                      "a learned utility must survive loss of its physical quest relic");
    }
    ok &= require(utilityState.unlockedUtilities().size() == 4,
                  "all four story vows should provide four distinct utilities");

    loadedQuestState.beginNewGamePlus();
    ok &= require(loadedQuestState.newGamePlusCycle() == 1
                      && loadedQuestState.upgradeRank(QStringLiteral("Warrior")) == 1,
                  "New Game+ must retain selected path upgrades");

    QTemporaryDir emptyInventorySave;
    GameState emptyInventoryState;
    while (!emptyInventoryState.inventory().isEmpty()) {
        emptyInventoryState.removeItem(emptyInventoryState.inventory().first());
    }
    emptyInventoryState.setLastDisasterBoss(15);
    ok &= require(emptyInventorySave.isValid() && emptyInventoryState.saveWorldMemory(emptyInventorySave.path()),
                  "an empty inventory should still save atomically");
    GameState loadedEmptyInventory;
    ok &= require(loadedEmptyInventory.loadWorldMemory(emptyInventorySave.path()),
                  "an empty-inventory save should load");
    ok &= require(loadedEmptyInventory.inventory().isEmpty(),
                  "an intentionally empty inventory must not receive free fallback items on load");
    ok &= require(loadedEmptyInventory.lastDisasterBoss() == 15,
                  "the last disaster trigger must persist across save/load");

    GameState disasterInventoryState;
    while (!disasterInventoryState.inventory().isEmpty()) {
        disasterInventoryState.removeItem(disasterInventoryState.inventory().first());
    }
    disasterInventoryState.addItem(QStringLiteral("Recovered Temple Offering"));
    disasterInventoryState.addItem(QStringLiteral("Stone Ward Mask"));
    disasterInventoryState.setEquippedRelic(QStringLiteral("Stone Ward Mask"));
    disasterInventoryState.addItem(QStringLiteral("Sel Roti"));
    ok &= require(disasterInventoryState.removeRandomItem() == QStringLiteral("Sel Roti")
                      && disasterInventoryState.hasItem(QStringLiteral("Recovered Temple Offering"))
                      && disasterInventoryState.hasItem(QStringLiteral("Stone Ward Mask")),
                  "random disaster loss must remove only consumables, never quest items or equipped relics");
    disasterInventoryState.removeItem(QStringLiteral("Stone Ward Mask"));
    ok &= require(disasterInventoryState.equippedRelic().isEmpty(),
                  "removing the last copy of an equipped relic must clear its active bonuses");

    QTemporaryDir corruptSave;
    QFile corruptFile(corruptSave.path() + QStringLiteral("/world_remembers.json"));
    ok &= require(corruptFile.open(QIODevice::WriteOnly), "the corrupt-save fixture should be writable");
    corruptFile.write("{ this is not valid json");
    corruptFile.close();
    GameState stateBeforeCorruptLoad;
    stateBeforeCorruptLoad.setPlayerName(QStringLiteral("Unchanged"));
    ok &= require(!stateBeforeCorruptLoad.loadWorldMemory(corruptSave.path()),
                  "corrupt JSON must be rejected instead of treated as Continue data");
    ok &= require(stateBeforeCorruptLoad.playerName() == QStringLiteral("Unchanged"),
                  "rejecting a corrupt save must not partially mutate the current journey");

    QTemporaryDir emptyObjectSave;
    QFile emptyObjectFile(emptyObjectSave.path() + QStringLiteral("/world_remembers.json"));
    ok &= require(emptyObjectFile.open(QIODevice::WriteOnly), "the empty-object save fixture should be writable");
    emptyObjectFile.write("{}");
    emptyObjectFile.close();
    GameState stateBeforeEmptyObject;
    stateBeforeEmptyObject.setPlayerName(QStringLiteral("Still Unchanged"));
    ok &= require(!stateBeforeEmptyObject.loadWorldMemory(emptyObjectSave.path())
                      && stateBeforeEmptyObject.playerName() == QStringLiteral("Still Unchanged"),
                  "valid JSON without required save fields must be rejected without mutation");

    GameState numericSafetyState;
    numericSafetyState.addKarma(std::numeric_limits<int>::max());
    numericSafetyState.addKarma(std::numeric_limits<int>::max());
    numericSafetyState.addWorldDarkness(std::numeric_limits<int>::max());
    numericSafetyState.addPlayerStrength(std::numeric_limits<int>::max());
    numericSafetyState.addSpiritFragments(std::numeric_limits<int>::max());
    numericSafetyState.healPlayer(std::numeric_limits<int>::max());
    ok &= require(numericSafetyState.karma() == 1000000000
                      && numericSafetyState.worldDarkness() == 1000000000
                      && numericSafetyState.playerStrength() == 10000
                      && numericSafetyState.spiritFragments() == 1000000000
                      && numericSafetyState.playerHp() == numericSafetyState.playerMaxHp(),
                  "runtime progression rewards must saturate instead of overflowing into invalid values");

    QSet<QString> minibossNames;
    for (int area = 1; area <= 4; ++area) {
        GameState minibossState;
        minibossState.setBossNumber((area - 1) * 3 + 1);
        Enemy miniboss;
        miniboss.loadForBattle(QString::fromUtf8(TEST_ASSETS_ROOT), minibossState, false, true);
        minibossNames.insert(miniboss.name());
        ok &= require(!miniboss.sprite().isNull(), "every regional miniboss must have readable battle art");
    }
    ok &= require(minibossNames.size() == 4, "each story region must have a distinct miniboss");

    QSet<QString> bossIds;
    QSet<QString> bossNames;
    QSet<QString> bossMapSprites;
    QSet<QString> attackDecks;
    for (int bossNumber : {1, 4, 7, 10, 13, 14, 15, 16}) {
        const BossDefinition boss = bossDefinitionForNumber(bossNumber);
        bossIds.insert(boss.scriptedId(bossNumber));
        bossNames.insert(boss.displayName);
        bossMapSprites.insert(boss.mapSpriteFile);
        ok &= require(!boss.encounterLine.trimmed().isEmpty()
                          && !boss.approachLine.trimmed().isEmpty(),
                      "every guardian needs distinct sanctum arrival and challenge buildup lines");
        QString deck;
        for (int pattern : boss.attackPatterns) deck += QString::number(pattern) + QLatin1Char(',');
        attackDecks.insert(deck);
        const QFileInfo sprite(QString::fromUtf8(TEST_ASSETS_ROOT)
                               + QStringLiteral("/characters/") + boss.mapSpriteFile);
        ok &= require(sprite.isFile() && sprite.size() > 0,
                      "every catalog boss must have a packaged map sprite");
        QFileInfo portrait(QString::fromUtf8(TEST_ASSETS_ROOT)
                           + QStringLiteral("/portraits/") + boss.portraitFile);
        if (!portrait.isFile()) {
            portrait.setFile(QString::fromUtf8(TEST_ASSETS_ROOT)
                             + QStringLiteral("/characters/") + boss.portraitFile);
        }
        ok &= require(portrait.isFile() && portrait.size() > 0,
                      "every guardian buildup must have a packaged dialog portrait");
        for (const QString &emotion : {QStringLiteral("sad"), QStringLiteral("angry"), QStringLiteral("hurt")}) {
            const QFileInfo emotionSprite(QString::fromUtf8(TEST_ASSETS_ROOT)
                                          + QStringLiteral("/battle/emotions/%1_%2.png")
                                                .arg(boss.idPrefix, emotion));
            ok &= require(emotionSprite.isFile() && emotionSprite.size() > 0,
                          "every catalog boss must have packaged emotion PNGs");
        }
        GameState bossState;
        bossState.setBossNumber(bossNumber);
        Enemy loadedBoss;
        loadedBoss.loadForBattle(QString::fromUtf8(TEST_ASSETS_ROOT), bossState, true);
        ok &= require(loadedBoss.id() == boss.scriptedId(bossNumber),
                      "battle loading must use the same boss ID as map progression");
        ok &= require(loadedBoss.name() == boss.displayName,
                      "battle loading must use the same boss name as the overworld");
        ok &= require(!loadedBoss.sprite().isNull() && !loadedBoss.hitSprite().isNull(),
                      "every catalog boss must have readable battle art");
        ok &= require(!loadedBoss.sadSprite().isNull(),
                      "every catalog boss must have readable SAD battle art");
        ok &= require(!loadedBoss.angrySprite().isNull(),
                      "every catalog boss must have readable ANGRY battle art");
        ok &= require(!loadedBoss.hurtSprite().isNull(),
                      "every catalog boss must have readable HURT battle art");
    }
    ok &= require(bossIds.size() == 8, "scripted bosses must have unique progression IDs");
    ok &= require(bossNames.size() == 8, "the first eight encounters must have unique names");
    ok &= require(bossMapSprites.size() == 8, "the first eight encounters must have unique map art");
    ok &= require(attackDecks.size() == 8, "every boss archetype must have a distinct attack deck");

    const BossCombatStats guardianStats = scriptedBossStats(1, bossDefinitionForNumber(1));
    const BossCombatStats mythicStats = scriptedBossStats(10, bossDefinitionForNumber(10));
    const BossCombatStats echoStats = scriptedBossStats(21, bossDefinitionForNumber(21));
    ok &= require(guardianStats.rank == BossRank::Guardian
                      && mythicStats.rank == BossRank::MythicGuardian
                      && echoStats.rank == BossRank::AscendantEcho,
                  "boss numbers must advance through the authored hierarchy");
    ok &= require(guardianStats.phaseCount == 2 && mythicStats.phaseCount == 3
                      && mythicStats.defense > guardianStats.defense,
                  "higher boss ranks must gain phases and defense through one combat profile");
    GameState hierarchyState;
    hierarchyState.setBossNumber(10);
    Enemy hierarchyEnemy;
    hierarchyEnemy.loadForBattle(QString::fromUtf8(TEST_ASSETS_ROOT), hierarchyState, true);
    ok &= require(hierarchyEnemy.maxHp() == mythicStats.maxHp
                      && hierarchyEnemy.damage() == mythicStats.attack
                      && hierarchyEnemy.defense() == mythicStats.defense
                      && hierarchyEnemy.rankName() == mythicStats.rankName,
                  "battle enemies must use the same centralized hierarchy stats as progression");
    ok &= require(bossPhaseForHealth(mythicStats, mythicStats.maxHp) == 0
                      && bossPhaseForHealth(mythicStats, mythicStats.maxHp / 2) == 1
                      && bossPhaseForHealth(mythicStats, mythicStats.maxHp / 5) == 2,
                  "three-phase guardians must escalate at the hierarchy health thresholds");
    ok &= require(bossStrikeTolerance(12) < bossStrikeTolerance(1)
                      && bossStrikeTolerance(100000) >= 0.045,
                  "higher-level boss sliders must narrow without becoming impossible");
    ok &= require(bossObstacleRandomChancePercent(12) > bossObstacleRandomChancePercent(1)
                      && bossUnlockedObstaclePatternCount(12) > bossUnlockedObstaclePatternCount(1)
                      && bossUnlockedObstaclePatternCount(100000) <= 12,
                  "boss level must increase obstacle unpredictability within the authored pattern set");
    ok &= require(bossLowHealthDamageMultiplier(12, 41, 100) == 1.0
                      && bossLowHealthDamageMultiplier(12, 40, 100) > 1.0
                      && bossLowHealthDamageMultiplier(12, 20, 100)
                             > bossLowHealthDamageMultiplier(12, 40, 100)
                      && bossLowHealthDamageMultiplier(100000, 1, 100) <= 1.65,
                  "boss damage must enrage below forty percent HP with a safe multiplier cap");

    const DamageResult unarmoredStrike = DamageSystem::playerStrike(0.5, 4, 500, 0);
    const DamageResult armoredStrike = DamageSystem::playerStrike(0.5, 4, 500, 25);
    const DamageResult reducedHazard = DamageSystem::hazardHit(80, 0.5, 2, 40);
    ok &= require(unarmoredStrike.grade == StrikeGrade::Perfect
                      && unarmoredStrike.finalDamage > armoredStrike.finalDamage
                      && armoredStrike.absorbedDamage > 0,
                  "boss DEF must mitigate successful strikes without turning them into misses");
    ok &= require(reducedHazard.finalDamage > 0
                      && reducedHazard.finalDamage < reducedHazard.rawDamage,
                  "player damage reduction must mitigate incoming phase-scaled hazards");

    Enemy timingEnemy;
    const int hpBeforeMiss = timingEnemy.hp();
    QString timingMessage;
    ok &= require(timingEnemy.receiveFightDamage(0.0, 1, &timingMessage) == 0,
                  "timing attacks outside the target must deal zero damage");
    ok &= require(timingEnemy.hp() == hpBeforeMiss,
                  "a missed timing attack must not reduce enemy HP");
    const int goodDamage = timingEnemy.receiveFightDamage(0.56, 1, &timingMessage);
    const int perfectDamage = timingEnemy.receiveFightDamage(0.50, 1, &timingMessage);
    ok &= require(goodDamage > 0 && perfectDamage > goodDamage,
                  "timing accuracy must scale damage from good to perfect");

    // Drive one full enemy turn into its adaptive segments. Deliberate right
    // then down movement exercises prediction, trail sampling and route-copy
    // hazards without reaching into BattleSystem's private implementation.
    GameState adaptiveBattleState;
    adaptiveBattleState.setPlayerMaxHp(500);
    adaptiveBattleState.setPlayerHp(500);
    adaptiveBattleState.completeSideQuest(QStringLiteral("area1_temple_offering"));
    adaptiveBattleState.addItem(QStringLiteral("Ganesh's Protective Thread"));
    BattleSystem adaptiveBattle(adaptiveBattleState);
    adaptiveBattle.load(QString::fromUtf8(TEST_ASSETS_ROOT));
    adaptiveBattle.startBattle(true);
    const int guardedEnemyHp = adaptiveBattle.enemyHp();
    ok &= require(adaptiveBattle.vowGuardActive(),
                  "story guardians must begin behind their regional Vow Guard");
    adaptiveBattle.keyPress(Qt::Key_Return);
    for (int elapsed = 0; elapsed < 2700; elapsed += 50) adaptiveBattle.update(50);
    ok &= require(adaptiveBattle.enemyHp() == guardedEnemyHp,
                  "attacks must not bypass the Vow Guard before using the earned utility");
    adaptiveBattle.keyPress(Qt::Key_2);
    ok &= require(!adaptiveBattle.vowGuardActive(),
                  "using the required regional utility must break the Vow Guard");
    adaptiveBattle.keyPress(Qt::Key_D);
    for (int elapsed = 0; elapsed < 2300; elapsed += 50) adaptiveBattle.update(50);
    adaptiveBattle.keyRelease(Qt::Key_D);
    adaptiveBattle.keyPress(Qt::Key_S);
    for (int elapsed = 0; elapsed < 2600; elapsed += 50) adaptiveBattle.update(50);
    adaptiveBattle.keyRelease(Qt::Key_S);
    ok &= require(adaptiveBattle.isActive(),
                  "adaptive boss dodge turn must remain active without crashing");
    ok &= require(adaptiveBattleState.playerHp() >= 0
                      && adaptiveBattleState.playerHp() <= adaptiveBattleState.playerMaxHp(),
                  "adaptive hazards must preserve valid player HP bounds");

    GameState itemGuardState;
    itemGuardState.setPlayerMaxHp(500);
    itemGuardState.setPlayerHp(500);
    itemGuardState.completeSideQuest(QStringLiteral("area1_temple_offering"));
    itemGuardState.addItem(QStringLiteral("Khukuri"));
    BattleSystem itemGuardBattle(itemGuardState);
    itemGuardBattle.load(QString::fromUtf8(TEST_ASSETS_ROOT));
    itemGuardBattle.startBattle(true);
    const int hpBeforeGuardedKhukuri = itemGuardBattle.enemyHp();
    itemGuardBattle.keyPress(Qt::Key_Right); itemGuardBattle.keyRelease(Qt::Key_Right);
    itemGuardBattle.keyPress(Qt::Key_Right); itemGuardBattle.keyRelease(Qt::Key_Right);
    itemGuardBattle.keyPress(Qt::Key_Return);
    itemGuardBattle.keyPress(Qt::Key_Down); itemGuardBattle.keyRelease(Qt::Key_Down);
    itemGuardBattle.keyPress(Qt::Key_Down); itemGuardBattle.keyRelease(Qt::Key_Down);
    itemGuardBattle.keyPress(Qt::Key_Return);
    ok &= require(itemGuardState.hasItem(QStringLiteral("Khukuri"))
                      && itemGuardBattle.enemyHp() == hpBeforeGuardedKhukuri,
                  "the Vow Guard must block damaging items without consuming them");

    GameState mercyGuardState;
    mercyGuardState.setPlayerMaxHp(500);
    mercyGuardState.setPlayerHp(500);
    mercyGuardState.completeSideQuest(QStringLiteral("area1_temple_offering"));
    BattleSystem mercyGuardBattle(mercyGuardState);
    mercyGuardBattle.load(QString::fromUtf8(TEST_ASSETS_ROOT));
    mercyGuardBattle.startBattle(true);
    mercyGuardBattle.keyPress(Qt::Key_Right); mercyGuardBattle.keyRelease(Qt::Key_Right);
    mercyGuardBattle.keyPress(Qt::Key_Right); mercyGuardBattle.keyRelease(Qt::Key_Right);
    mercyGuardBattle.keyPress(Qt::Key_Return);
    mercyGuardBattle.keyPress(Qt::Key_Down); mercyGuardBattle.keyRelease(Qt::Key_Down);
    mercyGuardBattle.keyPress(Qt::Key_Return); // Marigold Mala readies SPARE.
    for (int elapsed = 0; elapsed < 7200; elapsed += 50) mercyGuardBattle.update(50);
    mercyGuardBattle.keyPress(Qt::Key_Right); mercyGuardBattle.keyRelease(Qt::Key_Right);
    mercyGuardBattle.keyPress(Qt::Key_Return);
    mercyGuardBattle.keyPress(Qt::Key_Return);
    ok &= require(!mercyGuardBattle.isFinished() && mercyGuardBattle.vowGuardActive(),
                  "pacifying an enemy must not bypass the unresolved Vow Guard through MERCY");

    GameState endlessSafetyState;
    endlessSafetyState.setBossNumber(100000);
    Enemy endlessSafetyBoss;
    endlessSafetyBoss.loadForBattle(QString::fromUtf8(TEST_ASSETS_ROOT), endlessSafetyState, true);
    ok &= require(endlessSafetyBoss.maxHp() > 0 && endlessSafetyBoss.maxHp() <= 6000
                      && endlessSafetyBoss.damage() > 0 && endlessSafetyBoss.damage() <= 180
                      && endlessSafetyBoss.projectileSpeed() <= 7.5,
                  "deep endless guardians must stay finite and within playable stat ceilings");


    TileMap map;
    map.setVillageHeartlandMap();
    const QPoint decorationTile(10, 10);
    const int terrainBeforeCollision = map.tileAt(decorationTile.x(), decorationTile.y());
    map.addDecorationCollision(decorationTile);
    const QPoint adjacentDecorationTile(11, 10);
    map.addDecorationCollision(adjacentDecorationTile);
    ok &= require(map.tileAt(decorationTile.x(), decorationTile.y()) == terrainBeforeCollision,
                  "decoration collision must not overwrite visible terrain");
    ok &= require(map.collidesWithBlockedTile(QRectF(decorationTile.x() * TileMap::TileSize,
                                                     decorationTile.y() * TileMap::TileSize,
                                                     TileMap::TileSize,
                                                     TileMap::TileSize)),
                  "decoration collision must still block player movement");
    map.clearDecorationCollision();
    ok &= require(!map.collidesWithBlockedTile(QRectF(decorationTile.x() * TileMap::TileSize,
                                                      decorationTile.y() * TileMap::TileSize,
                                                      TileMap::TileSize,
                                                      TileMap::TileSize)),
                  "clearing decoration collision must restore terrain walkability");

    map.addDecorationCollision(decorationTile);
    map.addDecorationCollision(adjacentDecorationTile);
    map.removeDecorationCollision(decorationTile);
    ok &= require(!map.collidesWithBlockedTile(QRectF(decorationTile.x() * TileMap::TileSize,
                                                      decorationTile.y() * TileMap::TileSize,
                                                      TileMap::TileSize,
                                                      TileMap::TileSize)),
                  "an interaction clearing must remove only its requested decoration collision");
    ok &= require(map.collidesWithBlockedTile(QRectF(adjacentDecorationTile.x() * TileMap::TileSize,
                                                     adjacentDecorationTile.y() * TileMap::TileSize,
                                                     TileMap::TileSize,
                                                     TileMap::TileSize)),
                  "clearing one interaction tile must preserve nearby scenery collision");
    map.clearDecorationCollision();

    const QPoint caveWallTile(12, 10);
    map.addDecorationCollision(caveWallTile, true);
    map.removeDecorationCollision(caveWallTile);
    ok &= require(map.hasStructuralDecorationCollision(caveWallTile)
                      && map.isBlockedAtTile(caveWallTile),
                  "interaction cleanup must never erase structural cave or building collision");
    map.clearDecorationCollision();
    ok &= require(!map.hasDecorationCollision(caveWallTile),
                  "a full map reload must clear structural decoration collision");
    ok &= require(map.isBlockedTile(9999),
                  "unknown future tile IDs must fail closed until explicitly classified");
    for (int walkableId : {TileMap::GrassTile, TileMap::DirtTile, TileMap::TempleFloorTile,
                           TileMap::HighGroundTile, TileMap::SafeZoneTile, TileMap::ShelterTile,
                           TileMap::ExitTile, TileMap::FlowerGrassTile, TileMap::StonePathTile,
                           TileMap::MountainPathTile, TileMap::DarkGroundTile, TileMap::CaveFloorTile,
                           TileMap::SnowTile, TileMap::IceTile}) {
        ok &= require(!map.isBlockedTile(walkableId),
                      "every rendered walking-surface tile must remain terrain-walkable");
    }

    NPC routineNpc(QStringLiteral("Routine Test"), QPoint(12, 12), QStringLiteral("player_male.png"), QStringList{}, NPC::Role::Villager);
    routineNpc.load(QString::fromUtf8(TEST_ASSETS_ROOT));
    routineNpc.setRoutine({QPoint(12, 12), QPoint(15, 12), QPoint(15, 14), QPoint(12, 14)},
                          NPC::Activity::Sweep, 24.0);
    ok &= require(routineNpc.heldProp() == NPC::HeldProp::None,
                  "work routines must not add detached held-object overlays");
    const QPointF routineStart = routineNpc.center();
    bool routineStayedWalkable = true;
    for (int elapsed = 0; elapsed < 12000; elapsed += 50) {
        routineNpc.update(50, map, QPointF(-1000.0, -1000.0));
        routineStayedWalkable &= !map.collidesWithBlockedTile(routineNpc.collisionRect());
    }
    ok &= require(routineStayedWalkable && routineNpc.center() != routineStart,
                  "villager routines must move while keeping their feet out of blocked terrain");

    NPC carrierNpc(QStringLiteral("Carrier Test"), QPoint(13, 13), QStringLiteral("player_male.png"),
                   QStringList{}, NPC::Role::Villager);
    carrierNpc.setRoutine({QPoint(13, 13), QPoint(14, 13)}, NPC::Activity::Carry);
    ok &= require(carrierNpc.heldProp() == NPC::HeldProp::None,
                  "carrier routines must keep the procedural prop layer disabled");
    carrierNpc.setHeldProp(NPC::HeldProp::Firewood);
    ok &= require(carrierNpc.heldProp() == NPC::HeldProp::None,
                  "explicit prop requests must not bypass the global overlay fix");

    NPC kajiPropNpc(QStringLiteral("Kaji"), QPoint(13, 13), QStringLiteral("player_male.png"),
                    QStringList{}, NPC::Role::Villager);
    kajiPropNpc.setRoutine({QPoint(13, 13), QPoint(14, 13)}, NPC::Activity::Carry);
    kajiPropNpc.setHeldProp(NPC::HeldProp::Firewood);
    ok &= require(kajiPropNpc.heldProp() == NPC::HeldProp::None,
                  "Kaji and every other NPC must reject detached held-object overlays");

    GameState personalityState;
    personalityState.completeSideQuest(QStringLiteral("area1_temple_offering"));
    NPC personalityNpc(QStringLiteral("Sani"), QPoint(12, 12), QStringLiteral("player_female.png"),
                       QStringList{QStringLiteral("Base village line")}, NPC::Role::Villager);
    const QStringList rememberedDialog = personalityNpc.dialogForState(personalityState);
    ok &= require(rememberedDialog.join(QLatin1Char(' ')).contains(QStringLiteral("Pema has stopped counting")),
                  "villagers must remember local quest outcomes in their own voice");

    AmbientAnimal routineGoat(AmbientAnimal::Kind::Goat, QPoint(18, 12),
                              {QPoint(18, 12), QPoint(20, 12), QPoint(20, 14), QPoint(18, 14)});
    bool animalStayedWalkable = true;
    for (int elapsed = 0; elapsed < 12000; elapsed += 50) {
        routineGoat.update(50, map, QPointF(-1000.0, -1000.0));
        animalStayedWalkable &= !map.collidesWithBlockedTile(routineGoat.collisionRect());
    }
    ok &= require(animalStayedWalkable,
                  "ambient animals must remain inside walkable habitats");

    Player collisionPlayer;
    collisionPlayer.resetToSpawn(map);
    const QRectF villagerBlocker = collisionPlayer.collisionRect().translated(27.0, 0.0);
    collisionPlayer.keyPress(Qt::Key_D);
    for (int elapsed = 0; elapsed < 1000; elapsed += 16) {
        collisionPlayer.update(16, map, QSize(800, 800), 1.0, {villagerBlocker});
    }
    collisionPlayer.keyRelease(Qt::Key_D);
    ok &= require(!collisionPlayer.collisionRect().intersects(villagerBlocker),
                  "the player must not pass through a moving villager collider");

    AmbientAnimal blockingCow(AmbientAnimal::Kind::Cow, QPoint(14, 14));
    Player animalCollisionPlayer;
    animalCollisionPlayer.setPositionFromTile(13, 14);
    animalCollisionPlayer.keyPress(Qt::Key_D);
    for (int elapsed = 0; elapsed < 1000; elapsed += 16) {
        animalCollisionPlayer.update(16, map, QSize(800, 800), 1.0,
                                     {blockingCow.collisionRect()});
    }
    animalCollisionPlayer.keyRelease(Qt::Key_D);
    ok &= require(!animalCollisionPlayer.collisionRect().intersects(blockingCow.collisionRect()),
                  "grounded animals must be solid dynamic blockers for the player");

    map.setFrozenShrineMap();
    const QPoint shelterTestTile(10, 10);
    const int shelterOriginal = map.tileAt(shelterTestTile.x(), shelterTestTile.y());
    map.markShelter(shelterTestTile);
    map.clearTemporaryDisasterTiles();
    ok &= require(map.tileAt(shelterTestTile.x(), shelterTestTile.y()) == shelterOriginal,
                  "temporary disaster markers must restore the exact original terrain");

    map.setVillageHeartlandMap();
    QVector<QVector<int>> beforeFlood(map.mapHeight(), QVector<int>(map.mapWidth()));
    for (int y = 0; y < map.mapHeight(); ++y) {
        for (int x = 0; x < map.mapWidth(); ++x) beforeFlood[y][x] = map.tileAt(x, y);
    }
    const int waterBefore = static_cast<int>(map.waterTiles().size());
    map.expandWaterOnce();
    ok &= require(map.waterTiles().size() > waterBefore,
                  "the flood fixture should expand onto neighboring walkable terrain");
    map.clearTemporaryDisasterTiles();
    bool floodRestored = true;
    for (int y = 0; y < map.mapHeight(); ++y) {
        for (int x = 0; x < map.mapWidth(); ++x) floodRestored &= map.tileAt(x, y) == beforeFlood[y][x];
    }
    ok &= require(floodRestored, "ending a flood must restore every converted terrain tile");

    map.setVillageHeartlandMap();
    const QPoint protectedFloodTile(10, 10);
    map.setTileAt(protectedFloodTile.x() - 1, protectedFloodTile.y(), TileMap::WaterTile);
    map.setTileAt(protectedFloodTile.x(), protectedFloodTile.y(), TileMap::GrassTile);
    const QRectF protectedFeet(protectedFloodTile.x() * TileMap::TileSize + 7,
                               protectedFloodTile.y() * TileMap::TileSize + 23, 18, 8);
    map.expandWaterOnce(protectedFeet);
    ok &= require(map.tileAt(protectedFloodTile.x(), protectedFloodTile.y()) != TileMap::WaterTile,
                  "flood expansion must never replace the terrain currently under the player's feet");

    GameState disasterState;
    disasterState.setBossNumber(16); // boss 15 has just been completed
    map.setAreaMap(5, disasterState.bossNumber());
    DisasterSystem disasters;
    disasters.maybeStartForBoss(disasterState, map);
    ok &= require(disasters.isActive() && disasterState.lastDisasterBoss() != 15,
                  "a milestone disaster must remain pending until it is actually resolved");
    disasters.reset(disasterState, map);
    disasters.maybeStartForBoss(disasterState, map);
    ok &= require(disasters.isActive(),
                  "quitting an unfinished milestone disaster must make it resume on Continue");
    disasters.stop(disasterState, map, false);
    ok &= require(disasterState.lastDisasterBoss() == 15,
                  "resolving a milestone disaster must persist its completion marker");
    disasters.maybeStartForBoss(disasterState, map);
    ok &= require(!disasters.isActive(),
                  "a resolved milestone disaster must not repeat");

    GameState storyMilestoneState;
    storyMilestoneState.setBossNumber(10);
    storyMilestoneState.recordBossSpare(storyMilestoneState.currentScriptedBossId());
    map.setAreaMap(4, 10);
    DisasterSystem storyMilestoneDisaster;
    storyMilestoneDisaster.maybeStartForBoss(storyMilestoneState, map);
    ok &= require(storyMilestoneDisaster.isActive(),
                  "the handcrafted boss-10 chapter must trigger its milestone disaster before the story jump to boss 13");

    for (int area = 1; area <= 4; ++area) {
        map.setAreaMap(area, (area - 1) * 3 + 1);
        GameState objectiveState;
        DisasterSystem objectiveDisaster;
        objectiveDisaster.forceStart(DisasterSystem::DisasterType::Earthquake, objectiveState, map);
        ok &= require(hasPathToTileType(map, TileMap::SafeZoneTile),
                      "earthquake safe zones must be reachable from the current spawn");
        objectiveDisaster.reset(objectiveState, map);
        objectiveDisaster.forceStart(DisasterSystem::DisasterType::Flood, objectiveState, map);
        ok &= require(hasPathToTileType(map, TileMap::HighGroundTile),
                      "flood high ground must be reachable from the current spawn");
        objectiveDisaster.reset(objectiveState, map);
        objectiveDisaster.forceStart(DisasterSystem::DisasterType::Blizzard, objectiveState, map);
        ok &= require(hasPathToTileType(map, TileMap::ShelterTile),
                      "blizzard shelter must be reachable from the current spawn");
        objectiveDisaster.reset(objectiveState, map);
    }

    for (int area = 1; area <= 4; ++area) {
        map.setAreaMap(area, (area - 1) * 3 + 1);
        ok &= require(!map.isBlockedTile(map.tileAt(map.spawnTile().x(), map.spawnTile().y())),
                      "handcrafted map spawn must be walkable");
        ok &= require(map.tileAt(map.exitTile().x(), map.exitTile().y()) == TileMap::ExitTile,
                      "handcrafted map must contain its exit marker");
        ok &= require(hasPathToExit(map),
                      "handcrafted map must have a walkable spawn-to-exit route");
        ok &= require(!containsTile(map, TileMap::NatureTile),
                      "handcrafted maps must not contain the old tree-icon placeholder tile");
    }

    for (int area = 1; area <= 4; ++area) {
        GameState decoratedState;
        decoratedState.setBossNumber((area - 1) * 3 + 1);
        DisasterSystem decoratedDisasters;
        OverworldScene decoratedScene(decoratedState, decoratedDisasters);
        decoratedScene.load(QString::fromUtf8(TEST_ASSETS_ROOT));
        ok &= require(decoratedScene.hasCollisionSafeSpawnToExitRoute(),
                      "every handcrafted area must keep a route after final scenery collision is applied");
        ok &= require(decoratedScene.requiredInteractionApproachesReachable(),
                      "every cave and temple doorway must retain its exact reachable front doorstep");
        QString actorProblem = decoratedScene.ambientActorCollisionProblem();
        bool actorsStayedSafe = actorProblem.isEmpty();
        for (int elapsed = 0; elapsed < 60000; elapsed += 50) {
            decoratedScene.update(50, QSize(800, 800), true);
            const QString currentProblem = decoratedScene.ambientActorCollisionProblem();
            if (actorProblem.isEmpty() && !currentProblem.isEmpty()) actorProblem = currentProblem;
            actorsStayedSafe &= currentProblem.isEmpty();
        }
        if (!actorsStayedSafe) {
            std::cerr << "Actor collision area " << area << ": "
                      << actorProblem.toStdString() << '\n';
        }
        ok &= require(actorsStayedSafe,
                      "authored villager and animal routines must stay out of final scenery collision");
    }

    // Regression for the village cave: walking toward the artwork must stop
    // at its front tile, keep the prompt visible, and allow Z to enter. This
    // previously failed because interaction used the sprite's center tile
    // while the cave collision only covered a thin strip at its base.
    qputenv("GAULEY_CAPTURE_PATH", QByteArrayLiteral("collision-regression"));
    qputenv("GAULEY_CAPTURE_PLAYER_TILE", QByteArrayLiteral("30,19"));
    {
        GameState caveState;
        caveState.setBossNumber(1);
        DisasterSystem caveDisasters;
        OverworldScene caveScene(caveState, caveDisasters);
        caveScene.load(QString::fromUtf8(TEST_ASSETS_ROOT));
        caveScene.keyPress(Qt::Key_Up);
        for (int elapsed = 0; elapsed < 2000; elapsed += 16) {
            caveScene.update(16, QSize(800, 800), true);
        }
        caveScene.keyRelease(Qt::Key_Up);
        const int feetTileY = static_cast<int>((caveScene.playerRect().bottom() - 0.5)
                                               / TileMap::TileSize);
        ok &= require(feetTileY == 19,
                      "the village cave body must stop the player at its front doorstep");
        ok &= require(caveScene.interactionText().contains(QStringLiteral("Whispering Pine Hollow")),
                      "the village cave prompt must remain visible while the player faces its blocked mouth");
        caveScene.keyPress(Qt::Key_Z);
        ok &= require(caveScene.isInsideBossSanctum(),
                      "pressing Z on the village cave doorstep must enter the sanctum");
    }
    qunsetenv("GAULEY_CAPTURE_PLAYER_TILE");
    qunsetenv("GAULEY_CAPTURE_PATH");

    for (int bossNumber : {13, 14, 25, 50}) {
        map.setAreaMap(5, bossNumber);
        ok &= require(hasPathToExit(map),
                      "procedural map must have a walkable spawn-to-exit route");
        ok &= require(!containsTile(map, TileMap::NatureTile),
                      "procedural maps must not contain the old tree-icon placeholder tile");

        GameState spiritState;
        spiritState.setBossNumber(bossNumber);
        DisasterSystem spiritDisasters;
        OverworldScene spiritScene(spiritState, spiritDisasters);
        spiritScene.load(QString::fromUtf8(TEST_ASSETS_ROOT));
        ok &= require(spiritScene.hasCollisionSafeSpawnToExitRoute()
                          && spiritScene.requiredInteractionApproachesReachable(),
                      "every tested Spirit Realm seed must keep its treasure, sanctum doorstep, and exit reachable after scenery collision");
    }

    const QStringList animalSheets{
        QStringLiteral("dog_sheet.png"), QStringLiteral("horse_sheet.png"),
        QStringLiteral("cow_sheet.png"), QStringLiteral("chicken_sheet.png"),
        QStringLiteral("bird_sheet.png"), QStringLiteral("mountain_goat_sheet.png")
    };
    for (const QString &fileName : animalSheets) {
        const QString path = QString::fromUtf8(TEST_ASSETS_ROOT)
                             + QStringLiteral("/animals/") + fileName;
        const QImage sheet(path);
        ok &= require(!sheet.isNull() && sheet.hasAlphaChannel(),
                      "animal sprite sheets must be readable transparent PNGs");
        ok &= require(sheet.width() % 4 == 0 && sheet.height() % 4 == 0,
                      "animal sprite sheets must contain an even four-by-four frame grid");
        if (sheet.isNull() || sheet.width() % 4 != 0 || sheet.height() % 4 != 0) continue;

        const int frameWidth = sheet.width() / 4;
        const int frameHeight = sheet.height() / 4;
        bool everyFrameVisible = true;
        for (int row = 0; row < 4; ++row) {
            for (int column = 0; column < 4; ++column) {
                bool hasVisiblePixel = false;
                for (int y = row * frameHeight; y < (row + 1) * frameHeight && !hasVisiblePixel; ++y) {
                    for (int x = column * frameWidth; x < (column + 1) * frameWidth; ++x) {
                        if (sheet.pixelColor(x, y).alpha() > 32) {
                            hasVisiblePixel = true;
                            break;
                        }
                    }
                }
                everyFrameVisible &= hasVisiblePixel;
            }
        }
        ok &= require(everyFrameVisible,
                      "every direction and movement cell in an animal sheet must contain artwork");
    }

    QSet<quint64> outfitFingerprints;
    for (int avatar = 0; avatar < 2; ++avatar) {
        for (int outfit = 0; outfit < 4; ++outfit) {
            const QString relativePath = characterOutfitSpriteFile(avatar, outfit);
            const QImage sheet(QString::fromUtf8(TEST_ASSETS_ROOT) + QLatin1Char('/') + relativePath);
            const QPixmap customized = loadCharacterAppearance(QString::fromUtf8(TEST_ASSETS_ROOT),
                                                                avatar, 2, outfit, 3);
            ok &= require(!sheet.isNull() && sheet.hasAlphaChannel()
                              && sheet.size() == QSize(1024, 1024),
                          "every avatar/outfit choice must have its own readable 1024px transparent PNG");
            ok &= require(!customized.isNull() && customized.size() == QSize(1024, 1024),
                          "the runtime appearance loader must resolve every outfit PNG");
            if (sheet.isNull()) continue;
            ok &= require(sheet.width() % 4 == 0 && sheet.height() % 4 == 0,
                          "every outfit PNG must preserve the four-by-four movement grid");

            quint64 fingerprint = 1469598103934665603ULL;
            for (int y = 0; y < sheet.height(); y += 17) {
                for (int x = 0; x < sheet.width(); x += 17) {
                    fingerprint ^= static_cast<quint64>(sheet.pixel(x, y));
                    fingerprint *= 1099511628211ULL;
                }
            }
            outfitFingerprints.insert(fingerprint);

            const int frameWidth = sheet.width() / 4;
            const int frameHeight = sheet.height() / 4;
            for (int row = 0; row < 4; ++row) {
                QVector<int> headCenters;
                QVector<int> baselines;
                for (int column = 0; column < 4; ++column) {
                    bool visible = false;
                    int left = frameWidth;
                    int right = -1;
                    int top = frameHeight;
                    int bottom = -1;
                    for (int y = row * frameHeight; y < (row + 1) * frameHeight; ++y) {
                        for (int x = column * frameWidth; x < (column + 1) * frameWidth; ++x) {
                            if (sheet.pixelColor(x, y).alpha() <= 32) continue;
                            visible = true;
                            const int localX = x - column * frameWidth;
                            const int localY = y - row * frameHeight;
                            left = qMin(left, localX);
                            right = qMax(right, localX);
                            top = qMin(top, localY);
                            bottom = qMax(bottom, localY);
                        }
                    }
                    ok &= require(visible, "every outfit sheet cell must contain its movement frame");
                    if (!visible) continue;

                    ok &= require(left >= 4 && right < frameWidth - 4
                                      && top >= 4 && bottom < frameHeight - 4,
                                  "outfit movement frames must not clip against cell boundaries");
                    baselines.append(bottom);

                    const int headBottom = top + qMax(1, qRound((bottom - top + 1) * 0.34));
                    int headLeft = frameWidth;
                    int headRight = -1;
                    for (int localY = top; localY < headBottom; ++localY) {
                        for (int localX = left; localX <= right; ++localX) {
                            const int x = column * frameWidth + localX;
                            const int y = row * frameHeight + localY;
                            if (sheet.pixelColor(x, y).alpha() <= 32) continue;
                            headLeft = qMin(headLeft, localX);
                            headRight = qMax(headRight, localX);
                        }
                    }
                    if (headRight >= headLeft) headCenters.append((headLeft + headRight) / 2);
                }
                if (headCenters.size() == 4) {
                    const auto range = std::minmax_element(headCenters.cbegin(), headCenters.cend());
                    ok &= require(*range.second - *range.first <= 8,
                                  "outfit animation frames must keep a stable upper-body anchor");
                }
                if (baselines.size() == 4) {
                    const auto range = std::minmax_element(baselines.cbegin(), baselines.cend());
                    ok &= require(*range.second - *range.first <= 2,
                                  "outfit animation frames must keep a stable foot baseline");
                }
            }
        }
    }
    ok &= require(outfitFingerprints.size() == 8,
                  "outfit choices must be distinct PNG artwork rather than runtime hue variants");

    int pngCount = 0;
    QDirIterator assets(QString::fromUtf8(TEST_ASSETS_ROOT),
                        QStringList{QStringLiteral("*.png")},
                        QDir::Files,
                        QDirIterator::Subdirectories);
    while (assets.hasNext()) {
        const QString path = assets.next();
        QImageReader reader(path);
        ok &= require(reader.canRead(), "every PNG asset must be readable by Qt");
        ok &= require(reader.size().isValid(), "every PNG asset must have valid dimensions");
        ++pngCount;
    }
    ok &= require(pngCount >= 50, "the packaged visual asset library should be present");

    const QStringList audioFiles{
        QStringLiteral("music/village.mp3"), QStringLiteral("music/battle.mp3"),
        QStringLiteral("music/boss.mp3"), QStringLiteral("sfx/step.wav"),
        QStringLiteral("sfx/hit.wav"), QStringLiteral("sfx/heal.wav"),
        QStringLiteral("sfx/bell.wav")
    };
    for (const QString &relativePath : audioFiles) {
        const QFileInfo audio(QString::fromUtf8(TEST_ASSETS_ROOT) + QLatin1Char('/') + relativePath);
        ok &= require(audio.isFile() && audio.size() > 44,
                      "required audio assets must exist and contain data");
    }

    const QString cinzelPath = QString::fromUtf8(TEST_ASSETS_ROOT)
                               + QStringLiteral("/fonts/Cinzel-Variable.ttf");
    const QFileInfo cinzelLicense(QString::fromUtf8(TEST_ASSETS_ROOT)
                                  + QStringLiteral("/fonts/OFL-Cinzel.txt"));
    const int cinzelFontId = QFontDatabase::addApplicationFont(cinzelPath);
    ok &= require(cinzelFontId >= 0 && QFontDatabase::applicationFontFamilies(cinzelFontId).contains(QStringLiteral("Cinzel")),
                  "the bundled Cinzel display font must load through Qt");
    ok &= require(cinzelLicense.isFile() && cinzelLicense.size() > 1000,
                  "the bundled Cinzel font must include its OFL license");

    return ok ? 0 : 1;
}
