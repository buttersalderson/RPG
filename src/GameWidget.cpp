/*
    GameWidget.cpp
    Fixed version for Gauley Ko Byatha.

    Fixes:
    - Real fullscreen scaling using an internal 800x600 virtual canvas.
    - Correct mouse coordinate conversion in fullscreen/windowed modes.
    - Better menu/UI background using assets/ui/menu_background.png.
    - Continue button now shows a helpful message if no save exists.
    - Removed broken WindowWindowWidth / target.WindowWidth / rect.WindowWidth typos.
*/

#include "GameWidget.h"
#include "BossCatalog.h"
#include "CharacterAppearance.h"

#include <QApplication>
#include <QColor>
#include <QCoreApplication>
#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFont>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLinearGradient>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QPointF>
#include <QPolygon>
#include <QRadialGradient>
#include <QScreen>
#include <QSettings>
#include <QStandardPaths>
#include <QStringList>
#include <QVector>
#include <QMap>
#include <QtGlobal>
#include <QtMath>

namespace
{
QStringList avatarNames()
{
    return QStringList{QStringLiteral("Topi Traveler"), QStringLiteral("Sari Traveler")};
}

QStringList skinNames()
{
    return QStringList{
        QStringLiteral("Warm"),
        QStringLiteral("Tan"),
        QStringLiteral("Deep"),
        QStringLiteral("Light")
    };
}

QStringList outfitNames()
{
    return QStringList{
        QStringLiteral("Marigold Daura"),
        QStringLiteral("Forest Patuka"),
        QStringLiteral("Himal Blue"),
        QStringLiteral("Festival Red")
    };
}

QStringList hairNames()
{
    return QStringList{
        QStringLiteral("Ebony"),
        QStringLiteral("Black"),
        QStringLiteral("Chestnut"),
        QStringLiteral("Walnut")
    };
}

QString bossBackgroundFile(const QString &idPrefix)
{
    if (idPrefix.startsWith(QStringLiteral("bhulu"))) return QStringLiteral("bhulu_forest.png");
    if (idPrefix.startsWith(QStringLiteral("setok"))) return QStringLiteral("setok_gale_pass.png");
    if (idPrefix.startsWith(QStringLiteral("lemlema"))) return QStringLiteral("lemlema_crowroot_shrine.png");
    if (idPrefix.startsWith(QStringLiteral("kiri"))) return QStringLiteral("kiri_memory_peak.png");
    if (idPrefix.startsWith(QStringLiteral("khyaak"))) return QStringLiteral("khyaak_ember_cavern.png");
    if (idPrefix.startsWith(QStringLiteral("pahiro"))) return QStringLiteral("pahiro_stone_chamber.png");
    if (idPrefix.startsWith(QStringLiteral("kaalo"))) return QStringLiteral("kaalo_shadow_sanctuary.png");
    return QStringLiteral("simsime_frozen_sanctuary.png");
}

QFont soulFont(int pointSize, int weight = QFont::Normal, double tracking = 0.0)
{
    QFont font(QStringLiteral("Cinzel"), pointSize, weight);
    font.setStyleHint(QFont::Serif);
    font.setStyleStrategy(QFont::PreferAntialias);
    if (tracking != 0.0) font.setLetterSpacing(QFont::AbsoluteSpacing, tracking);
    return font;
}

QString writableSaveFolder()
{
    const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (!appData.isEmpty() && QDir().mkpath(appData)) return appData;
    // Portable/development fallback. Installed builds normally use AppData so
    // saving does not depend on write permission beside the executable.
    return QCoreApplication::applicationDirPath();
}

void drawParchmentSheet(QPainter &painter, const QRect &rect)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 110));
    painter.drawRoundedRect(rect.translated(0, 13).adjusted(-9, -8, 9, 11), 8, 8);

    QLinearGradient paper(rect.topLeft(), rect.bottomRight());
    paper.setColorAt(0.0, QColor(218, 193, 138));
    paper.setColorAt(0.16, QColor(250, 235, 188));
    paper.setColorAt(0.62, QColor(243, 225, 177));
    paper.setColorAt(1.0, QColor(196, 160, 99));
    painter.setBrush(paper);
    painter.setPen(QPen(QColor(88, 53, 25, 230), 2));
    painter.drawRoundedRect(rect, 7, 7);

    QRadialGradient age(rect.center(), rect.width() * 0.68);
    age.setColorAt(0.0, QColor(255, 255, 231, 30));
    age.setColorAt(0.7, QColor(108, 62, 23, 7));
    age.setColorAt(1.0, QColor(58, 31, 12, 74));
    painter.setPen(Qt::NoPen);
    painter.setBrush(age);
    painter.drawRoundedRect(rect.adjusted(3, 3, -3, -3), 5, 5);

    for (int i = 0; i < 72; ++i) {
        const int x = rect.left() + 11 + ((i * 97 + 13) % qMax(1, rect.width() - 22));
        const int y = rect.top() + 11 + ((i * 53 + 31) % qMax(1, rect.height() - 22));
        painter.setBrush(QColor(86, 50, 18, 4 + (i % 5)));
        painter.drawEllipse(QPoint(x, y), 2 + (i % 4), 1 + (i % 2));
    }
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(122, 77, 34, 130), 1));
    painter.drawRoundedRect(rect.adjusted(9, 9, -9, -9), 3, 3);
    painter.restore();
}

}

GameWidget::GameWidget(QWidget *parent)
    : QWidget(parent),
      m_assetsRootPath(QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("assets"))),
      m_saveFolderPath(writableSaveFolder()),
      m_overworldScene(m_gameState),
      m_battleSystem(m_gameState),
      m_sceneMode(SceneMode::MainMenu),
      m_transitionTarget(SceneMode::MainMenu),
      m_transitionPhase(TransitionPhase::None),
      m_transitionMs(0),
      m_playtimeMs(0),
      m_uiAnimationMs(0),
      m_menuIndex(0),
      m_settingsIndex(0),
      m_musicVolumePercent(70),
      m_sfxVolumePercent(75),
      m_gameOverIndex(0),
      m_newGameConfirmIndex(0),
      m_bossOutroMs(0),
      m_bossOutroBossNumber(1),
      m_bossOutroChapter(1),
      m_damageShakeMs(0),
      m_bossOutroSpared(false),
      m_pendingBattleScripted(false),
      m_pendingDungeonMiniboss(false),
      m_questJournalOpen(false),
      m_mapTravelActive(false),
      m_mapTravelSwitched(false),
      m_mapTravelMs(0),
      m_creatorIndex(0),
      m_creatorNameDraft(QStringLiteral("Asha")),
      m_creatorAvatarIndex(0),
      m_creatorSkinIndex(0),
      m_creatorOutfitIndex(0),
      m_creatorHairIndex(0)
{
    setMinimumSize(WindowWidth, WindowHeight);
    resize(WindowWidth, WindowHeight);
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setAttribute(Qt::WA_OpaquePaintEvent, true);

    // Preserve journeys from portable builds that stored their save beside
    // the executable. Copy once; never overwrite a newer AppData save.
    const QString legacySave = QDir(QCoreApplication::applicationDirPath())
                                   .filePath(QStringLiteral("world_remembers.json"));
    const QString currentSave = QDir(m_saveFolderPath).filePath(QStringLiteral("world_remembers.json"));
    if (QFileInfo(legacySave).absoluteFilePath() != QFileInfo(currentSave).absoluteFilePath()
        && QFile::exists(legacySave) && !QFile::exists(currentSave)
        && !QFile::copy(legacySave, currentSave)) {
        qWarning() << "Could not migrate legacy save to" << currentSave;
    }

    loadMenuBackground();

    QSettings preferences;
    m_musicVolumePercent = qBound(0, preferences.value(QStringLiteral("audio/musicPercent"), 70).toInt(), 100);
    m_sfxVolumePercent = qBound(0, preferences.value(QStringLiteral("audio/sfxPercent"), 75).toInt(), 100);
    m_audioSystem.setMusicVolume(m_musicVolumePercent / 100.0);
    m_audioSystem.setSfxVolume(m_sfxVolumePercent / 100.0);
    m_overworldScene.load(m_assetsRootPath);
    m_battleSystem.load(m_assetsRootPath);
    m_dialogSystem.load(m_assetsRootPath);
    m_audioSystem.load(m_assetsRootPath);
    syncCreatorFromState();

    connect(&m_timer, &QTimer::timeout, this, &GameWidget::tick);
    m_elapsedTimer.start();
    m_timer.start(16);
}

void GameWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing, true);
    // Keep pixel-art tiles/characters crisp. SmoothPixmapTransform was making
    // assets blurry and causing visible seams at fullscreen scale.
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);

    // Real window background. This becomes clean letterboxing in fullscreen.
    painter.fillRect(rect(), Qt::black);

    const QRect target = scaledGameRect();
    const double scale = static_cast<double>(target.width()) / static_cast<double>(WindowWidth);

    painter.save();
    painter.translate(target.x(), target.y());
    painter.scale(scale, scale);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
    painter.setClipRect(QRect(0, 0, WindowWidth, WindowHeight));
    drawGameWorld(painter);
    painter.restore();
}

void GameWidget::keyPressEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) {
        QWidget::keyPressEvent(event);
        return;
    }

    const int key = event->key();

    if (key == Qt::Key_F11 ||
        (key == Qt::Key_Return && event->modifiers().testFlag(Qt::AltModifier))) {
        toggleFullscreen();
        return;
    }

    if (key == Qt::Key_F10) {
        enterSmallWindowMode();
        return;
    }

    if (m_transitionPhase != TransitionPhase::None) {
        return;
    }

    if (m_mapTravelActive) {
        return;
    }

    if (m_dialogSystem.isActive()) {
        if (key == Qt::Key_Z || key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Space) {
            m_dialogSystem.handleAdvanceKey();
        }
        return;
    }

    if (m_sceneMode == SceneMode::MainMenu) {
        if (key == Qt::Key_Up || key == Qt::Key_W) {
            m_menuIndex = (m_menuIndex + 4) % 5;
        } else if (key == Qt::Key_Down || key == Qt::Key_S) {
            m_menuIndex = (m_menuIndex + 1) % 5;
        } else if (key == Qt::Key_Z || key == Qt::Key_Return || key == Qt::Key_Enter) {
            if (m_menuIndex == 0) {
                startNewGame();
            } else if (m_menuIndex == 1) {
                continueGame();
            } else if (m_menuIndex == 2) {
                startNewGamePlus();
            } else if (m_menuIndex == 3) {
                m_sceneMode = SceneMode::Settings;
            } else {
                QApplication::quit();
            }
        }
        return;
    }

    if (m_sceneMode == SceneMode::NewGameConfirmation) {
        if (key == Qt::Key_Up || key == Qt::Key_W || key == Qt::Key_Down || key == Qt::Key_S) {
            m_newGameConfirmIndex = 1 - m_newGameConfirmIndex;
        } else if (key == Qt::Key_Escape) {
            m_newGameConfirmIndex = 0;
            m_sceneMode = SceneMode::MainMenu;
        } else if (key == Qt::Key_Z || key == Qt::Key_Return || key == Qt::Key_Enter) {
            applyNewGameConfirmation();
        }
        return;
    }

    if (m_sceneMode == SceneMode::CharacterCreator) {
        handleCharacterCreatorKey(event);
        return;
    }

    if (m_sceneMode == SceneMode::Settings) {
        if (key == Qt::Key_Escape) {
            m_sceneMode = SceneMode::MainMenu;
        } else if (key == Qt::Key_Up || key == Qt::Key_W) {
            m_settingsIndex = (m_settingsIndex + 2) % 3;
        } else if (key == Qt::Key_Down || key == Qt::Key_S) {
            m_settingsIndex = (m_settingsIndex + 1) % 3;
        } else if (key == Qt::Key_Left || key == Qt::Key_A) {
            adjustSelectedSetting(-10);
        } else if (key == Qt::Key_Right || key == Qt::Key_D) {
            adjustSelectedSetting(10);
        } else if (key == Qt::Key_Z || key == Qt::Key_Return || key == Qt::Key_Enter) {
            if (m_settingsIndex == 2) m_sceneMode = SceneMode::MainMenu;
            else adjustSelectedSetting(10);
        }
        return;
    }

    if (m_sceneMode == SceneMode::BossOutro) {
        if (m_bossOutroMs >= 900
            && (key == Qt::Key_Z || key == Qt::Key_Return || key == Qt::Key_Enter
                || key == Qt::Key_Space)) {
            finishBossOutro();
        }
        return;
    }

    if (m_sceneMode == SceneMode::GameOver) {
        if (key == Qt::Key_Up || key == Qt::Key_W || key == Qt::Key_Down || key == Qt::Key_S) {
            m_gameOverIndex = 1 - m_gameOverIndex;
        } else if (key == Qt::Key_Z || key == Qt::Key_Return || key == Qt::Key_Enter) {
            if (m_gameOverIndex == 0) {
                continueFromCurrentArea();
            } else {
                m_sceneMode = SceneMode::MainMenu;
            }
        }
        return;
    }

    if (m_sceneMode == SceneMode::Overworld) {
        if (m_questJournalOpen) {
            if (key == Qt::Key_Q || key == Qt::Key_Escape) {
                m_questJournalOpen = false;
            }
            return;
        }
        if (key == Qt::Key_Q) {
            m_questJournalOpen = true;
            return;
        }
        if (key == Qt::Key_Escape) {
            if (m_overworldScene.isInsideTemple()) {
                m_overworldScene.leaveTemple();
                return;
            }
            if (m_overworldScene.isInsideDungeon()) {
                m_overworldScene.leaveDungeon();
                return;
            }
            if (m_overworldScene.isInsideBossSanctum()) {
                m_overworldScene.leaveBossSanctum();
                return;
            }
            saveMemory();
            m_sceneMode = SceneMode::MainMenu;
            return;
        }
        m_overworldScene.keyPress(key);
        routeOverworldRequests();
        return;
    }

    if (m_sceneMode == SceneMode::Battle) {
        m_battleSystem.keyPress(key);
    }
}

void GameWidget::keyReleaseEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) {
        QWidget::keyReleaseEvent(event);
        return;
    }

    if (m_sceneMode == SceneMode::Overworld) {
        m_overworldScene.keyRelease(event->key());
    } else if (m_sceneMode == SceneMode::Battle) {
        m_battleSystem.keyRelease(event->key());
    }
}

void GameWidget::mouseMoveEvent(QMouseEvent *event)
{
    handleMouseAt(screenToGamePoint(event->pos()), false);
}

void GameWidget::mousePressEvent(QMouseEvent *event)
{
    setFocus();
    if (event->button() == Qt::LeftButton) {
        handleMouseAt(screenToGamePoint(event->pos()), true);
    }
}

void GameWidget::mouseReleaseEvent(QMouseEvent *event)
{
    Q_UNUSED(event);
}

void GameWidget::tick()
{
    const int deltaMs = qBound(1, static_cast<int>(m_elapsedTimer.restart()), 50);
    updateSystems(deltaMs);
    update();
}

void GameWidget::updateSystems(int deltaMs)
{
    m_uiAnimationMs += deltaMs;
    m_audioSystem.update(deltaMs);
    m_dialogSystem.update(deltaMs);
    m_damageShakeMs = qMax(0, m_damageShakeMs - deltaMs);

    if (m_mapTravelActive) {
        m_mapTravelMs += deltaMs;
        if (!m_mapTravelSwitched && m_mapTravelMs >= 720) {
            // Change maps only after the clouds have covered the old scene.
            m_overworldScene.reloadAreaFromState();
            m_mapTravelSwitched = true;
            saveMemory();
        }
        if (m_mapTravelMs >= 1950) {
            m_mapTravelActive = false;
            m_mapTravelSwitched = false;
            m_mapTravelMs = 0;
            m_dialogSystem.startDialog(QStringLiteral("Mountain Trail"), m_mapTravelLines,
                                       QStringLiteral("young_monk.png"));
        }
    }

    if (m_transitionPhase != TransitionPhase::None) {
        m_transitionMs += deltaMs;
        if (m_transitionMs >= 300) {
            if (m_transitionPhase == TransitionPhase::FadeOut) {
                finishTransitionSwitch();
                m_transitionPhase = TransitionPhase::FadeIn;
                m_transitionMs = 0;
            } else {
                m_transitionPhase = TransitionPhase::None;
                m_transitionMs = 0;
            }
        }
    }

    if (!m_dialogSystem.isActive() && m_transitionPhase == TransitionPhase::None && !m_mapTravelActive) {
        if (m_sceneMode == SceneMode::Overworld && !m_questJournalOpen) {
            m_playtimeMs += deltaMs;
            m_overworldScene.update(deltaMs, QSize(WindowWidth, WindowHeight), true);
            routeOverworldRequests();
        } else if (m_sceneMode == SceneMode::Battle) {
            m_battleSystem.update(deltaMs);
            finishBattleIfNeeded();
        } else if (m_sceneMode == SceneMode::BossOutro) {
            m_bossOutroMs += deltaMs;
            if (m_bossOutroMs >= 6500) finishBossOutro();
        }
    }

    if (m_sceneMode != SceneMode::MainMenu &&
        m_sceneMode != SceneMode::NewGameConfirmation &&
        m_sceneMode != SceneMode::CharacterCreator &&
        m_sceneMode != SceneMode::GameOver &&
        m_gameState.isPlayerDefeated()) {
        goToGameOver();
    }

    playQueuedSounds();
}

void GameWidget::drawGameWorld(QPainter &painter)
{
    const QSize gameSize(WindowWidth, WindowHeight);

    painter.save();
    int shakeOffset = 0;
    if (m_damageShakeMs > 0) {
        shakeOffset += (m_damageShakeMs / 40) % 2 == 0 ? 3 : -3;
    }
    painter.translate(shakeOffset, 0);

    if (m_sceneMode == SceneMode::MainMenu) {
        drawMainMenu(painter);
    } else if (m_sceneMode == SceneMode::NewGameConfirmation) {
        drawNewGameConfirmation(painter);
    } else if (m_sceneMode == SceneMode::CharacterCreator) {
        drawCharacterCreator(painter);
    } else if (m_sceneMode == SceneMode::Settings) {
        drawSettings(painter);
    } else if (m_sceneMode == SceneMode::Overworld) {
        m_overworldScene.draw(painter, gameSize);
        if (!m_overworldScene.isInsideTemple() && !m_overworldScene.isInsideDungeon()
            && !m_overworldScene.isInsideBossSanctum()) {
            drawDayNightTint(painter);
        }
        if (m_questJournalOpen) drawQuestJournal(painter);
    } else if (m_sceneMode == SceneMode::Battle) {
        m_battleSystem.draw(painter, gameSize);
    } else if (m_sceneMode == SceneMode::BossOutro) {
        drawBossOutro(painter);
    } else if (m_sceneMode == SceneMode::GameOver) {
        drawGameOver(painter);
    }

    painter.restore();

    // Dialog, travel, and fade overlays stay anchored to the viewport even
    // while the world shakes from an impact or earthquake.
    m_dialogSystem.draw(painter, gameSize);
    drawMapTravelClouds(painter);
    drawFade(painter);
}

void GameWidget::drawMapTravelClouds(QPainter &painter)
{
    if (!m_mapTravelActive) return;
    double cover = 1.0;
    if (m_mapTravelMs < 720) cover = m_mapTravelMs / 720.0;
    else if (m_mapTravelMs > 980) cover = 1.0 - (m_mapTravelMs - 980) / 970.0;
    cover = qBound(0.0, cover, 1.0);

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    const int veilAlpha = static_cast<int>(235.0 * qPow(cover, 1.55));
    QLinearGradient veil(0, 0, 0, WindowHeight);
    veil.setColorAt(0.0, QColor(194, 216, 235, veilAlpha));
    veil.setColorAt(0.55, QColor(235, 241, 242, qMin(255, veilAlpha + 12)));
    veil.setColorAt(1.0, QColor(160, 186, 211, veilAlpha));
    painter.fillRect(QRect(0, 0, WindowWidth, WindowHeight), veil);

    const int slide = static_cast<int>(cover * 510.0);
    const QColor cloudBright(249, 250, 244, 245);
    const QColor cloudShade(184, 205, 220, 225);
    for (int side = 0; side < 2; ++side) {
        const int baseX = side == 0 ? -500 + slide : WindowWidth + 500 - slide;
        for (int row = 0; row < 5; ++row) {
            const int y = 28 + row * 128 + ((row % 2) * 24);
            const int direction = side == 0 ? 1 : -1;
            for (int i = 0; i < 5; ++i) {
                const int x = baseX + direction * (i * 102 + (row % 2) * 38);
                painter.setPen(Qt::NoPen);
                painter.setBrush(cloudShade);
                painter.drawEllipse(QRect(x - 71, y + 9, 150, 73));
                painter.setBrush(cloudBright);
                painter.drawEllipse(QRect(x - 62, y, 124, 67));
                painter.drawEllipse(QRect(x - 25, y - 23, 112, 78));
            }
        }
    }

    if (cover > 0.76) {
        const double titleOpacity = qBound(0.0, (cover - 0.76) / 0.24, 1.0);
        painter.setOpacity(titleOpacity);
        painter.setPen(QColor(54, 39, 28));
        painter.setFont(soulFont(10, QFont::DemiBold, 1.0));
        painter.drawText(QRect(80, 245, 640, 26), Qt::AlignCenter, QStringLiteral("FOLLOWING THE MOUNTAIN ROAD"));
        painter.setPen(QColor(109, 66, 27));
        painter.setFont(soulFont(17, QFont::DemiBold, 0.8));
        painter.drawText(QRect(55, 278, 690, 42), Qt::AlignCenter,
                         QStringLiteral("%1  →  %2").arg(m_mapTravelFrom, m_mapTravelTo));
        painter.setPen(QColor(80, 70, 61));
        painter.setFont(QFont(QStringLiteral("Georgia"), 9));
        painter.drawText(QRect(100, 330, 600, 24), Qt::AlignCenter,
                         QStringLiteral("Clouds part as a different trail takes shape."));
    }
    painter.restore();
}

void GameWidget::drawQuestJournal(QPainter &painter)
{
    const BossDefinition boss = bossDefinitionForNumber(m_gameState.bossNumber());
    const bool guardianResolved = m_gameState.currentScriptedBossDefeated();
    const QRect panel(91, 48, 618, 504);

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.fillRect(QRect(0, 0, WindowWidth, WindowHeight), QColor(3, 3, 4, 152));

    QRadialGradient journalGlow(panel.center(), panel.width() / 2);
    journalGlow.setColorAt(0.0, QColor(239, 188, 94, 45));
    journalGlow.setColorAt(1.0, QColor(0, 0, 0, 0));
    painter.fillRect(panel.adjusted(-35, -30, 35, 30), journalGlow);
    drawParchmentSheet(painter, panel);

    painter.setPen(QColor(61, 35, 16, 80));
    painter.setFont(soulFont(27, QFont::DemiBold, 1.8));
    painter.drawText(QRect(panel.left() + 30, panel.top() + 20, panel.width() - 60, 38).translated(2, 3),
                     Qt::AlignCenter, QStringLiteral("QUEST JOURNAL"));
    painter.setPen(QColor(61, 35, 16));
    painter.drawText(QRect(panel.left() + 30, panel.top() + 20, panel.width() - 60, 38),
                     Qt::AlignCenter, QStringLiteral("QUEST JOURNAL"));

    painter.setPen(QPen(QColor(112, 68, 28, 170), 1));
    painter.drawLine(panel.left() + 150, panel.top() + 64, panel.right() - 150, panel.top() + 64);
    painter.setBrush(QColor(106, 62, 25));
    QPolygon journalMark;
    journalMark << QPoint(panel.center().x(), panel.top() + 59)
                << QPoint(panel.center().x() + 5, panel.top() + 64)
                << QPoint(panel.center().x(), panel.top() + 69)
                << QPoint(panel.center().x() - 5, panel.top() + 64);
    painter.drawPolygon(journalMark);

    painter.setFont(soulFont(10, QFont::DemiBold));
    painter.setPen(QColor(105, 72, 42));
    painter.drawText(QRect(panel.left() + 30, panel.top() + 69, panel.width() - 60, 20),
                     Qt::AlignCenter, QStringLiteral("Q / Esc: close journal"));

    const QRect areaCard(panel.left() + 30, panel.top() + 101, panel.width() - 60, 82);
    QLinearGradient areaFill(areaCard.topLeft(), areaCard.bottomLeft());
    areaFill.setColorAt(0.0, QColor(126, 83, 39, 52));
    areaFill.setColorAt(1.0, QColor(95, 55, 24, 22));
    painter.setBrush(areaFill);
    painter.setPen(QPen(QColor(112, 68, 29, 175), 1));
    painter.drawRoundedRect(areaCard, 7, 7);
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255, 244, 204, 72), 1));
    painter.drawRoundedRect(areaCard.adjusted(5, 5, -5, -5), 4, 4);
    painter.setPen(QColor(63, 37, 17));
    painter.setFont(soulFont(17, QFont::DemiBold, 0.5));
    painter.drawText(areaCard.adjusted(20, 10, -20, -43), Qt::AlignLeft | Qt::AlignVCenter,
                     m_gameState.currentAreaName());
    painter.setPen(QColor(91, 58, 31));
    painter.setFont(soulFont(11));
    painter.drawText(areaCard.adjusted(20, 42, -20, -9), Qt::AlignLeft | Qt::AlignVCenter,
                     QStringLiteral("Guardian %1: %2").arg(m_gameState.bossNumber()).arg(boss.displayName));

    painter.setPen(QColor(83, 47, 20));
    painter.setFont(soulFont(13, QFont::DemiBold, 1.0));
    painter.drawText(QRect(panel.left() + 42, panel.top() + 200, panel.width() - 84, 23),
                     Qt::AlignLeft, QStringLiteral("MAIN OBJECTIVE"));

    painter.setPen(QPen(QColor(112, 68, 29, 150), 1));
    painter.drawLine(panel.left() + 42, panel.top() + 226, panel.right() - 42, panel.top() + 226);

    painter.setFont(soulFont(9));
    painter.setPen(QColor(54, 38, 25));
    const int objectiveAreaNumber = m_gameState.currentAreaNumber();
    QString preparationQuestId;
    QString preparationTitle;
    if (objectiveAreaNumber == 1) {
        preparationQuestId = QStringLiteral("area1_temple_offering");
        preparationTitle = QStringLiteral("Restore the Offering Vow — unlock Thread Ward [2]");
    } else if (objectiveAreaNumber == 2) {
        preparationQuestId = QStringLiteral("area2_repair_shrine");
        preparationTitle = QStringLiteral("Restore the Shelter Vow — unlock Wind Step [1]");
    } else if (objectiveAreaNumber == 3) {
        preparationQuestId = QStringLiteral("area3_investigate_spirit");
        preparationTitle = QStringLiteral("Restore the Truth Vow — unlock Spirit Sight [4]");
    } else if (objectiveAreaNumber == 4) {
        preparationQuestId = QStringLiteral("area4_rescue_pilgrim");
        preparationTitle = QStringLiteral("Restore the Rescue Vow — unlock Hearth Prayer [3]");
    } else {
        preparationQuestId = QStringLiteral("spirit_treasure_%1").arg(m_gameState.bossNumber());
        preparationTitle = QStringLiteral("Attune to this Echo Route at its golden treasure");
    }
    const bool preparationReady = objectiveAreaNumber == 5
                                      ? m_gameState.sideQuestStage(preparationQuestId) > 0
                                      : m_gameState.hasCompletedSideQuest(preparationQuestId);
    const QStringList mainSteps{
        preparationTitle,
        QStringLiteral("Find the hidden sanctum and resolve %1").arg(boss.displayName),
        guardianResolved
            ? QStringLiteral("Follow the marked exit to the next region")
            : QStringLiteral("Use the restored utility; choose force or mercy")
    };
    const QList<bool> completedSteps{preparationReady, guardianResolved, false};
    int y = panel.top() + 239;
    for (int i = 0; i < mainSteps.size(); ++i) {
        const QRect checkBox(panel.left() + 43, y + 4, 15, 15);
        painter.setBrush(completedSteps.at(i) ? QColor(105, 72, 39) : QColor(231, 211, 165, 110));
        painter.setPen(QPen(completedSteps.at(i) ? QColor(74, 44, 20) : QColor(119, 84, 51), 1));
        painter.drawRect(checkBox);
        if (completedSteps.at(i)) {
            painter.setPen(QPen(QColor(245, 227, 181), 2));
            painter.drawLine(checkBox.left() + 3, checkBox.center().y(), checkBox.center().x(), checkBox.bottom() - 3);
            painter.drawLine(checkBox.center().x(), checkBox.bottom() - 3, checkBox.right() - 2, checkBox.top() + 3);
        }
        painter.setPen(completedSteps.at(i) ? QColor(108, 83, 57) : QColor(52, 37, 24));
        painter.drawText(QRect(panel.left() + 70, y, panel.width() - 115, 24),
                         Qt::AlignLeft | Qt::AlignVCenter, mainSteps.at(i));
        y += 34;
    }

    const int areaNumber = m_gameState.currentAreaNumber();
    const QStringList questIds{QStringLiteral("area1_temple_offering"), QStringLiteral("area2_repair_shrine"),
                               QStringLiteral("area3_investigate_spirit"), QStringLiteral("area4_rescue_pilgrim")};
    const QStringList questTitles{QStringLiteral("A GIFT RETURNED"), QStringLiteral("REPAIR THE MOUNTAIN SHRINE"),
                                  QStringLiteral("WHISPERS AT CROWROOT"), QStringLiteral("THE LOST PILGRIM")};
    const QStringList searchObjectives{
        QStringLiteral("Recover the missing temple offering near the western flower patch."),
        QStringLiteral("Recover sacred repair ore from the eastern ore field."),
        QStringLiteral("Investigate the golden marker beside the forest stupa."),
        QStringLiteral("Find the missing pilgrim beside the frozen cave.")
    };
    const QStringList returnObjectives{
        QStringLiteral("Take the recovered offering to Lord Ganesh inside the village temple."),
        QStringLiteral("Return the sacred ore to Blacksmith Birkha."),
        QStringLiteral("Return the recorded spirit trace to Herbalist Pema."),
        QStringLiteral("Tell Grandmother Maya that the pilgrim is safe.")
    };
    const QStringList utilityRewards{QStringLiteral("Thread Ward [2] and first-hit protection"),
                                     QStringLiteral("Wind Step [1]"), QStringLiteral("Spirit Sight [4]"),
                                     QStringLiteral("Hearth Prayer [3]")};
    const int storyQuestIndex = qBound(0, areaNumber - 1, 3);
    const int activeQuestStage = areaNumber <= 4 ? m_gameState.sideQuestStage(questIds.at(storyQuestIndex)) : 0;
    const bool showProgressCard = activeQuestStage >= 1 || areaNumber == 5;
    QString guidanceTitle;
    QString guidanceText;
    if (areaNumber == 5) {
        guidanceTitle = QStringLiteral("SPIRIT REALM RUN %1 — %2")
                            .arg(m_gameState.spiritRunsCompleted() + 1).arg(m_gameState.spiritRealmModifier());
        guidanceText = QStringLiteral("Find the treasure near the entrance, locate the Echo Rift Sanctum, and resolve its elite guardian.");
    } else if (activeQuestStage == 1) {
        guidanceTitle = QStringLiteral("SIDE QUEST — %1").arg(questTitles.at(storyQuestIndex));
        guidanceText = searchObjectives.at(storyQuestIndex);
    } else if (activeQuestStage == 2) {
        guidanceTitle = QStringLiteral("SIDE QUEST — %1").arg(questTitles.at(storyQuestIndex));
        guidanceText = returnObjectives.at(storyQuestIndex);
    } else if (activeQuestStage >= 3) {
        guidanceTitle = QStringLiteral("SIDE QUEST COMPLETE — %1").arg(questTitles.at(storyQuestIndex));
        guidanceText = QStringLiteral("%1 unlocked. The guardian's seal is broken; shrine ranks strengthen this utility.")
                           .arg(utilityRewards.at(storyQuestIndex));
    } else {
        const QStringList questGivers{QStringLiteral("Herbalist Pema"), QStringLiteral("Blacksmith Birkha"),
                                      QStringLiteral("Herbalist Pema"), QStringLiteral("Grandmother Maya")};
        guidanceTitle = guardianResolved ? QStringLiteral("THE ROAD AHEAD") : QStringLiteral("PREPARATION REQUIRED");
        guidanceText = guardianResolved
            ? QStringLiteral("The guardian has been resolved. Find the exit marker; the road ahead is open.")
            : QStringLiteral("Speak with %1 and restore this region's vow before challenging its guardian.")
                  .arg(questGivers.at(storyQuestIndex));
    }

    const QRect guidance(panel.left() + 30, panel.top() + 349, panel.width() - 60, 62);
    QLinearGradient guidanceFill(guidance.topLeft(), guidance.bottomRight());
    guidanceFill.setColorAt(0.0, showProgressCard ? QColor(153, 104, 45, 65)
                                                       : (guardianResolved ? QColor(75, 115, 78, 52) : QColor(126, 88, 48, 45)));
    guidanceFill.setColorAt(1.0, QColor(86, 52, 23, 18));
    painter.setBrush(guidanceFill);
    painter.setPen(QPen(showProgressCard ? QColor(123, 74, 28, 190)
                                              : (guardianResolved ? QColor(67, 107, 71, 180) : QColor(121, 78, 37, 180)), 1));
    painter.drawRoundedRect(guidance, 7, 7);
    painter.setPen(QColor(81, 45, 18));
    painter.setFont(soulFont(9, QFont::DemiBold, 0.6));
    painter.drawText(guidance.adjusted(16, 7, -16, -37), Qt::AlignLeft | Qt::AlignVCenter, guidanceTitle);
    painter.setPen(QColor(57, 40, 26));
    painter.setFont(soulFont(10, QFont::DemiBold));
    painter.drawText(guidance.adjusted(16, 24, -16, -5), Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignVCenter,
                     guidanceText);

    painter.setPen(QColor(92, 65, 39));
    painter.setFont(soulFont(10));
    painter.drawText(QRect(panel.left() + 42, panel.top() + 428, panel.width() - 84, 21), Qt::AlignLeft,
                     QStringLiteral("Areas discovered: %1    Bosses spared: %2    Bosses defeated: %3")
                         .arg(m_gameState.visitedAreas().size())
                         .arg(m_gameState.totalBossSpares())
                         .arg(m_gameState.totalBossKills()));
    painter.drawText(QRect(panel.left() + 42, panel.top() + 451, panel.width() - 84, 21), Qt::AlignLeft,
                     QStringLiteral("Side quests: %1    Karma: %2    Spirit fragments: %3")
                         .arg(m_gameState.completedSideQuests().size())
                         .arg(m_gameState.karma())
                         .arg(m_gameState.spiritFragments()));
    painter.setFont(soulFont(9));
    painter.drawText(QRect(panel.left() + 42, panel.top() + 474, panel.width() - 84, 21), Qt::AlignLeft,
                     QStringLiteral("Utilities: %1")
                         .arg(m_gameState.unlockedUtilities().isEmpty()
                                  ? QStringLiteral("None — complete the active vow")
                                  : m_gameState.unlockedUtilities().join(QStringLiteral(", "))));
    painter.restore();
}

void GameWidget::drawMenuBackground(QPainter &painter, bool darkOverlay)
{
    const QRect targetRect(0, 0, WindowWidth, WindowHeight);

    if (!m_menuBackground.isNull()) {
        QPixmap scaled = m_menuBackground.scaled(targetRect.size(),
                                                 Qt::KeepAspectRatioByExpanding,
                                                 Qt::SmoothTransformation);
        const int sourceX = qMax(0, (scaled.width() - targetRect.width()) / 2);
        const int sourceY = qMax(0, (scaled.height() - targetRect.height()) / 2);

        painter.drawPixmap(targetRect,
                           scaled,
                           QRect(sourceX, sourceY, targetRect.width(), targetRect.height()));
    } else {
        QLinearGradient sky(0, 0, 0, WindowHeight);
        sky.setColorAt(0.0, QColor(25, 39, 64));
        sky.setColorAt(0.48, QColor(59, 82, 86));
        sky.setColorAt(1.0, QColor(38, 64, 39));
        painter.fillRect(targetRect, sky);

        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(235, 185, 75, 185));
        painter.drawEllipse(QPoint(WindowWidth - 110, 82), 34, 34);

        QPolygon farMountains;
        farMountains << QPoint(-40, 278)
                     << QPoint(90, 135)
                     << QPoint(210, 278)
                     << QPoint(320, 118)
                     << QPoint(465, 278)
                     << QPoint(600, 145)
                     << QPoint(WindowWidth + 40, 278)
                     << QPoint(WindowWidth + 40, WindowHeight)
                     << QPoint(-40, WindowHeight);

        painter.setBrush(QColor(36, 54, 63, 230));
        painter.drawPolygon(farMountains);

        QPolygon nearMountains;
        nearMountains << QPoint(-60, 340)
                      << QPoint(110, 220)
                      << QPoint(275, 340)
                      << QPoint(415, 205)
                      << QPoint(600, 340)
                      << QPoint(740, 235)
                      << QPoint(WindowWidth + 60, 340)
                      << QPoint(WindowWidth + 60, WindowHeight)
                      << QPoint(-60, WindowHeight);

        painter.setBrush(QColor(25, 45, 45, 245));
        painter.drawPolygon(nearMountains);
    }

    if (darkOverlay) {
        QLinearGradient overlay(0, 0, 0, WindowHeight);
        overlay.setColorAt(0.0, QColor(0, 0, 0, 55));
        overlay.setColorAt(0.45, QColor(0, 0, 0, 85));
        overlay.setColorAt(1.0, QColor(0, 0, 0, 130));
        painter.fillRect(targetRect, overlay);
    }

    painter.setPen(QPen(QColor(245, 220, 170, 90), 3));
    painter.setBrush(Qt::NoBrush);
    painter.drawRoundedRect(targetRect.adjusted(10, 10, -10, -10), 18, 18);
}

void GameWidget::drawPanel(QPainter &painter, const QRect &rect, int alpha)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, qMin(190, alpha)));
    painter.drawRoundedRect(rect.translated(0, 7).adjusted(-4, -4, 4, 4), 13, 13);

    QLinearGradient frameGradient(rect.topLeft(), rect.bottomRight());
    frameGradient.setColorAt(0.0, QColor(244, 191, 92));
    frameGradient.setColorAt(0.32, QColor(116, 67, 29));
    frameGradient.setColorAt(0.68, QColor(222, 151, 65));
    frameGradient.setColorAt(1.0, QColor(75, 42, 22));
    painter.setPen(QPen(frameGradient, 4));

    QLinearGradient panelFill(rect.topLeft(), rect.bottomLeft());
    panelFill.setColorAt(0.0, QColor(31, 30, 35, alpha));
    panelFill.setColorAt(0.5, QColor(15, 17, 22, alpha));
    panelFill.setColorAt(1.0, QColor(8, 10, 15, alpha));
    painter.setBrush(panelFill);
    painter.drawRoundedRect(rect, 11, 11);

    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(255, 222, 150, 90), 1));
    painter.drawRoundedRect(rect.adjusted(7, 7, -7, -7), 7, 7);

    const QColor ornament(221, 154, 68);
    painter.setPen(QPen(ornament, 2));
    const int arm = qMin(18, rect.width() / 8);
    for (const QPoint &corner : {rect.topLeft(), rect.topRight(), rect.bottomLeft(), rect.bottomRight()}) {
        const int sx = corner.x() == rect.left() ? 1 : -1;
        const int sy = corner.y() == rect.top() ? 1 : -1;
        painter.drawLine(corner + QPoint(sx * 3, sy * 10), corner + QPoint(sx * arm, sy * 10));
        painter.drawLine(corner + QPoint(sx * 10, sy * 3), corner + QPoint(sx * 10, sy * arm));
        painter.setBrush(QColor(73, 35, 18));
        painter.drawEllipse(corner + QPoint(sx * 10, sy * 10), 3, 3);
    }
    painter.restore();
}

void GameWidget::drawMenuButton(QPainter &painter, const QRect &rect, const QString &text, bool selected,
                                const QString &subText, int titlePointSize)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    if (selected) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(242, 176, 74, 55));
        painter.drawRoundedRect(rect.adjusted(-10, -7, 10, 8), 12, 12);
    }

    QLinearGradient buttonGradient(rect.topLeft(), rect.bottomLeft());
    if (selected) {
        buttonGradient.setColorAt(0.0, QColor(65, 54, 43));
        buttonGradient.setColorAt(0.45, QColor(35, 32, 31));
        buttonGradient.setColorAt(1.0, QColor(18, 19, 23));
    } else {
        buttonGradient.setColorAt(0.0, QColor(39, 39, 43, 248));
        buttonGradient.setColorAt(0.5, QColor(21, 23, 28, 248));
        buttonGradient.setColorAt(1.0, QColor(11, 13, 18, 248));
    }

    painter.setBrush(buttonGradient);
    painter.setPen(QPen(selected ? QColor(255, 197, 91) : QColor(139, 91, 45), selected ? 3 : 2));
    painter.drawRoundedRect(rect, 7, 7);

    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(selected ? QColor(255, 225, 151, 170) : QColor(218, 162, 83, 80), 1));
    painter.drawRoundedRect(rect.adjusted(5, 5, -5, -5), 4, 4);

    const int cy = rect.center().y();
    const QColor ornament = selected ? QColor(250, 181, 72) : QColor(150, 91, 41);
    painter.setPen(QPen(ornament, 2));
    painter.setBrush(QColor(36, 25, 22));
    QPolygon leftDiamond;
    leftDiamond << QPoint(rect.left() - 7, cy) << QPoint(rect.left() + 3, cy - 9)
                << QPoint(rect.left() + 11, cy) << QPoint(rect.left() + 3, cy + 9);
    painter.drawPolygon(leftDiamond);
    QPolygon rightDiamond;
    rightDiamond << QPoint(rect.right() + 7, cy) << QPoint(rect.right() - 3, cy - 9)
                 << QPoint(rect.right() - 11, cy) << QPoint(rect.right() - 3, cy + 9);
    painter.drawPolygon(rightDiamond);

    painter.setPen(selected ? QColor(255, 237, 193) : QColor(226, 224, 218));
    const int resolvedTitleSize = titlePointSize > 0 ? titlePointSize : (subText.isEmpty() ? 19 : 17);
    painter.setFont(soulFont(resolvedTitleSize, QFont::DemiBold, selected ? 0.8 : 0.35));
    painter.drawText(subText.isEmpty() ? rect : rect.adjusted(0, 2, 0, -13), Qt::AlignCenter, text);

    if (!subText.isEmpty()) {
        painter.setFont(soulFont(9));
        painter.setPen(selected ? QColor(235, 192, 118) : QColor(164, 165, 168));
        painter.drawText(rect.adjusted(12, 24, -12, 0), Qt::AlignCenter, subText);
    }
    painter.restore();
}

void GameWidget::drawMainMenu(QPainter &painter)
{
    drawMenuBackground(painter, true);

    QLinearGradient vignette(0, 0, 0, WindowHeight);
    vignette.setColorAt(0.0, QColor(4, 7, 14, 125));
    vignette.setColorAt(0.45, QColor(3, 5, 10, 55));
    vignette.setColorAt(1.0, QColor(2, 3, 7, 185));
    painter.fillRect(QRect(0, 0, WindowWidth, WindowHeight), vignette);

    QRadialGradient warmGlow(QPointF(105, 235), 260);
    warmGlow.setColorAt(0.0, QColor(234, 124, 38, 58));
    warmGlow.setColorAt(1.0, QColor(234, 124, 38, 0));
    painter.fillRect(QRect(0, 0, 390, 520), warmGlow);
    QRadialGradient coolGlow(QPointF(700, 235), 290);
    coolGlow.setColorAt(0.0, QColor(38, 95, 179, 64));
    coolGlow.setColorAt(1.0, QColor(38, 95, 179, 0));
    painter.fillRect(QRect(400, 0, 400, 520), coolGlow);

    painter.setPen(QColor(7, 5, 3, 210));
    painter.setFont(soulFont(48, QFont::DemiBold, 2.2));
    painter.drawText(QRect(0, 48, WindowWidth, 67).translated(3, 4), Qt::AlignCenter,
                     QStringLiteral("GAULEY KO BYATHA"));
    painter.setPen(QColor(238, 183, 88));
    painter.drawText(QRect(0, 48, WindowWidth, 67), Qt::AlignCenter,
                     QStringLiteral("GAULEY KO BYATHA"));

    painter.setPen(QColor(195, 220, 226));
    painter.setFont(soulFont(17, QFont::DemiBold, 2.0));
    painter.drawText(QRect(0, 111, WindowWidth, 30), Qt::AlignCenter,
                     QStringLiteral("THE WORLD REMEMBERS"));

    painter.setPen(QPen(QColor(198, 139, 65, 180), 2));
    painter.drawLine(235, 148, 565, 148);
    painter.setBrush(QColor(231, 177, 82));
    QPolygon titleMark;
    titleMark << QPoint(400, 141) << QPoint(407, 148) << QPoint(400, 155) << QPoint(393, 148);
    painter.drawPolygon(titleMark);

    const QRect menuPanel(232, 166, 336, 342);
    drawPanel(painter, menuPanel, 232);
    painter.setPen(QColor(218, 175, 101));
    painter.setFont(soulFont(11, QFont::DemiBold, 1.3));
    painter.drawText(QRect(260, 190, 280, 22), Qt::AlignCenter,
                     QStringLiteral("CHOOSE YOUR PATH"));

    const QStringList options{
        QStringLiteral("New Game"),
        QStringLiteral("Continue"),
        QStringLiteral("New Game+"),
        QStringLiteral("Settings"),
        QStringLiteral("Quit")
    };
    for (int i = 0; i < options.size(); ++i) {
        drawMenuButton(painter, mainMenuButtonRect(i), options.at(i), i == m_menuIndex);
    }

    painter.setPen(QColor(204, 205, 199));
    painter.setFont(soulFont(11));
    painter.drawText(QRect(120, 518, 560, 24), Qt::AlignCenter,
                     QStringLiteral("Every kindness, battle, and promise changes the village."));
    painter.setPen(QColor(164, 157, 143));
    painter.setFont(QFont(QStringLiteral("Arial"), 9, QFont::Bold));
    painter.drawText(QRect(0, 558, WindowWidth, 20), Qt::AlignCenter,
                     QStringLiteral("W/S or arrows: Choose     Z/Enter: Select     F11: Fullscreen     F10: Window"));
}

void GameWidget::drawNewGameConfirmation(QPainter &painter)
{
    drawMenuBackground(painter, true);
    painter.fillRect(QRect(0, 0, WindowWidth, WindowHeight), QColor(24, 5, 7, 125));

    const QRect panel(120, 82, WindowWidth - 240, 430);
    drawPanel(painter, panel, 235);

    painter.setPen(QColor(255, 113, 105));
    painter.setFont(soulFont(29, QFont::Bold, 1.5));
    painter.drawText(QRect(145, 112, WindowWidth - 290, 48), Qt::AlignCenter,
                     QStringLiteral("START A NEW GAME?"));

    painter.setPen(QColor(246, 238, 218));
    painter.setFont(QFont(QStringLiteral("Arial"), 15, QFont::Bold));
    painter.drawText(QRect(165, 174, WindowWidth - 330, 58),
                     Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap,
                     QStringLiteral("A previous journey already exists. Do you want to lose all previous progress?"));

    painter.setPen(QColor(218, 188, 130));
    painter.setFont(QFont(QStringLiteral("Arial"), 11));
    painter.drawText(QRect(170, 244, WindowWidth - 340, 42),
                     Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap,
                     m_existingProgressSummary);

    painter.setPen(QColor(225, 176, 132));
    painter.setFont(QFont(QStringLiteral("Arial"), 10, QFont::Bold));
    painter.drawText(QRect(155, 294, WindowWidth - 310, 28), Qt::AlignCenter,
                     QStringLiteral("This cannot be undone after the new journey is saved."));

    drawMenuButton(painter, newGameConfirmButtonRect(0),
                   QStringLiteral("Keep Existing Progress"), m_newGameConfirmIndex == 0,
                   QStringLiteral("return safely to the main menu"), 15);
    drawMenuButton(painter, newGameConfirmButtonRect(1),
                   QStringLiteral("Erase Progress and Start Over"), m_newGameConfirmIndex == 1,
                   QStringLiteral("continue to character creation"), 14);

    painter.setPen(QColor(185, 183, 174));
    painter.setFont(QFont(QStringLiteral("Arial"), 9, QFont::Bold));
    painter.drawText(QRect(0, 475, WindowWidth, 20), Qt::AlignCenter,
                     QStringLiteral("W/S or arrows: Choose     Z/Enter: Confirm     Esc: Keep Progress"));
}

void GameWidget::drawCharacterPreview(QPainter &painter, const QRect &rect, int avatarIndex, int skinIndex, int outfitIndex, int hairIndex)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    QLinearGradient previewFill(rect.topLeft(), rect.bottomRight());
    previewFill.setColorAt(0.0, QColor(35, 47, 54, 220));
    previewFill.setColorAt(1.0, QColor(17, 18, 20, 225));
    painter.setPen(QPen(QColor(238, 208, 142, 165), 2));
    painter.setBrush(previewFill);
    painter.drawRoundedRect(rect, 18, 18);

    const QString cacheKey = QStringLiteral("%1-%2-%3-%4")
                                 .arg(avatarIndex).arg(skinIndex).arg(outfitIndex).arg(hairIndex);
    if (!m_characterPreviewCache.contains(cacheKey)) {
        const QPixmap appearance = loadCharacterAppearance(m_assetsRootPath, avatarIndex,
                                                           skinIndex, outfitIndex, hairIndex);
        if (!appearance.isNull()) {
            m_characterPreviewCache.insert(cacheKey,
                appearance.copy(0, 0, appearance.width() / 4, appearance.height() / 4));
        }
    }
    const QPixmap previewFrame = m_characterPreviewCache.value(cacheKey);
    if (!previewFrame.isNull()) {
        QImage frame = previewFrame.toImage();
        int left = frame.width(), top = frame.height(), right = -1, bottom = -1;
        for (int y = 0; y < frame.height(); ++y) {
            for (int x = 0; x < frame.width(); ++x) {
                if (qAlpha(frame.pixel(x, y)) > 8) {
                    left = qMin(left, x); right = qMax(right, x);
                    top = qMin(top, y); bottom = qMax(bottom, y);
                }
            }
        }
        if (right >= left && bottom >= top) {
            frame = frame.copy(QRect(QPoint(left, top), QPoint(right, bottom)));
            QSize size = frame.size();
            size.scale(rect.size() - QSize(54, 38), Qt::KeepAspectRatio);
            const QRect target(rect.center().x() - size.width() / 2,
                               rect.bottom() - size.height() - 18,
                               size.width(), size.height());
            painter.setPen(Qt::NoPen);
            painter.setBrush(QColor(0, 0, 0, 85));
            painter.drawEllipse(QRect(target.left() + target.width() / 6,
                                      target.bottom() - 7,
                                      target.width() * 2 / 3, 13));
            painter.setRenderHint(QPainter::SmoothPixmapTransform, false);
            painter.drawImage(target, frame);
        }
    }

    painter.restore();
}

void GameWidget::drawCharacterCreator(QPainter &painter)
{
    drawMenuBackground(painter, true);

    const QRect titlePanel(42, 28, 716, 76);
    drawPanel(painter, titlePanel, 185);

    painter.setPen(QColor(255, 248, 225));
    painter.setFont(QFont(QStringLiteral("Nirmala UI"), 23, QFont::Bold));
    painter.drawText(titlePanel.adjusted(18, 2, -18, -30), Qt::AlignCenter, QStringLiteral("आफ्नो पात्र बनाउनुहोस्"));

    painter.setFont(QFont(QStringLiteral("Arial"), 11, QFont::DemiBold));
    painter.setPen(QColor(218, 226, 220));
    painter.drawText(titlePanel.adjusted(18, 42, -18, -4), Qt::AlignCenter, QStringLiteral("Create your villager before the story begins"));

    const QRect leftPanel(42, 122, 310, 400);
    const QRect rightPanel(372, 122, 386, 400);
    drawPanel(painter, leftPanel, 205);
    drawPanel(painter, rightPanel, 205);

    painter.setPen(QColor(220, 201, 156));
    painter.setFont(QFont(QStringLiteral("Arial"), 9, QFont::Bold));
    painter.drawText(QRect(66, 139, 262, 20), Qt::AlignCenter, QStringLiteral("YOUR VILLAGER"));
    drawCharacterPreview(painter, QRect(76, 161, 242, 258), m_creatorAvatarIndex,
                         m_creatorSkinIndex, m_creatorOutfitIndex, m_creatorHairIndex);

    painter.setPen(QColor(235, 226, 198));
    painter.setFont(QFont(QStringLiteral("Arial"), 13, QFont::Bold));
    painter.drawText(QRect(leftPanel.left() + 20, 432, leftPanel.width() - 40, 28), Qt::AlignCenter,
                     m_creatorNameDraft.trimmed().isEmpty() ? QStringLiteral("Unnamed Villager") : m_creatorNameDraft.trimmed());

    painter.setFont(QFont(QStringLiteral("Arial"), 10));
    painter.setPen(QColor(190, 206, 198));
    painter.drawText(QRect(leftPanel.left() + 20, 463, leftPanel.width() - 40, 39), Qt::AlignCenter | Qt::TextWordWrap,
                     QStringLiteral("This look is saved into The World Remembers."));

    const QString shownName = m_creatorNameDraft.isEmpty() ? QStringLiteral("_") : m_creatorNameDraft;
    const QStringList rowTexts{
        QStringLiteral("Name: %1").arg(shownName),
        QStringLiteral("Avatar: < %1 >").arg(avatarNames().at(qBound(0, m_creatorAvatarIndex, static_cast<int>(avatarNames().size()) - 1))),
        QStringLiteral("Skin tone: < %1 >").arg(skinNames().at(qBound(0, m_creatorSkinIndex, static_cast<int>(skinNames().size()) - 1))),
        QStringLiteral("Outfit: < %1 >").arg(outfitNames().at(qBound(0, m_creatorOutfitIndex, static_cast<int>(outfitNames().size()) - 1))),
        QStringLiteral("Hair shade: < %1 >").arg(hairNames().at(qBound(0, m_creatorHairIndex, static_cast<int>(hairNames().size()) - 1))),
        QStringLiteral("Begin Journey"),
        QStringLiteral("Back to Main Menu")
    };
    const QStringList rowHelp{
        QStringLiteral("type letters, Backspace deletes"),
        QStringLiteral("choose your base character"),
        QStringLiteral("Left/Right or mouse changes skin tone"),
        QStringLiteral("Left/Right loads a different clothing PNG"),
        QStringLiteral("Left/Right or mouse changes hair shade"),
        QStringLiteral("save character and start game"),
        QStringLiteral("return without starting")
    };

    for (int i = 0; i < rowTexts.size(); ++i) {
        // Creator labels can include long localized outfit/avatar names. Keep
        // them inside the ornaments and above their help line at 800x600.
        drawMenuButton(painter, creatorRowRect(i), rowTexts.at(i), i == m_creatorIndex,
                       rowHelp.at(i), 14);
    }

    painter.setPen(QColor(240, 236, 220));
    painter.setFont(QFont(QStringLiteral("Arial"), 9, QFont::Bold));
    painter.drawText(QRect(0, 548, WindowWidth, 24), Qt::AlignCenter,
                     QStringLiteral("Up/Down  •  Select       Left/Right  •  Change       Type to name       Z/Enter  •  Confirm       Esc  •  Back"));
}

void GameWidget::drawSettings(QPainter &painter)
{
    drawMenuBackground(painter, true);

    const QRect panel(120, 64, WindowWidth - 240, 472);
    drawPanel(painter, panel, 218);

    painter.setPen(QColor(255, 245, 215));
    painter.setFont(soulFont(24, QFont::DemiBold, 0.7));
    painter.drawText(QRect(0, 84, WindowWidth, 42), Qt::AlignCenter, QStringLiteral("Settings"));

    const auto drawVolume = [&](int index, const QString &label, int percent) {
        const QRect row = settingsRowRect(index);
        const bool selected = m_settingsIndex == index;
        painter.setBrush(selected ? QColor(74, 53, 31, 232) : QColor(11, 14, 21, 220));
        painter.setPen(QPen(selected ? QColor(246, 185, 82) : QColor(115, 101, 80), selected ? 2 : 1));
        painter.drawRoundedRect(row, 8, 8);
        painter.setFont(soulFont(12, QFont::DemiBold));
        painter.setPen(selected ? QColor(255, 235, 185) : QColor(224, 225, 220));
        painter.drawText(QRect(row.left() + 16, row.top() + 4, 160, 24),
                         Qt::AlignLeft | Qt::AlignVCenter, label);
        painter.setFont(QFont(QStringLiteral("Arial"), 9, QFont::Bold));
        painter.drawText(QRect(row.right() - 82, row.top() + 4, 64, 24),
                         Qt::AlignRight | Qt::AlignVCenter,
                         percent == 0 ? QStringLiteral("MUTED") : QStringLiteral("%1%").arg(percent));
        const QRect meter(row.left() + 176, row.top() + 31, row.width() - 210, 9);
        painter.fillRect(meter, QColor(4, 6, 10, 230));
        for (int i = 0; i < 10; ++i) {
            const QRect segment(meter.left() + i * meter.width() / 10 + 1, meter.top() + 1,
                                meter.width() / 10 - 3, meter.height() - 2);
            painter.fillRect(segment, i * 10 < percent
                                         ? QColor(229, 159 + i * 3, 66)
                                         : QColor(53, 57, 65));
        }
        painter.setFont(QFont(QStringLiteral("Arial"), 8));
        painter.setPen(QColor(165, 169, 173));
        painter.drawText(QRect(row.left() + 16, row.bottom() - 17, 150, 14),
                         Qt::AlignLeft, QStringLiteral("A / D or ← / →"));
    };
    drawVolume(0, QStringLiteral("Music volume"), m_musicVolumePercent);
    drawVolume(1, QStringLiteral("Effects volume"), m_sfxVolumePercent);

    painter.setPen(QColor(220, 224, 222));
    painter.setFont(QFont(QStringLiteral("Arial"), 9));
    painter.drawText(QRect(155, 276, WindowWidth - 310, 124),
                     Qt::AlignLeft | Qt::TextWordWrap,
                     QStringLiteral("EXPLORE   WASD / Arrows: move    Shift: careful step    Z / E: interact    Q: journal\n"
                                    "BATTLE    Left/Right: action    Z/Enter: confirm    WASD: dodge    Shift: focus\n"
                                    "UTILITY   1 Wind Step    2 Thread Ward    3 Hearth Prayer    4 Spirit Sight\n"
                                    "DISPLAY   F11 or Alt+Enter: fullscreen    F10: small window\n\n"
                                    "Progress auto-saves after major choices, battles, and map changes."));

    drawMenuButton(painter, settingsBackButtonRect(), QStringLiteral("Back"),
                   m_settingsIndex == 2, QStringLiteral("Z / Enter / Esc / Mouse"));
}

void GameWidget::drawGameOver(QPainter &painter)
{
    drawMenuBackground(painter, true);
    painter.fillRect(QRect(0, 0, WindowWidth, WindowHeight), QColor(20, 0, 5, 120));

    const QRect panel(150, 105, 500, 360);
    drawPanel(painter, panel, 225);

    painter.setPen(QColor(255, 95, 105));
    painter.setFont(soulFont(42, QFont::Bold, 4.0));
    painter.drawText(QRect(0, 130, WindowWidth, 65), Qt::AlignCenter, QStringLiteral("DEAD"));

    painter.setPen(Qt::white);
    painter.setFont(QFont(QStringLiteral("Arial"), 14));
    painter.drawText(QRect(0, 198, WindowWidth, 30), Qt::AlignCenter,
                     QStringLiteral("You have fallen. The last checkpoint still remembers you."));
    painter.setPen(QColor(218, 188, 130));
    painter.setFont(QFont(QStringLiteral("Arial"), 11));
    painter.drawText(QRect(0, 232, WindowWidth, 24), Qt::AlignCenter,
                     QStringLiteral("Checkpoint: %1").arg(m_gameState.currentAreaName()));

    const QStringList options{
        QStringLiteral("Restart from recent checkpoint"),
        QStringLiteral("Quit to main menu")
    };

    for (int i = 0; i < options.size(); ++i) {
        drawMenuButton(painter, gameOverButtonRect(i), options.at(i), i == m_gameOverIndex,
                       QString(), 14);
    }
}

void GameWidget::drawBossOutro(QPainter &painter)
{
    const BossDefinition boss = bossDefinitionForNumber(m_bossOutroBossNumber);
    const QColor accent = boss.accentColor;
    const double seconds = m_bossOutroMs / 1000.0;
    const int revealAlpha = qBound(0, m_bossOutroMs * 255 / 700, 255);

    if (!m_bossOutroBackground.isNull()) {
        painter.drawPixmap(QRect(0, 0, WindowWidth, WindowHeight), m_bossOutroBackground,
                           m_bossOutroBackground.rect());
        QLinearGradient memoryShade(0, 0, 0, WindowHeight);
        memoryShade.setColorAt(0.0, QColor(3, 7, 18, 130));
        memoryShade.setColorAt(0.48, QColor(accent.red() / 8, accent.green() / 8,
                                            accent.blue() / 7, 164));
        memoryShade.setColorAt(1.0, QColor(2, 3, 9, 238));
        painter.fillRect(QRect(0, 0, WindowWidth, WindowHeight), memoryShade);
    } else {
        QLinearGradient sky(0, 0, 0, WindowHeight);
        sky.setColorAt(0.0, QColor(7, 11, 29));
        sky.setColorAt(0.55, QColor(accent.red() / 5, accent.green() / 5, accent.blue() / 4));
        sky.setColorAt(1.0, QColor(4, 5, 12));
        painter.fillRect(QRect(0, 0, WindowWidth, WindowHeight), sky);

        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(8, 10, 18, 235));
        painter.drawPolygon(QPolygon()
                            << QPoint(0, 470) << QPoint(125, 315) << QPoint(232, 418)
                            << QPoint(390, 245) << QPoint(535, 405) << QPoint(655, 300)
                            << QPoint(800, 465) << QPoint(800, 600) << QPoint(0, 600));
    }

    const QPointF bellCenter(400.0, 228.0);
    painter.save();
    painter.setOpacity(revealAlpha / 255.0);
    for (int i = 0; i < 32; ++i) {
        const double angle = i * 0.73 + seconds * (0.18 + (i % 4) * 0.035);
        const double radius = 78.0 + (i * 29 % 190) + 8.0 * qSin(seconds * 1.7 + i);
        const QPointF mote(bellCenter.x() + qCos(angle) * radius,
                           bellCenter.y() + qSin(angle) * radius * 0.55);
        QColor glow = accent.lighter(120 + (i % 4) * 15);
        glow.setAlpha(75 + (i % 5) * 24);
        painter.setBrush(glow);
        painter.drawEllipse(mote, 2.0 + (i % 3), 2.0 + (i % 3));
    }

    const double pulse = 4.0 * qSin(seconds * 3.2);
    for (int ring = 0; ring < 3; ++ring) {
        QColor ringColor = accent;
        ringColor.setAlpha(135 - ring * 38);
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(ringColor, ring == 0 ? 3.0 : 1.5));
        const double radius = 55.0 + ring * 18.0 + pulse;
        painter.drawEllipse(bellCenter, radius, radius);
    }

    QLinearGradient bellMetal(QPointF(360, 170), QPointF(445, 292));
    bellMetal.setColorAt(0.0, QColor(255, 235, 150));
    bellMetal.setColorAt(0.45, accent.lighter(145));
    bellMetal.setColorAt(1.0, QColor(113, 69, 31));
    painter.setPen(QPen(QColor(255, 235, 170), 3));
    painter.setBrush(bellMetal);
    QPainterPath bell;
    bell.moveTo(386, 174);
    bell.quadTo(400, 158, 414, 174);
    bell.lineTo(420, 190);
    bell.quadTo(438, 211, 443, 260);
    bell.quadTo(400, 279, 357, 260);
    bell.quadTo(362, 211, 380, 190);
    bell.closeSubpath();
    painter.drawPath(bell);
    painter.setBrush(QColor(255, 220, 115));
    painter.drawEllipse(QPointF(400, 274), 9, 12);
    painter.restore();

    const QString chapterTitle = m_bossOutroChapter >= 5
        ? QStringLiteral("SPIRIT REALM VICTORY")
        : QStringLiteral("CHAPTER %1 COMPLETE").arg(m_bossOutroChapter);
    painter.setPen(QColor(244, 224, 172, revealAlpha));
    painter.setFont(soulFont(13, QFont::Bold, 3.0));
    painter.drawText(QRect(0, 320, WindowWidth, 26), Qt::AlignCenter, chapterTitle);

    painter.setPen(QColor(accent.red(), accent.green(), accent.blue(), revealAlpha));
    painter.setFont(soulFont(27, QFont::Bold, 1.2));
    painter.drawText(QRect(70, 350, WindowWidth - 140, 50), Qt::AlignCenter,
                     m_bossOutroSpared ? QStringLiteral("SPIRIT SPARED")
                                       : QStringLiteral("GUARDIAN DEFEATED"));

    painter.setPen(QColor(245, 245, 238, revealAlpha));
    painter.setFont(QFont(QStringLiteral("Arial"), 15, QFont::Bold));
    painter.drawText(QRect(80, 401, WindowWidth - 160, 30), Qt::AlignCenter, m_bossOutroName);
    painter.setPen(QColor(220, 215, 198, revealAlpha));
    painter.setFont(QFont(QStringLiteral("Arial"), 11));
    painter.drawText(QRect(125, 438, WindowWidth - 250, 54),
                     Qt::AlignHCenter | Qt::AlignTop | Qt::TextWordWrap,
                     m_bossOutroResultLine);

    if (m_bossOutroMs >= 900) {
        const int promptAlpha = 150 + qRound(75.0 * (0.5 + 0.5 * qSin(seconds * 4.0)));
        painter.setPen(QColor(245, 215, 135, promptAlpha));
        painter.setFont(soulFont(10, QFont::Bold, 1.5));
        painter.drawText(QRect(0, 532, WindowWidth, 28), Qt::AlignCenter,
                         QStringLiteral("PRESS Z / ENTER TO CONTINUE THE STORY"));
    }
}

void GameWidget::drawDayNightTint(QPainter &painter)
{
    const int cycle = m_playtimeMs % (20 * 60 * 1000);
    if (cycle >= 10 * 60 * 1000 && cycle < 20 * 60 * 1000) {
        const bool night = cycle >= 15 * 60 * 1000;
        painter.fillRect(QRect(0, 0, WindowWidth, WindowHeight),
                         night ? QColor(40, 60, 130, 55) : QColor(255, 145, 45, 45));
    }
}

void GameWidget::drawFade(QPainter &painter)
{
    if (m_transitionPhase == TransitionPhase::None) {
        return;
    }

    double alpha = qMin(1.0, m_transitionMs / 300.0);
    if (m_transitionPhase == TransitionPhase::FadeIn) {
        alpha = 1.0 - alpha;
    }

    painter.fillRect(QRect(0, 0, WindowWidth, WindowHeight), QColor(0, 0, 0, static_cast<int>(alpha * 255.0)));
}

void GameWidget::startNewGame()
{
    const QString savePath = QDir(m_saveFolderPath).filePath(QStringLiteral("world_remembers.json"));
    if (!qEnvironmentVariableIsSet("GAULEY_CAPTURE_PATH") && QFile::exists(savePath)) {
        GameState savedJourney;
        if (savedJourney.loadWorldMemory(m_saveFolderPath)) {
            m_existingProgressSummary =
                QStringLiteral("Saved journey: %1 — %2 — Guardian %3")
                    .arg(savedJourney.playerName(), savedJourney.currentAreaName())
                    .arg(savedJourney.bossNumber());
        } else {
            m_existingProgressSummary =
                QStringLiteral("An existing save file was found. Keeping it is recommended because it could not be read.");
        }
        m_newGameConfirmIndex = 0;
        m_sceneMode = SceneMode::NewGameConfirmation;
        return;
    }
    openCharacterCreatorForNewGame();
}

void GameWidget::applyNewGameConfirmation()
{
    if (m_newGameConfirmIndex == 0) {
        m_menuIndex = 0;
        m_sceneMode = SceneMode::MainMenu;
        return;
    }

    m_newGameConfirmIndex = 0;
    openCharacterCreatorForNewGame();
}

void GameWidget::startNewGamePlus()
{
    const QString savePath = QDir(m_saveFolderPath).filePath(QStringLiteral("world_remembers.json"));
    if (!QFile::exists(savePath)) {
        m_dialogSystem.startDialog(QStringLiteral("New Game+ Locked"),
                                   QStringList{QStringLiteral("Complete the Frozen Shrine story and unlock an ending first.")},
                                   QString());
        return;
    }
    if (!m_gameState.loadWorldMemory(m_saveFolderPath)) {
        m_dialogSystem.startDialog(QStringLiteral("Save File Error"),
                                   QStringList{QStringLiteral("The saved journey could not be read. It has not been overwritten."),
                                               QStringLiteral("Keep world_remembers.json for diagnosis, then start or restore a valid save.")},
                                   QString());
        return;
    }
    if (m_gameState.endingType().isEmpty()) {
        m_dialogSystem.startDialog(QStringLiteral("New Game+ Locked"),
                                   QStringList{QStringLiteral("Complete the Frozen Shrine story and unlock an ending first.")},
                                   QString());
        return;
    }
    m_overworldScene.resetTransientState();
    m_gameState.beginNewGamePlus();
    m_overworldScene.reloadAreaFromState();
    syncCreatorFromState();
    saveMemory();
    m_audioSystem.fadeToOverworld();
    startTransition(SceneMode::Overworld);
    m_dialogSystem.startDialog(
        QStringLiteral("The Memory Bell"),
        QStringList{
            QStringLiteral("The road remembers your previous ending, but the four vows have changed shape."),
            QStringLiteral("Your retained training will help. The guardians are stronger, and old choices will alter what villagers dare to tell you.")
        },
        QStringLiteral("young_monk.png"));
}

void GameWidget::openCharacterCreatorForNewGame()
{
    m_overworldScene.resetTransientState();
    m_gameState.resetForNewGame();
    syncCreatorFromState();
    m_creatorIndex = 0;
    m_sceneMode = SceneMode::CharacterCreator;
}

void GameWidget::syncCreatorFromState()
{
    m_creatorNameDraft = m_gameState.playerName();
    if (m_creatorNameDraft.trimmed().isEmpty()) {
        m_creatorNameDraft = QStringLiteral("Asha");
    }
    m_creatorAvatarIndex = m_gameState.avatarIndex();
    m_creatorSkinIndex = m_gameState.skinToneIndex();
    m_creatorOutfitIndex = m_gameState.outfitColorIndex();
    m_creatorHairIndex = m_gameState.hairStyleIndex();
}

void GameWidget::applyCharacterCreatorAndStart()
{
    QString finalName = m_creatorNameDraft.trimmed();
    if (finalName.isEmpty()) {
        finalName = QStringLiteral("Gaule");
    }

    m_gameState.setPlayerName(finalName.left(18));
    m_gameState.setCharacterAppearance(m_creatorAvatarIndex, m_creatorSkinIndex,
                                       m_creatorOutfitIndex, m_creatorHairIndex);
    if (qEnvironmentVariableIsSet("GAULEY_CAPTURE_PATH")) {
        bool ok = false;
        const int captureArea = qEnvironmentVariableIntValue("GAULEY_CAPTURE_AREA", &ok);
        if (ok && captureArea >= 1 && captureArea <= 5) {
            m_gameState.setBossNumber((captureArea - 1) * 3 + 1);
        }
        const int captureBoss = qEnvironmentVariableIntValue("GAULEY_CAPTURE_BOSS", &ok);
        if (ok && captureBoss >= 1) {
            m_gameState.setBossNumber(captureBoss);
        }
        if (qEnvironmentVariable("GAULEY_CAPTURE_SCENE").compare(
                QStringLiteral("boss"), Qt::CaseInsensitive) == 0
            && m_gameState.currentAreaNumber() <= 4) {
            const QStringList regionalVows{
                QStringLiteral("area1_temple_offering"),
                QStringLiteral("area2_repair_shrine"),
                QStringLiteral("area3_investigate_spirit"),
                QStringLiteral("area4_rescue_pilgrim")
            };
            m_gameState.completeSideQuest(regionalVows.at(m_gameState.currentAreaNumber() - 1));
        }
    }
    m_overworldScene.reloadAreaFromState();
    saveMemory();
    m_audioSystem.fadeToOverworld();
    startTransition(SceneMode::Overworld);
    const QString captureScene = qEnvironmentVariable("GAULEY_CAPTURE_SCENE");
    const bool captureBoss = captureScene.compare(QStringLiteral("boss"), Qt::CaseInsensitive) == 0;
    const bool captureMiniboss = captureScene.compare(QStringLiteral("miniboss"), Qt::CaseInsensitive) == 0;
    const bool captureEncounter = captureScene.compare(QStringLiteral("encounter"), Qt::CaseInsensitive) == 0;
    const bool captureOutro = captureScene.compare(QStringLiteral("outro"), Qt::CaseInsensitive) == 0;
    const bool captureGameOver = captureScene.compare(QStringLiteral("gameover"), Qt::CaseInsensitive) == 0;
    if (captureGameOver) {
        m_gameState.setPlayerHp(0);
        startTransition(SceneMode::GameOver);
        return;
    }
    if (captureOutro) {
        const BossDefinition boss = bossDefinitionForNumber(m_gameState.bossNumber());
        m_bossOutroMs = 0;
        m_bossOutroBossNumber = m_gameState.bossNumber();
        m_bossOutroChapter = m_gameState.currentAreaNumber();
        m_bossOutroName = boss.displayName;
        m_bossOutroResultLine = boss.spareDialog;
        m_bossOutroSpared = true;
        m_bossOutroBackground = QPixmap(
            QDir(m_assetsRootPath).filePath(QStringLiteral("battle/backgrounds/%1")
                                                .arg(bossBackgroundFile(boss.idPrefix))));
        startTransition(SceneMode::BossOutro);
        return;
    }
    if (captureBoss || captureMiniboss || captureEncounter) {
        // Report/visual-QA capture only: enter the requested real encounter
        // after the overworld transition settles. Normal play never sets this.
        QTimer::singleShot(520, this, [this]() {
            const QString scene = qEnvironmentVariable("GAULEY_CAPTURE_SCENE");
            requestBattle(scene.compare(QStringLiteral("boss"), Qt::CaseInsensitive) == 0,
                          scene.compare(QStringLiteral("miniboss"), Qt::CaseInsensitive) == 0);
        });
        return;
    }
    if (qEnvironmentVariable("GAULEY_CAPTURE_DIALOG_NPC").compare(QStringLiteral("Kaji"), Qt::CaseInsensitive) == 0) {
        m_dialogSystem.startDialog(
            QStringLiteral("Kaji"),
            QStringList{QStringLiteral("The lodge needs another bundle of firewood before evening, hai?")},
            QStringLiteral("player_male.png"));
        return;
    }
    // Let the player arrive, observe, and choose whom to trust. The previous
    // opening had Maya explain the entire mythology before the village had a
    // chance to feel like a real place.
    m_dialogSystem.startDialog(
        QStringLiteral("Dorje Bell Village"),
        QStringList{
            QStringLiteral("After three days beneath monsoon clouds, %1 reaches a village of wet stone lanes, smoking kitchens, and prayer flags heavy with rain.")
                .arg(m_gameState.playerName()),
            QStringLiteral("The evening bell should be sounding. Instead, one cracked note rolls down from the pine ridge, and every conversation pauses for a breath."),
            QStringLiteral("Nobody rushes to explain it. Walk the village, listen to the people at work, and begin with whoever seems willing to talk.")
        },
        QString());
}

void GameWidget::continueGame()
{
    const QString savePath = QDir(m_saveFolderPath).filePath(QStringLiteral("world_remembers.json"));

    if (!QFile::exists(savePath)) {
        m_dialogSystem.startDialog(
            QStringLiteral("System"),
            QStringList{
                QStringLiteral("No saved journey was found."),
                QStringLiteral("Start a New Game first. Then The World Remembers will save your progress.")
            },
            QString()
        );
        m_menuIndex = 0;
        return;
    }

    if (!m_gameState.loadWorldMemory(m_saveFolderPath)) {
        m_dialogSystem.startDialog(
            QStringLiteral("Save File Error"),
            QStringList{
                QStringLiteral("The saved journey is damaged or incomplete, so Continue was cancelled."),
                QStringLiteral("The file was left untouched for recovery or testing.")
            },
            QString());
        return;
    }
    m_overworldScene.resetTransientState();
    m_gameState.setPlayerHp(qMax(1, m_gameState.playerHp()));
    m_overworldScene.reloadAreaFromState();
    syncCreatorFromState();
    m_audioSystem.fadeToOverworld();
    startTransition(SceneMode::Overworld);
}

void GameWidget::handleCharacterCreatorKey(QKeyEvent *event)
{
    const int key = event->key();

    if (key == Qt::Key_Escape) {
        m_sceneMode = SceneMode::MainMenu;
        return;
    }

    if (key == Qt::Key_Up || key == Qt::Key_W) {
        m_creatorIndex = (m_creatorIndex + 6) % 7;
        return;
    }
    if (key == Qt::Key_Down || key == Qt::Key_S) {
        m_creatorIndex = (m_creatorIndex + 1) % 7;
        return;
    }

    const bool left = key == Qt::Key_Left || key == Qt::Key_A;
    const bool right = key == Qt::Key_Right || key == Qt::Key_D;
    if (left || right) {
        const int delta = right ? 1 : -1;
        if (m_creatorIndex == 1) {
            m_creatorAvatarIndex = (m_creatorAvatarIndex + delta + static_cast<int>(avatarNames().size())) % static_cast<int>(avatarNames().size());
        } else if (m_creatorIndex == 2) {
            m_creatorSkinIndex = (m_creatorSkinIndex + delta + static_cast<int>(skinNames().size())) % static_cast<int>(skinNames().size());
        } else if (m_creatorIndex == 3) {
            m_creatorOutfitIndex = (m_creatorOutfitIndex + delta + static_cast<int>(outfitNames().size())) % static_cast<int>(outfitNames().size());
        } else if (m_creatorIndex == 4) {
            m_creatorHairIndex = (m_creatorHairIndex + delta + static_cast<int>(hairNames().size())) % static_cast<int>(hairNames().size());
        }
        return;
    }

    if (key == Qt::Key_Backspace && m_creatorIndex == 0) {
        if (!m_creatorNameDraft.isEmpty()) {
            m_creatorNameDraft.chop(1);
        }
        return;
    }

    if (key == Qt::Key_Z || key == Qt::Key_Return || key == Qt::Key_Enter) {
        if (m_creatorIndex == 0) {
            m_creatorIndex = 1;
        } else if (m_creatorIndex == 1) {
            m_creatorAvatarIndex = (m_creatorAvatarIndex + 1) % static_cast<int>(avatarNames().size());
        } else if (m_creatorIndex == 2) {
            m_creatorSkinIndex = (m_creatorSkinIndex + 1) % static_cast<int>(skinNames().size());
        } else if (m_creatorIndex == 3) {
            m_creatorOutfitIndex = (m_creatorOutfitIndex + 1) % static_cast<int>(outfitNames().size());
        } else if (m_creatorIndex == 4) {
            m_creatorHairIndex = (m_creatorHairIndex + 1) % static_cast<int>(hairNames().size());
        } else if (m_creatorIndex == 5) {
            applyCharacterCreatorAndStart();
        } else if (m_creatorIndex == 6) {
            m_sceneMode = SceneMode::MainMenu;
        }
        return;
    }

    if (m_creatorIndex == 0) {
        const QString typed = event->text();
        if (!typed.isEmpty() && typed.at(0).isPrint() && m_creatorNameDraft.size() < 18) {
            const QChar ch = typed.at(0);
            if (ch.isLetterOrNumber() || ch.isSpace() || ch == QChar('\'') || ch == QChar('-') || ch == QChar('_')) {
                m_creatorNameDraft.append(ch);
            }
        }
    }
}

void GameWidget::startTransition(SceneMode target)
{
    m_transitionTarget = target;
    m_transitionPhase = TransitionPhase::FadeOut;
    m_transitionMs = 0;
}

void GameWidget::finishTransitionSwitch()
{
    m_sceneMode = m_transitionTarget;
    m_questJournalOpen = false;

    if (m_sceneMode == SceneMode::Overworld) {
        m_audioSystem.fadeToOverworld();
    }

    if (m_sceneMode == SceneMode::Battle) {
        m_battleSystem.startBattle(m_pendingBattleScripted, m_pendingDungeonMiniboss);
        m_audioSystem.fadeToBattle(m_pendingBattleScripted || m_pendingDungeonMiniboss);
    }

    if (m_sceneMode == SceneMode::BossOutro) {
        m_audioSystem.fadeToOverworld();
    }
}

void GameWidget::requestBattle(bool scriptedBossBattle, bool dungeonMinibossBattle)
{
    // This is the combat checkpoint. Reloading it after defeat restores
    // inventory and world choices from before the first enemy attack.
    saveMemory();
    m_pendingBattleScripted = scriptedBossBattle;
    m_pendingDungeonMiniboss = dungeonMinibossBattle;
    startTransition(SceneMode::Battle);
}

void GameWidget::finishBattleIfNeeded()
{
    if (!m_battleSystem.isFinished()) {
        return;
    }

    if (m_battleSystem.result() == BattleSystem::Result::Defeated) {
        goToGameOver();
        return;
    }

    if (m_pendingBattleScripted
        && (m_battleSystem.result() == BattleSystem::Result::Killed
            || m_battleSystem.result() == BattleSystem::Result::Spared)) {
        beginBossOutro();
        return;
    }

    if (!m_battleSystem.resultDialog().isEmpty()) {
        m_dialogSystem.startDialog(m_battleSystem.enemyName(),
                                   QStringList{m_battleSystem.resultDialog()},
                                   m_battleSystem.enemyPortraitFile());
    }

    returnToOverworldAfterBattle();
    // resumeAfterBattle applies chapter endings, Spirit Realm blessings,
    // dungeon rewards, and guardian-clear state. Persist after those changes
    // so closing the game during the result dialog cannot lose the reward or
    // leave New Game+ permanently locked.
    saveMemory();
}

void GameWidget::beginBossOutro()
{
    m_bossOutroMs = 0;
    m_bossOutroBossNumber = m_gameState.bossNumber();
    m_bossOutroChapter = m_gameState.currentAreaNumber();
    m_bossOutroName = m_battleSystem.enemyName();
    m_bossOutroResultLine = m_battleSystem.resultDialog();
    m_bossOutroSpared = m_battleSystem.result() == BattleSystem::Result::Spared;
    const BossDefinition boss = bossDefinitionForNumber(m_bossOutroBossNumber);
    m_bossOutroBackground = QPixmap(
        QDir(m_assetsRootPath).filePath(QStringLiteral("battle/backgrounds/%1")
                                            .arg(bossBackgroundFile(boss.idPrefix))));

    // Resolve rewards and queue the existing chapter-specific story before
    // showing the interlude, then checkpoint the completed victory.
    m_overworldScene.resumeAfterBattle(true, false, m_bossOutroSpared);
    m_pendingBattleScripted = false;
    m_pendingDungeonMiniboss = false;
    saveMemory();
    startTransition(SceneMode::BossOutro);
}

void GameWidget::finishBossOutro()
{
    if (m_transitionPhase != TransitionPhase::None) return;
    startTransition(SceneMode::Overworld);
}

void GameWidget::returnToOverworldAfterBattle()
{
    const BattleSystem::Result result = m_battleSystem.result();
    const bool bossDefeated = m_pendingBattleScripted &&
        (result == BattleSystem::Result::Killed || result == BattleSystem::Result::Spared);
    const bool dungeonMinibossDefeated = m_pendingDungeonMiniboss &&
        (result == BattleSystem::Result::Killed || result == BattleSystem::Result::Spared);
    m_overworldScene.resumeAfterBattle(bossDefeated, dungeonMinibossDefeated,
                                       result == BattleSystem::Result::Spared);
    m_pendingBattleScripted = false;
    m_pendingDungeonMiniboss = false;
    startTransition(SceneMode::Overworld);
}

void GameWidget::goToGameOver()
{
    m_pendingBattleScripted = false;
    m_pendingDungeonMiniboss = false;
    m_sceneMode = SceneMode::GameOver;
    m_gameOverIndex = 0;
    m_audioSystem.stopMusic();
}

void GameWidget::continueFromCurrentArea()
{
    // Discard battle-time damage and consumed items by restoring the save made
    // immediately before combat. If no file is available (for example during
    // a visual test capture), safely fall back to the current in-memory state.
    const bool restored = !qEnvironmentVariableIsSet("GAULEY_CAPTURE_PATH")
        && m_gameState.loadWorldMemory(m_saveFolderPath);
    m_overworldScene.resetTransientState();
    m_gameState.setPlayerHp(m_gameState.playerMaxHp());
    if (restored) {
        m_overworldScene.reloadAreaFromState();
        syncCreatorFromState();
    } else {
        m_overworldScene.resetPlayerToCurrentAreaStart();
    }
    saveMemory();
    m_audioSystem.fadeToOverworld();
    startTransition(SceneMode::Overworld);
}

void GameWidget::saveMemory()
{
    // Visual-QA captures intentionally exercise New Game navigation but must
    // never overwrite a tester's real world_remembers.json.
    if (qEnvironmentVariableIsSet("GAULEY_CAPTURE_PATH")) return;
    if (!m_gameState.saveWorldMemory(m_saveFolderPath)) {
        qWarning() << "Could not save world memory to" << m_saveFolderPath;
    }
}

void GameWidget::routeOverworldRequests()
{
    const MapTravelRequest travel = m_overworldScene.consumeMapTravelRequest();
    if (travel.valid) beginMapTravel(travel);

    const DialogRequest dialog = m_overworldScene.consumeDialogRequest();
    if (dialog.valid) {
        m_dialogSystem.startDialog(dialog.speaker, dialog.lines, dialog.portraitFile);
        saveMemory();
    }

    const BattleRequest battle = m_overworldScene.consumeBattleRequest();
    if (battle.valid) {
        requestBattle(battle.scriptedBossBattle, battle.dungeonMinibossBattle);
    }
}

void GameWidget::beginMapTravel(const MapTravelRequest &request)
{
    m_mapTravelActive = true;
    m_mapTravelSwitched = false;
    m_mapTravelMs = 0;
    m_mapTravelFrom = request.fromArea;
    m_mapTravelTo = request.toArea;
    m_mapTravelLines = request.lines;
    m_questJournalOpen = false;
}

void GameWidget::playQueuedSounds()
{
    if (m_overworldScene.consumeStepSoundRequest()) {
        m_audioSystem.playStep();
    }
    if (m_overworldScene.consumeBellSoundRequest()) {
        m_audioSystem.playBell();
    }
    const bool battleHit = m_battleSystem.consumeHitSoundRequest();
    if (battleHit) {
        m_audioSystem.playHit();
        m_damageShakeMs = 500;
    }
    const bool battleHeal = m_battleSystem.consumeHealSoundRequest();
    if (battleHeal) {
        m_audioSystem.playHeal();
    }
}

void GameWidget::loadMenuBackground()
{
    const QString path = QDir(m_assetsRootPath).filePath(QStringLiteral("ui/menu_background.png"));
    if (m_menuBackground.load(path)) {
        // The source painting includes a scanned white paper frame. Crop it
        // before scaling so no bright strip appears at fullscreen edges.
        if (m_menuBackground.width() > 40 && m_menuBackground.height() > 40) {
            m_menuBackground = m_menuBackground.copy(12, 10,
                                                     m_menuBackground.width() - 24,
                                                     m_menuBackground.height() - 26);
        }
        qDebug() << "Menu background loaded:" << path;
    } else {
        qWarning() << "Menu background missing. Using fallback painted background:" << path;
    }
}

void GameWidget::toggleFullscreen()
{
    QWidget *top = window();
    if (!top) {
        return;
    }

    if (top->isFullScreen()) {
        enterSmallWindowMode();
    } else {
        top->showFullScreen();
    }
}

void GameWidget::enterSmallWindowMode()
{
    QWidget *top = window();
    if (!top) {
        return;
    }

    top->showNormal();
    top->resize(WindowWidth, WindowHeight);

    if (QScreen *screen = QGuiApplication::primaryScreen()) {
        const QRect screenRect = screen->availableGeometry();
        const QPoint center = screenRect.center() - QPoint(top->width() / 2, top->height() / 2);
        top->move(center);
    }
}

QRect GameWidget::scaledGameRect() const
{
    const double scaleX = static_cast<double>(width()) / static_cast<double>(WindowWidth);
    const double scaleY = static_cast<double>(height()) / static_cast<double>(WindowHeight);
    const double scale = qMin(scaleX, scaleY);

    const int scaledW = static_cast<int>(WindowWidth * scale);
    const int scaledH = static_cast<int>(WindowHeight * scale);
    const int x = (width() - scaledW) / 2;
    const int y = (height() - scaledH) / 2;

    return QRect(x, y, scaledW, scaledH);
}

QPoint GameWidget::screenToGamePoint(const QPoint &screenPoint) const
{
    const QRect target = scaledGameRect();
    if (!target.contains(screenPoint)) {
        return QPoint(-9999, -9999);
    }

    const double scale = static_cast<double>(target.width()) / static_cast<double>(WindowWidth);
    const int gameX = static_cast<int>((screenPoint.x() - target.x()) / scale);
    const int gameY = static_cast<int>((screenPoint.y() - target.y()) / scale);

    return QPoint(gameX, gameY);
}

QRect GameWidget::mainMenuButtonRect(int index) const
{
    return QRect(265, 214 + index * 54, 270, 44);
}

QRect GameWidget::newGameConfirmButtonRect(int index) const
{
    return QRect(WindowWidth / 2 - 205, 334 + index * 68, 410, 52);
}

QRect GameWidget::creatorRowRect(int index) const
{
    const QRect rightPanel(372, 122, 386, 400);
    return QRect(rightPanel.left() + 22,
                 rightPanel.top() + 47 + index * 47,
                 rightPanel.width() - 44,
                 41);
}

QRect GameWidget::settingsBackButtonRect() const
{
    return QRect(WindowWidth / 2 - 120, 458, 240, 45);
}

QRect GameWidget::settingsRowRect(int index) const
{
    if (index == 0) return QRect(174, 134, 452, 56);
    if (index == 1) return QRect(174, 202, 452, 56);
    return settingsBackButtonRect();
}

void GameWidget::adjustSelectedSetting(int delta)
{
    if (m_settingsIndex == 0) {
        m_musicVolumePercent = qBound(0, m_musicVolumePercent + delta, 100);
        m_audioSystem.setMusicVolume(m_musicVolumePercent / 100.0);
    } else if (m_settingsIndex == 1) {
        m_sfxVolumePercent = qBound(0, m_sfxVolumePercent + delta, 100);
        m_audioSystem.setSfxVolume(m_sfxVolumePercent / 100.0);
        if (delta > 0 && m_sfxVolumePercent > 0) m_audioSystem.playBell();
    } else {
        return;
    }
    QSettings preferences;
    preferences.setValue(QStringLiteral("audio/musicPercent"), m_musicVolumePercent);
    preferences.setValue(QStringLiteral("audio/sfxPercent"), m_sfxVolumePercent);
}

QRect GameWidget::gameOverButtonRect(int index) const
{
    return QRect(WindowWidth / 2 - 190, 288 + index * 66, 380, 48);
}

void GameWidget::handleMouseAt(const QPoint &gamePoint, bool clicked)
{
    if (m_transitionPhase != TransitionPhase::None || m_mapTravelActive) {
        setCursor(Qt::ArrowCursor);
        return;
    }

    bool hoveringButton = false;

    if (m_dialogSystem.isActive()) {
        hoveringButton = gamePoint.x() >= 0;
        if (clicked) {
            m_dialogSystem.handleAdvanceKey();
        }
        setCursor(hoveringButton ? Qt::PointingHandCursor : Qt::ArrowCursor);
        return;
    }

    if (m_sceneMode == SceneMode::MainMenu) {
        for (int i = 0; i < 5; ++i) {
            if (mainMenuButtonRect(i).contains(gamePoint)) {
                hoveringButton = true;
                m_menuIndex = i;
                if (clicked) {
                    if (i == 0) {
                        startNewGame();
                    } else if (i == 1) {
                        continueGame();
                    } else if (i == 2) {
                        startNewGamePlus();
                    } else if (i == 3) {
                        m_sceneMode = SceneMode::Settings;
                    } else {
                        QApplication::quit();
                    }
                }
                break;
            }
        }
    } else if (m_sceneMode == SceneMode::NewGameConfirmation) {
        for (int i = 0; i < 2; ++i) {
            if (newGameConfirmButtonRect(i).contains(gamePoint)) {
                hoveringButton = true;
                m_newGameConfirmIndex = i;
                if (clicked) applyNewGameConfirmation();
                break;
            }
        }
    } else if (m_sceneMode == SceneMode::CharacterCreator) {
        for (int i = 0; i < 7; ++i) {
            if (creatorRowRect(i).contains(gamePoint)) {
                hoveringButton = true;
                m_creatorIndex = i;
                if (clicked) {
                    if (i == 1) {
                        m_creatorAvatarIndex = (m_creatorAvatarIndex + 1) % static_cast<int>(avatarNames().size());
                    } else if (i == 2) {
                        m_creatorSkinIndex = (m_creatorSkinIndex + 1) % static_cast<int>(skinNames().size());
                    } else if (i == 3) {
                        m_creatorOutfitIndex = (m_creatorOutfitIndex + 1) % static_cast<int>(outfitNames().size());
                    } else if (i == 4) {
                        m_creatorHairIndex = (m_creatorHairIndex + 1) % static_cast<int>(hairNames().size());
                    } else if (i == 5) {
                        applyCharacterCreatorAndStart();
                    } else if (i == 6) {
                        m_sceneMode = SceneMode::MainMenu;
                    }
                }
                break;
            }
        }
    } else if (m_sceneMode == SceneMode::Settings) {
        for (int i = 0; i < 3; ++i) {
            if (settingsRowRect(i).contains(gamePoint)) {
                hoveringButton = true;
                m_settingsIndex = i;
                if (clicked) {
                    if (i == 2) {
                        m_sceneMode = SceneMode::MainMenu;
                    } else {
                        adjustSelectedSetting(gamePoint.x() < settingsRowRect(i).center().x() ? -10 : 10);
                    }
                }
                break;
            }
        }
    } else if (m_sceneMode == SceneMode::GameOver) {
        for (int i = 0; i < 2; ++i) {
            if (gameOverButtonRect(i).contains(gamePoint)) {
                hoveringButton = true;
                m_gameOverIndex = i;
                if (clicked) {
                    if (i == 0) {
                        continueFromCurrentArea();
                    } else {
                        m_sceneMode = SceneMode::MainMenu;
                    }
                }
                break;
            }
        }
    } else if (m_sceneMode == SceneMode::BossOutro) {
        if (m_bossOutroMs >= 900) {
            hoveringButton = true;
            if (clicked) finishBossOutro();
        }
    } else if (m_sceneMode == SceneMode::Overworld) {
        if (!m_questJournalOpen && clicked) {
            m_overworldScene.keyPress(Qt::Key_Z);
            routeOverworldRequests();
            m_overworldScene.keyRelease(Qt::Key_Z);
        }
    } else if (m_sceneMode == SceneMode::Battle) {
        if (gamePoint.x() >= 0) {
            hoveringButton = true;
        }
        if (clicked) {
            m_battleSystem.mousePress(QPointF(gamePoint), QSize(WindowWidth, WindowHeight));
        }
    }

    setCursor(hoveringButton ? Qt::PointingHandCursor : Qt::ArrowCursor);
}
