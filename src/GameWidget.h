/*
    GameWidget.h
    Central game widget for Gauley Ko Byatha.
    This version fixes fullscreen scaling, mouse input, menu background,
    Continue behavior, and UI drawing at a stable 800x600 virtual resolution.
*/

#ifndef GAMEWIDGET_H
#define GAMEWIDGET_H

#include "AudioSystem.h"
#include "BattleSystem.h"
#include "DialogSystem.h"
#include "GameState.h"
#include "InfiniteProgression.h"
#include "OverworldScene.h"

#include <QElapsedTimer>
#include <QMap>
#include <QPixmap>
#include <QPoint>
#include <QRect>
#include <QString>
#include <QTimer>
#include <QWidget>

class QKeyEvent;
class QMouseEvent;
class QPaintEvent;
class QPainter;

class GameWidget : public QWidget
{
    Q_OBJECT

public:
    explicit GameWidget(QWidget *parent = nullptr);
    ~GameWidget() override = default;

protected:
    void paintEvent(QPaintEvent *event) override;
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;

private:
    enum class SceneMode
    {
        MainMenu,
        NewGameConfirmation,
        CharacterCreator,
        Overworld,
        Battle,
        BossOutro,
        GameOver,
        Settings
    };

    enum class TransitionPhase
    {
        None,
        FadeOut,
        FadeIn
    };

    static constexpr int WindowWidth = 800;
    static constexpr int WindowHeight = 600;

    QTimer m_timer;
    QElapsedTimer m_elapsedTimer;
    QString m_assetsRootPath;
    QString m_saveFolderPath;
    QPixmap m_menuBackground;

    GameState m_gameState;
    InfiniteProgression m_progression;
    OverworldScene m_overworldScene;
    BattleSystem m_battleSystem;
    DialogSystem m_dialogSystem;
    AudioSystem m_audioSystem;

    SceneMode m_sceneMode;
    SceneMode m_transitionTarget;
    TransitionPhase m_transitionPhase;
    int m_transitionMs;
    int m_playtimeMs;
    int m_uiAnimationMs;
    int m_menuIndex;
    int m_settingsIndex;
    int m_musicVolumePercent;
    int m_sfxVolumePercent;
    int m_gameOverIndex;
    int m_newGameConfirmIndex;
    int m_bossOutroMs;
    int m_bossOutroBossNumber;
    int m_bossOutroChapter;
    int m_damageShakeMs;
    bool m_bossOutroSpared;
    QString m_bossOutroName;
    QString m_bossOutroResultLine;
    QPixmap m_bossOutroBackground;
    QString m_existingProgressSummary;
    bool m_pendingBattleScripted;
    bool m_pendingDungeonMiniboss;
    bool m_questJournalOpen;
    bool m_mapTravelActive;
    bool m_mapTravelSwitched;
    int m_mapTravelMs;
    QString m_mapTravelFrom;
    QString m_mapTravelTo;
    QStringList m_mapTravelLines;

    int m_creatorIndex;
    QString m_creatorNameDraft;
    int m_creatorAvatarIndex;
    int m_creatorSkinIndex;
    int m_creatorOutfitIndex;
    int m_creatorHairIndex;
    QMap<QString, QPixmap> m_characterPreviewCache;

    void tick();
    void updateSystems(int deltaMs);

    void drawGameWorld(QPainter &painter);
    void drawMainMenu(QPainter &painter);
    void drawNewGameConfirmation(QPainter &painter);
    void drawCharacterCreator(QPainter &painter);
    void drawSettings(QPainter &painter);
    void drawGameOver(QPainter &painter);
    void drawBossOutro(QPainter &painter);
    void drawDayNightTint(QPainter &painter);
    void drawFade(QPainter &painter);
    void drawQuestJournal(QPainter &painter);
    void drawMapTravelClouds(QPainter &painter);
    void drawMenuBackground(QPainter &painter, bool darkOverlay);
    void drawCharacterPreview(QPainter &painter, const QRect &rect, int avatarIndex, int skinIndex, int outfitIndex, int hairIndex);
    void drawPanel(QPainter &painter, const QRect &rect, int alpha = 210);
    void drawMenuButton(QPainter &painter, const QRect &rect, const QString &text, bool selected,
                        const QString &subText = QString(), int titlePointSize = -1);

    void startNewGame();
    void applyNewGameConfirmation();
    void startNewGamePlus();
    void continueGame();
    void openCharacterCreatorForNewGame();
    void applyCharacterCreatorAndStart();
    void syncCreatorFromState();
    void startTransition(SceneMode target);
    void finishTransitionSwitch();
    void requestBattle(bool scriptedBossBattle, bool dungeonMinibossBattle = false);
    void finishBattleIfNeeded();
    void beginBossOutro();
    void finishBossOutro();
    void returnToOverworldAfterBattle();
    void goToGameOver();
    void continueFromCurrentArea();
    void saveMemory();
    void routeOverworldRequests();
    void beginMapTravel(const MapTravelRequest &request);
    void playQueuedSounds();
    void handleCharacterCreatorKey(QKeyEvent *event);

    void loadMenuBackground();
    void toggleFullscreen();
    void enterSmallWindowMode();
    QRect scaledGameRect() const;
    QPoint screenToGamePoint(const QPoint &screenPoint) const;

    void handleMouseAt(const QPoint &gamePoint, bool clicked);
    QRect mainMenuButtonRect(int index) const;
    QRect newGameConfirmButtonRect(int index) const;
    QRect creatorRowRect(int index) const;
    QRect settingsRowRect(int index) const;
    QRect settingsBackButtonRect() const;
    QRect gameOverButtonRect(int index) const;
    void adjustSelectedSetting(int delta);
};

#endif // GAMEWIDGET_H
