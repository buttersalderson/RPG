/*
    OverworldScene.h
    Owns the tile map, player, NPCs, and area progression.
*/
#ifndef OVERWORLDSCENE_H
#define OVERWORLDSCENE_H
#include "AmbientAnimal.h"
#include "NPC.h"
#include "Player.h"
#include "TileMap.h"
#include <QHash>
#include <QPixmap>
#include <QPointF>
#include <QRect>
#include <QString>
#include <QStringList>
#include <QVector>
class GameState;
class QPainter;
class QSize;
struct DialogRequest
{
    bool valid = false;
    QString speaker;
    QStringList lines;
    QString portraitFile;
    QString npcName;
};
struct BattleRequest
{
    bool valid = false;
    bool scriptedBossBattle = false;
    bool dungeonMinibossBattle = false;
};
struct MapTravelRequest
{
    bool valid = false;
    QString fromArea;
    QString toArea;
    QStringList lines;
};
class OverworldScene
{
public:
    explicit OverworldScene(GameState &state);
    void load(const QString &assetsRootPath);
    void reloadAreaFromState();
    void update(int deltaMs, const QSize &viewportSize, bool inputAllowed);
    void draw(QPainter &painter, const QSize &viewportSize) const;
    void keyPress(int key);
    void keyRelease(int key);
    void resetPlayerToCurrentAreaStart();
    void resetTransientState();
    void resumeAfterBattle(bool scriptedBossDefeated, bool dungeonMinibossDefeated = false,
                           bool battleSpared = false);
    DialogRequest consumeDialogRequest();
    BattleRequest consumeBattleRequest();
    MapTravelRequest consumeMapTravelRequest();
    bool consumeStepSoundRequest();
    bool consumeBellSoundRequest();
    QPointF playerCenter() const;
    QRectF playerRect() const;
    QPointF cameraOffset() const;
    QString areaName() const;
    QString interactionText() const;
    bool isInsideTemple() const;
    bool isInsideDungeon() const;
    bool isInsideBossSanctum() const;
    bool hasCollisionSafeSpawnToExitRoute() const;
    bool ambientActorsAreCollisionSafe() const;
    QString ambientActorCollisionProblem() const;
    bool requiredInteractionApproachesReachable() const;
    void leaveTemple();
    void leaveDungeon();
    void leaveBossSanctum();

    // Call this from the battle scene after a scripted guardian victory so
    // the sanctum closes and the route to the next area can open.
    void notifyBossDefeated();

private:
    struct SpritePlacement
    {
        QString key;
        QPoint tile;
        QSize sizeTiles;
        QPoint pixelOffset;
    };
    struct TownZone
    {
        QString name;
        QRect tileBounds;
    };
    GameState &m_state;
    QString m_assetsRootPath;
    TileMap m_tileMap;
    Player m_player;
    QVector<NPC> m_npcs;
    QVector<AmbientAnimal> m_animals;
    QHash<QString, QPixmap> m_worldSprites;
    QHash<QString, QString> m_worldSpriteSources;
    QVector<SpritePlacement> m_areaPlacements;
    int m_loadedAreaNumber;
    int m_loadedBossNumber;
    DialogRequest m_pendingDialog;
    BattleRequest m_pendingBattle;
    MapTravelRequest m_pendingMapTravel;
    int m_bellCooldownMs;
    int m_cloudScrollPx;
    bool m_bellSoundRequested;
    bool m_insideTemple;
    bool m_insideDungeon;
    bool m_insideBossSanctum;
    bool m_bossChallengeDelivered;
    bool m_dungeonSwitchActive;
    int m_sanctumAnimationMs;
    QString m_currentTownName;
    int m_townBannerMs;
    void loadWorldSprite(const QString &key, const QString &relativePath);
    void rebuildNpcs();
    void rebuildAmbientLife();
    int nearestNpcIndex(double rangePixels) const;
    int nearestAnimalIndex(double rangePixels) const;
    QVector<TownZone> townZonesForArea() const;
    void updateTownPresence(int deltaMs);
    const QVector<SpritePlacement> &placementsForArea() const;
    QVector<SpritePlacement> buildPlacementsForArea() const;
    void appendBiomeDecorations(QVector<SpritePlacement> &placements) const;
    QRect placementWorldTarget(const SpritePlacement &placement) const;
    QPoint placementFrontApproachTile(const SpritePlacement &placement) const;
    void drawClouds(QPainter &painter, const QSize &viewportSize) const;
    void applyDecorationCollision();
    void clearInteractionArea(const QPoint &center, int radius);
    void warnIfSpawnToExitRouteBlocked() const;
    void drawHud(QPainter &painter, const QSize &viewportSize) const;
    void drawInteractionBubble(QPainter &painter, const QSize &viewportSize) const;
    void drawKarmaTint(QPainter &painter, const QSize &viewportSize) const;
    void drawTempleInterior(QPainter &painter, const QSize &viewportSize) const;
    void drawQuestObjects(QPainter &painter) const;
    void drawDungeonInterior(QPainter &painter, const QSize &viewportSize) const;
    void drawBossSanctum(QPainter &painter, const QSize &viewportSize) const;
    void interactWithNearestNpc();
    bool nearGaneshTempleEntrance() const;
    bool nearTempleOffering() const;
    bool nearDungeonEntrance() const;
    bool nearBossSanctumEntrance() const;
    bool nearSpiritTreasure() const;
    bool nearRegionalQuestObject() const;
    bool playerIsOnApproachTile(const QPoint &tile) const;
    QPointF regionalQuestObjectPosition() const;
    QPoint ganeshTempleEntranceTile() const;
    QPoint bossSanctumEntranceTile() const;
    QPoint dungeonEntranceTile() const;
    QString bossSanctumName() const;
    void enterGaneshTemple();
    void purchaseTempleUpgrade(const QString &path);
    void cycleEquippedRelic();
    void collectTempleOffering();
    void interactWithPema(const NPC &npc);
    void interactWithYoungMonk(const NPC &npc);
    void enterDungeon();
    void enterBossSanctum();
    void confrontBossInSanctum();
    QString currentDungeonId() const;
    void rewardDungeonClear(bool spared);
    void collectSpiritTreasure();
    void collectRegionalQuestObject();
    void interactWithRegionalQuestGiver(const NPC &npc);
    QString regionalQuestId() const;
    QString bossPreparationQuestId() const;
    bool bossPreparationReady() const;
    QString bossPreparationUtilityName() const;
    QStringList bossPreparationHint() const;
    bool hasLivingBoss() const;
    void checkExitTile();
};
#endif // OVERWORLDSCENE_H
