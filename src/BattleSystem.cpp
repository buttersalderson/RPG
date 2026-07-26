/*
    BattleSystem.cpp
    Implements playable, boss-specific Undertale-inspired battles.
*/

#include "BattleSystem.h"
#include "BossHierarchy.h"
#include "DamageSystem.h"
#include "GameState.h"

#include <QDebug>
#include <QFont>
#include <QKeyEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QLinearGradient>
#include <QPolygon>
#include <QRandomGenerator>
#include <QtMath>
#include <cmath>
#include <QtGlobal>

namespace
{
constexpr double Pi = 3.14159265358979323846;
}

BattleSystem::BattleSystem(GameState &state)
    : m_state(state),
      m_phase(Phase::Menu),
      m_result(Result::None),
      m_active(false),
      m_scriptedBossBattle(false),
      m_dungeonMinibossBattle(false),
      m_dodgeBox(250, 210, 300, 200),
      m_heartPosition(m_dodgeBox.center()),
      m_menuIndex(0),
      m_submenuIndex(0),
      m_phaseTimerMs(0),
      m_spawnTimerMs(0),
      m_patternIndex(0),
      m_enemyTurnNumber(0),
      m_attackMarker(0.0),
      m_attackMarkerVelocity(0.8),
      m_message(QStringLiteral("A guardian waits beyond the trail.")),
      m_hitSoundRequested(false),
      m_healSoundRequested(false),
      m_enemyFlashMs(0),
      m_heartInvincibleMs(0),
      m_lastDamageTaken(0),
      m_heartMoving(false),
      m_abilityCooldownMs(0),
      m_shieldMs(0),
      m_dashInvincibleMs(0),
      m_lastAnnouncedEnemyPhase(0),
      m_utilityGuardCharges(0),
      m_vowUtilityRequired(false),
      m_vowUtilityDemonstrated(true),
      m_recentHeartVelocity(0, 0),
      m_trailSampleTimerMs(0),
      m_stillnessMs(0),
      m_traceSpawnCursor(0),
      m_lastAdaptiveSegment(-1),
      m_lowHealthEnrageAnnounced(false)
{
}

void BattleSystem::load(const QString &assetsRootPath)
{
    m_assetsRootPath = assetsRootPath;
}

void BattleSystem::startBattle(bool scriptedBossBattle, bool dungeonMinibossBattle)
{
    m_enemy.loadForBattle(m_assetsRootPath, m_state, scriptedBossBattle, dungeonMinibossBattle);
    m_phase = Phase::Menu;
    m_result = Result::None;
    m_active = true;
    m_scriptedBossBattle = scriptedBossBattle;
    m_dungeonMinibossBattle = dungeonMinibossBattle;
    m_bullets.clear();
    m_particles.clear();
    m_pressedKeys.clear();
    m_menuIndex = 0;
    m_submenuIndex = 0;
    m_phaseTimerMs = 0;
    m_spawnTimerMs = 0;
    m_patternIndex = 0;
    m_enemyTurnNumber = 0;
    m_attackMarker = 0.0;
    const int bossLevel = qMax(1, m_state.bossNumber());
    m_attackMarkerVelocity = 1.20 + qMin(1.20, (bossLevel - 1) * 0.07);
    m_heartPosition = m_dodgeBox.center();
    m_message = scriptedBossBattle
        ? QStringLiteral("%1 [%2] blocks the road. Its attack rhythm is unlike the last guardian.")
              .arg(m_enemy.name(), m_enemy.rankName())
        : (dungeonMinibossBattle
               ? QStringLiteral("%1 [%2] guards the dungeon cache. Break its pattern or calm its spirit.")
                     .arg(m_enemy.name(), m_enemy.rankName())
               : QStringLiteral("A Ban Jhankri leaps from the trees! Learn its rhythm and stay calm."));
    m_enemyFlashMs = 0;
    m_heartInvincibleMs = 0;
    m_lastDamageTaken = 0;
    m_hitSoundRequested = false;
    m_healSoundRequested = false;
    m_abilityCooldownMs = 0;
    m_shieldMs = 0;
    m_dashInvincibleMs = 0;
    m_lastAnnouncedEnemyPhase = 0;
    m_utilityGuardCharges = m_state.hasUtility(QStringLiteral("thread_ward")) ? 1 : 0;
    m_vowUtilityRequired = scriptedBossBattle && m_state.currentAreaNumber() <= 4;
    m_vowUtilityDemonstrated = !m_vowUtilityRequired;
    m_heartTrail.clear();
    m_heartTrail << m_heartPosition;
    m_recentHeartVelocity = QPointF();
    m_trailSampleTimerMs = 0;
    m_stillnessMs = 0;
    m_traceSpawnCursor = 0;
    m_lastAdaptiveSegment = -1;
    m_lowHealthEnrageAnnounced = false;
    if (m_utilityGuardCharges > 0) {
        m_message += QStringLiteral(" Ganesh's thread will absorb the first unblocked hit; [2] raises a short ward.");
    }
    if (m_vowUtilityRequired) {
        m_message += QStringLiteral(" VOW GUARD: survive one turn and use [%1] %2 before attacks or ACT can reach the guardian.")
                         .arg(requiredUtilityKey()).arg(requiredUtilityName());
    }
    m_resultDialog.clear();
    qDebug() << "Battle started:" << m_enemy.name() << "boss" << m_state.bossNumber();
}

void BattleSystem::update(int deltaMs)
{
    if (!m_active) return;
    m_phaseTimerMs += deltaMs;
    m_enemyFlashMs = qMax(0, m_enemyFlashMs - deltaMs);
    m_heartInvincibleMs = qMax(0, m_heartInvincibleMs - deltaMs);
    m_abilityCooldownMs = qMax(0, m_abilityCooldownMs - deltaMs);
    m_shieldMs = qMax(0, m_shieldMs - deltaMs);
    m_dashInvincibleMs = qMax(0, m_dashInvincibleMs - deltaMs);
    updateParticles(deltaMs);

    if (m_phase == Phase::FightBar) {
        m_attackMarker += m_attackMarkerVelocity * (deltaMs / 1000.0);
        if (m_attackMarker > 1.0) {
            m_attackMarker = 1.0;
            m_attackMarkerVelocity = -std::abs(m_attackMarkerVelocity);
        } else if (m_attackMarker < 0.0) {
            m_attackMarker = 0.0;
            m_attackMarkerVelocity = std::abs(m_attackMarkerVelocity);
        }
        if (m_phaseTimerMs >= 2400) {
            m_attackMarker = 0.0;
            confirm();
        }
    } else if (m_phase == Phase::EnemyTurn) {
        updateHeart(deltaMs);
        updateEnemyTurn(deltaMs);
    }
}

void BattleSystem::draw(QPainter &painter, const QSize &viewportSize) const
{
    painter.save();
    drawBattleBackdrop(painter, viewportSize);
    drawTopArea(painter, viewportSize);
    drawDodgeBox(painter);
    drawBottomMenu(painter, viewportSize);
    drawParticles(painter);
    painter.restore();
}

void BattleSystem::drawBattleBackdrop(QPainter &painter, const QSize &viewportSize) const
{
    const QColor accent = m_enemy.accentColor().isValid() ? m_enemy.accentColor() : QColor(140, 170, 220);
    const QString id = m_enemy.id();
    const bool forest = id.startsWith(QStringLiteral("bhulu")) || id.startsWith(QStringLiteral("lemlema"));
    const bool gale = id.startsWith(QStringLiteral("setok"));
    const bool ice = id.startsWith(QStringLiteral("kiri")) || id.startsWith(QStringLiteral("simsime"));
    const bool ember = id.startsWith(QStringLiteral("khyaak"));
    const bool stone = id.startsWith(QStringLiteral("pahiro"));
    const bool crow = id.startsWith(QStringLiteral("kaalo"));

    QLinearGradient bg(0, 0, 0, viewportSize.height());
    bg.setColorAt(0.0, accent.darker(430));
    bg.setColorAt(0.48, accent.darker(610));
    bg.setColorAt(1.0, QColor(5, 6, 10));
    painter.fillRect(QRect(QPoint(0, 0), viewportSize), bg);
    painter.setRenderHint(QPainter::Antialiasing, true);

    if (forest || crow) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(crow ? QColor(13, 8, 24, 235) : QColor(9, 32, 20, 235));
        for (int x = -20; x < viewportSize.width() + 40; x += 78) {
            const int sway = static_cast<int>(qSin((x + m_phaseTimerMs / 5.0) / 90.0) * 8.0);
            painter.drawRect(QRect(x + sway, 40, 18, 370));
            painter.drawEllipse(QPoint(x + 8 + sway, 56), 62, 38);
        }
        painter.setPen(QPen(accent.darker(145), 2));
        for (int i = 0; i < 16; ++i) {
            const int x = (i * 91 + m_phaseTimerMs / 18) % (viewportSize.width() + 70) - 35;
            const int y = 68 + (i * 47) % 310;
            painter.drawArc(QRect(x, y, 24, 10), 20 * 16, 250 * 16);
        }
        if (crow) {
            painter.setBrush(QColor(2, 2, 5, 220));
            painter.setPen(Qt::NoPen);
            for (int i = 0; i < 7; ++i) {
                const int x = 80 + i * 108;
                const int y = 75 + (i % 3) * 34;
                painter.drawPolygon(QPolygon{QPoint(x - 16, y), QPoint(x, y + 8), QPoint(x + 16, y), QPoint(x, y + 2)});
            }
        }
    } else if (gale || ice) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(ice ? QColor(154, 210, 235, 42) : QColor(188, 211, 224, 34));
        painter.drawPolygon(QPolygon{QPoint(-20, 235), QPoint(145, 56), QPoint(275, 235),
                                     QPoint(430, 76), QPoint(610, 235), QPoint(720, 105),
                                     QPoint(830, 235), QPoint(830, 310), QPoint(-20, 310)});
        painter.setPen(QPen(accent.lighter(145), ice ? 2 : 3, Qt::SolidLine, Qt::RoundCap));
        if (ice) {
            for (int i = 0; i < 26; ++i) {
                const int x = (i * 73 + m_phaseTimerMs / 10) % (viewportSize.width() + 40) - 20;
                const int y = (i * 41 + m_phaseTimerMs / 17) % 410;
                painter.drawLine(x - 4, y, x + 4, y);
                painter.drawLine(x, y - 4, x, y + 4);
            }
        } else {
            for (int y = 78; y < 380; y += 58) {
                const int drift = (m_phaseTimerMs / 8 + y * 3) % 150;
                painter.drawArc(QRect(-80 + drift, y, 470, 45), 15 * 16, 145 * 16);
                painter.drawArc(QRect(340 + drift / 2, y + 20, 390, 38), 15 * 16, 145 * 16);
            }
        }
    } else if (ember) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(4, 3, 8, 235));
        for (int x = 0; x < viewportSize.width(); x += 60) {
            const int length = 45 + (x * 17) % 90;
            painter.drawPolygon(QPolygon{QPoint(x, 0), QPoint(x + 48, 0), QPoint(x + 24, length)});
        }
        for (int i = 0; i < 28; ++i) {
            const int x = (i * 97 + m_phaseTimerMs / 6) % viewportSize.width();
            const int y = 410 - ((i * 61 + m_phaseTimerMs / 4) % 360);
            painter.setBrush(QColor(255, 104 + (i % 4) * 24, 45, 90 + (i % 3) * 45));
            painter.drawEllipse(QPoint(x, y), 2 + i % 3, 4 + i % 5);
        }
    } else if (stone) {
        painter.setPen(QPen(accent.darker(160), 3));
        painter.setBrush(QColor(38, 31, 23, 190));
        for (int y = 30; y < 420; y += 70) {
            for (int x = -25 + ((y / 70) % 2) * 38; x < viewportSize.width(); x += 82) {
                painter.drawPolygon(QPolygon{QPoint(x, y + 12), QPoint(x + 36, y), QPoint(x + 75, y + 18),
                                              QPoint(x + 66, y + 58), QPoint(x + 17, y + 62)});
            }
        }
        painter.setPen(QPen(accent.lighter(120), 2));
        for (int x = 70; x < viewportSize.width(); x += 145) {
            QPainterPath crack(QPointF(x, 35));
            crack.lineTo(x - 13, 94); crack.lineTo(x + 10, 138); crack.lineTo(x - 7, 205);
            painter.drawPath(crack);
        }
    } else {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(accent.red(), accent.green(), accent.blue(), 58), 2));
        const QPoint center(viewportSize.width() / 2, 205);
        for (int radius = 55; radius < 360; radius += 52) painter.drawEllipse(center, radius, radius);
    }

    // A themed horizon remains visible around the battle panels without
    // competing with bullets and text.
    QLinearGradient shade(0, 170, 0, viewportSize.height());
    shade.setColorAt(0.0, QColor(0, 0, 0, 0));
    shade.setColorAt(0.48, QColor(0, 0, 0, 80));
    shade.setColorAt(1.0, QColor(0, 0, 0, 215));
    painter.fillRect(QRect(QPoint(0, 150), QSize(viewportSize.width(), viewportSize.height() - 150)), shade);
}

void BattleSystem::keyPress(int key)
{
    if (!m_active) return;
    if (m_phase == Phase::EnemyTurn && tryUsePathAbility(key)) return;
    m_pressedKeys.insert(key);

    if (key == Qt::Key_Left || key == Qt::Key_A) {
        if (m_phase == Phase::Menu) m_menuIndex = (m_menuIndex + 3) % 4;
    } else if (key == Qt::Key_Right || key == Qt::Key_D) {
        if (m_phase == Phase::Menu) m_menuIndex = (m_menuIndex + 1) % 4;
    } else if (key == Qt::Key_Up || key == Qt::Key_W) {
        if (m_phase == Phase::ActMenu || m_phase == Phase::ItemMenu || m_phase == Phase::MercyMenu) m_submenuIndex = qMax(0, m_submenuIndex - 1);
    } else if (key == Qt::Key_Down || key == Qt::Key_S) {
        int count = 0;
        if (m_phase == Phase::ActMenu) count = static_cast<int>(currentActOptions().size());
        if (m_phase == Phase::ItemMenu) count = static_cast<int>(itemOptions().size());
        if (m_phase == Phase::MercyMenu) count = static_cast<int>(mercyOptions().size());
        if (count > 0) m_submenuIndex = qMin(count - 1, m_submenuIndex + 1);
    } else if (key == Qt::Key_Z || key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Space) {
        confirm();
    } else if (key == Qt::Key_Escape) {
        cancelSubmenu();
    }
}

void BattleSystem::keyRelease(int key)
{
    m_pressedKeys.remove(key);
}


void BattleSystem::mousePress(const QPointF &logicalPosition, const QSize &viewportSize)
{
    if (!m_active) {
        return;
    }

    const QPoint point = logicalPosition.toPoint();

    if (m_phase == Phase::Menu) {
        for (int i = 0; i < 4; ++i) {
            if (battleMenuButtonRect(i).contains(point)) {
                m_menuIndex = i;
                confirm();
                return;
            }
        }
        return;
    }

    if (m_phase == Phase::FightBar) {
        const QRect bar(viewportSize.width() / 2 - 170, 456, 340, 26);
        if (bar.adjusted(-20, -30, 20, 30).contains(point)) {
            confirm();
        }
        return;
    }

    if (m_phase == Phase::ActMenu || m_phase == Phase::ItemMenu || m_phase == Phase::MercyMenu) {
        const int count = submenuOptionCount();
        for (int i = 0; i < count; ++i) {
            if (submenuRowRect(i, viewportSize).contains(point)) {
                m_submenuIndex = i;
                confirm();
                return;
            }
        }

        const QRect panel(viewportSize.width() / 2 - 210, 420, 420, 142);
        if (!panel.contains(point)) {
            cancelSubmenu();
        }
    }
}

bool BattleSystem::isActive() const { return m_active; }
bool BattleSystem::isFinished() const { return m_result != Result::None; }
BattleSystem::Result BattleSystem::result() const { return m_result; }
QString BattleSystem::resultDialog() const { return m_resultDialog; }
QString BattleSystem::enemyId() const { return m_enemy.id(); }
QString BattleSystem::enemyName() const { return m_enemy.name(); }
QString BattleSystem::enemyPortraitFile() const { return m_enemy.portraitFile(); }
int BattleSystem::enemyHp() const { return m_enemy.hp(); }
bool BattleSystem::vowGuardActive() const { return m_vowUtilityRequired && !m_vowUtilityDemonstrated; }
bool BattleSystem::mercyAvailable() const { return m_enemy.canSpare() && !vowGuardActive(); }
bool BattleSystem::mercySealedByVowGuard() const { return m_enemy.canSpare() && vowGuardActive(); }

bool BattleSystem::consumeHitSoundRequest()
{
    const bool requested = m_hitSoundRequested;
    m_hitSoundRequested = false;
    return requested;
}

bool BattleSystem::consumeHealSoundRequest()
{
    const bool requested = m_healSoundRequested;
    m_healSoundRequested = false;
    return requested;
}

void BattleSystem::drawTopArea(QPainter &painter, const QSize &viewportSize) const
{
    const QRect topPanel(20, 18, viewportSize.width() - 40, 194);
    const QColor accent = m_enemy.accentColor().isValid() ? m_enemy.accentColor() : QColor(160, 90, 90);
    QColor panelTone = accent.darker(650);
    panelTone.setAlpha(236);
    painter.fillRect(topPanel, panelTone);
    QColor lowerAccent = accent.darker(235); lowerAccent.setAlpha(218);
    QColor upperAccent = accent.darker(175); upperAccent.setAlpha(218);
    painter.fillRect(QRect(topPanel.left(), topPanel.bottom() - 36, topPanel.width(), 18), lowerAccent);
    painter.fillRect(QRect(topPanel.left(), topPanel.bottom() - 18, topPanel.width(), 18), upperAccent);
    painter.setPen(QPen(accent.lighter(150), 2));
    painter.drawRect(topPanel.adjusted(0, 0, -1, -1));

    painter.setPen(QColor(255, 248, 225));
    painter.setFont(QFont(QStringLiteral("Cinzel"), 15, QFont::DemiBold));
    painter.drawText(QRect(0, 24, viewportSize.width(), 28), Qt::AlignCenter, m_enemy.name());

    const EnemyMood mood = enemyMood();
    int bob = static_cast<int>(std::sin(m_phaseTimerMs / 180.0) * 4.0);
    int shake = 0;
    if (mood == EnemyMood::Hurt) {
        shake = static_cast<int>(std::sin(m_enemyFlashMs / 24.0) * 9.0);
        bob = 5;
    } else if (mood == EnemyMood::Angry) {
        shake = ((m_phaseTimerMs / 55) % 3) - 1;
        bob = static_cast<int>(std::sin(m_phaseTimerMs / 95.0) * 5.0);
    } else if (mood == EnemyMood::Sad) {
        bob = 8 + static_cast<int>(std::sin(m_phaseTimerMs / 320.0) * 2.0);
    }
    QRect enemyRect(viewportSize.width() / 2 - 96 + shake, 44 + bob, 192, 148);
    if (mood == EnemyMood::Hurt) enemyRect = enemyRect.adjusted(-7, 11, 7, -3);
    if (mood == EnemyMood::Angry) enemyRect = enemyRect.adjusted(-4, -3, 4, 3);

    QColor aura = m_enemy.accentColor();
    if (mood == EnemyMood::Angry) aura = QColor(255, 68, 52);
    if (mood == EnemyMood::Sad) aura = QColor(82, 145, 230);
    painter.setPen(QPen(QColor(aura.red(), aura.green(), aura.blue(), 130), 2));
    painter.setBrush(QColor(aura.red(), aura.green(), aura.blue(), 28));
    painter.drawEllipse(enemyRect.adjusted(18, 4, -18, 4));
    for (int ring = 0; ring < qMin(3, m_enemy.visualVariant()); ++ring) {
        painter.setBrush(Qt::NoBrush);
        painter.drawEllipse(enemyRect.adjusted(12 - ring * 5, -2 - ring * 4,
                                               -12 + ring * 5, 10 + ring * 4));
    }
    QPixmap enemySprite = m_enemy.sprite();
    if (mood == EnemyMood::Hurt && !m_enemy.hurtSprite().isNull()) enemySprite = m_enemy.hurtSprite();
    else if (mood == EnemyMood::Angry && !m_enemy.angrySprite().isNull()) enemySprite = m_enemy.angrySprite();
    else if (mood == EnemyMood::Sad && !m_enemy.sadSprite().isNull()) enemySprite = m_enemy.sadSprite();
    if (!enemySprite.isNull()) {
        QSize spriteSize = enemySprite.size();
        spriteSize.scale(enemyRect.size(), Qt::KeepAspectRatio);
        const QRect fitted(enemyRect.center().x() - spriteSize.width() / 2,
                           enemyRect.bottom() - spriteSize.height() + 1,
                           spriteSize.width(), spriteSize.height());
        if (mood == EnemyMood::Sad) {
            painter.save();
            painter.translate(fitted.center());
            painter.rotate(-3.5);
            painter.translate(-fitted.center());
            painter.drawPixmap(fitted, enemySprite);
            painter.restore();
        } else {
            painter.drawPixmap(fitted, enemySprite);
        }
    } else {
        painter.setPen(QPen(QColor(210, 245, 255), 3));
        painter.setBrush(QColor(60, 110, 145));
        painter.drawEllipse(enemyRect.adjusted(20, 0, -20, 0));
        painter.setFont(QFont(QStringLiteral("Arial"), 11, QFont::Bold));
        painter.drawText(enemyRect, Qt::AlignCenter, QStringLiteral("SPIRIT"));
    }
    if (m_enemyFlashMs > 0) {
        painter.fillRect(enemyRect, QColor(255, 80, 80, 55));
    }
    painter.setFont(QFont(QStringLiteral("Arial"), 9, QFont::Bold));
    if (mood == EnemyMood::Angry) {
        painter.setPen(QPen(QColor(255, 92, 65), 3));
        painter.drawLine(enemyRect.left() + 28, enemyRect.top() + 22, enemyRect.left() + 13, enemyRect.top() + 8);
        painter.drawLine(enemyRect.right() - 28, enemyRect.top() + 22, enemyRect.right() - 13, enemyRect.top() + 8);
    } else if (mood == EnemyMood::Sad) {
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(90, 185, 255, 210));
        painter.drawEllipse(QPointF(enemyRect.center().x() - 30, enemyRect.top() + 54), 4, 8);
        painter.drawEllipse(QPointF(enemyRect.center().x() + 31, enemyRect.top() + 60), 3, 7);
    } else if (mood == EnemyMood::Hurt) {
        painter.setPen(QPen(QColor(255, 225, 110), 3));
        painter.drawLine(enemyRect.left() - 8, enemyRect.center().y(), enemyRect.left() - 24, enemyRect.center().y() - 8);
        painter.drawLine(enemyRect.right() + 8, enemyRect.center().y(), enemyRect.right() + 24, enemyRect.center().y() - 8);
    }

    const int hpWidth = 390;
    const QRect hpBack(viewportSize.width() / 2 - hpWidth / 2, 176, hpWidth, 16);
    const int fill = static_cast<int>(hpWidth * (static_cast<double>(qMax(0, m_enemy.hp())) / qMax(1, m_enemy.maxHp())));
    painter.fillRect(hpBack, QColor(60, 45, 55));
    painter.fillRect(QRect(hpBack.left(), hpBack.top(), fill, hpBack.height()), QColor(225, 70, 95));
    painter.setPen(QPen(QColor(255, 255, 255, 190), 1));
    painter.drawRect(hpBack.adjusted(0, 0, -1, -1));

    painter.setFont(QFont(QStringLiteral("Arial"), 9, QFont::Bold));
    painter.setPen(QColor(230, 235, 240));
    painter.drawText(QRect(hpBack.left(), hpBack.top() - 18, hpBack.width(), 16), Qt::AlignCenter,
                     QStringLiteral("%1  HP %2/%3  ATK %4  DEF %5  SPD %6")
                         .arg(m_enemy.rankName())
                         .arg(m_enemy.displayValue(m_enemy.hp()))
                         .arg(m_enemy.displayValue(m_enemy.maxHp()))
                         .arg(m_enemy.displayValue(effectiveEnemyDamage()))
                         .arg(m_enemy.defense())
                         .arg(m_enemy.projectileSpeed(), 0, 'f', 1));

    const QRect playerCard(viewportSize.width() - 230, 42, 190, 54);
    painter.setBrush(QColor(0, 0, 0, 150));
    painter.setPen(QPen(QColor(240, 220, 170, 90), 1));
    painter.drawRoundedRect(playerCard, 10, 10);
    painter.setPen(QColor(245, 245, 235));
    painter.drawText(QRect(playerCard.left(), playerCard.top() + 6, playerCard.width(), 16), Qt::AlignCenter,
                     QStringLiteral("%1   STR %2").arg(m_state.playerName()).arg(m_state.playerStrength()));
    const QRect playerHp(playerCard.left() + 15, playerCard.top() + 30, playerCard.width() - 30, 12);
    const int playerFill = static_cast<int>(playerHp.width() * (static_cast<double>(qMax(0, m_state.playerHp())) / qMax(1, m_state.playerMaxHp())));
    painter.fillRect(playerHp, QColor(60, 35, 45));
    painter.fillRect(QRect(playerHp.left(), playerHp.top(), playerFill, playerHp.height()), QColor(70, 220, 110));
    painter.setPen(QPen(QColor(255, 255, 255, 160), 1));
    painter.drawRect(playerHp.adjusted(0, 0, -1, -1));
    painter.setPen(QColor(235, 245, 235));
    painter.drawText(QRect(playerHp.left(), playerHp.top() + 12, playerHp.width(), 15), Qt::AlignCenter,
                     QStringLiteral("HP %1/%2").arg(m_state.playerHp()).arg(m_state.playerMaxHp()));

    if (m_phase == Phase::EnemyTurn) {
        const int remaining = qMax(0, enemyTurnDurationMs() - m_phaseTimerMs);
        painter.setPen(QColor(255, 230, 140));
        painter.drawText(QRect(40, 52, 180, 18), Qt::AlignLeft,
                         QStringLiteral("Survive: %1.%2s  Hold Shift to micro-dodge")
                             .arg(remaining / 1000)
                             .arg((remaining % 1000) / 100));
    }
}
void BattleSystem::drawDodgeBox(QPainter &painter) const
{
    painter.setPen(QPen(QColor(255, 255, 255), 3));
    painter.setBrush(QColor(0, 0, 0, 235));
    painter.drawRoundedRect(m_dodgeBox, 4, 4);

    painter.setPen(QPen(QColor(255, 255, 255, 24), 1));
    for (int x = static_cast<int>(m_dodgeBox.left()) + 30; x < m_dodgeBox.right(); x += 30) {
        painter.drawLine(QPointF(x, m_dodgeBox.top()), QPointF(x, m_dodgeBox.bottom()));
    }
    for (int y = static_cast<int>(m_dodgeBox.top()) + 25; y < m_dodgeBox.bottom(); y += 25) {
        painter.drawLine(QPointF(m_dodgeBox.left(), y), QPointF(m_dodgeBox.right(), y));
    }

    if (m_vowUtilityRequired && !m_vowUtilityDemonstrated) {
        painter.setBrush(QColor(18, 12, 7, 220));
        painter.setPen(QPen(QColor(246, 189, 75), 1));
        const QRectF vowLabel(m_dodgeBox.center().x() - 116, m_dodgeBox.top() + 6, 232, 20);
        painter.drawRoundedRect(vowLabel, 6, 6);
        painter.setFont(QFont(QStringLiteral("Cinzel"), 7, QFont::DemiBold));
        painter.drawText(vowLabel, Qt::AlignCenter,
                         QStringLiteral("VOW GUARD — use [%1] %2")
                             .arg(requiredUtilityKey()).arg(requiredUtilityName()));
    }

    // Show the route the boss is currently reading. During an echo attack the
    // trail becomes brighter, giving the player time to leave their old path.
    if (m_phase == Phase::EnemyTurn && m_heartTrail.size() >= 2) {
        QPolygonF trail;
        for (const QPointF &point : m_heartTrail) trail << point;
        const QColor accent = m_enemy.accentColor();
        painter.setBrush(Qt::NoBrush);
        painter.setPen(QPen(QColor(accent.red(), accent.green(), accent.blue(),
                                   m_patternIndex == 11 ? 118 : 34),
                            m_patternIndex == 11 ? 2 : 1, Qt::DashLine));
        painter.drawPolyline(trail);
    }

    for (const Bullet &bullet : m_bullets) {
        painter.save();
        if (bullet.type == 11) {
            const bool warning = bullet.ageMs < bullet.warningMs;
            const double pulse = 3.0 + std::sin(bullet.ageMs / 75.0) * 2.0;
            painter.setBrush(warning ? QColor(bullet.color.red(), bullet.color.green(), bullet.color.blue(), 28)
                                     : QColor(bullet.color.red(), bullet.color.green(), bullet.color.blue(), 180));
            painter.setPen(QPen(warning ? QColor(255, 232, 130, 210) : QColor(255, 94, 74, 235),
                                warning ? 2 : 3, warning ? Qt::DashLine : Qt::SolidLine));
            painter.drawEllipse(bullet.position, bullet.radius + pulse, bullet.radius + pulse);
            painter.drawLine(QPointF(bullet.position.x() - bullet.radius - 5, bullet.position.y()),
                             QPointF(bullet.position.x() + bullet.radius + 5, bullet.position.y()));
            painter.drawLine(QPointF(bullet.position.x(), bullet.position.y() - bullet.radius - 5),
                             QPointF(bullet.position.x(), bullet.position.y() + bullet.radius + 5));
            painter.restore();
            continue;
        }
        if (bullet.behavior == 1 && bullet.ageMs < 520) {
            painter.setPen(QPen(QColor(255, 100, 82, 105), 1, Qt::DashLine));
            painter.drawLine(bullet.position, bullet.target);
        }
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(bullet.color.red(), bullet.color.green(), bullet.color.blue(), 70));
        painter.drawEllipse(bullet.position, bullet.radius + 5, bullet.radius + 5);
        painter.setBrush(bullet.color);
        if (bullet.collisionRule != 0) {
            painter.setPen(QPen(Qt::white, 2));
            painter.setBrush(Qt::NoBrush);
            painter.drawEllipse(bullet.position, bullet.radius, bullet.radius);
        } else if (bullet.type == 4) {
            QRectF rock(bullet.position.x() - bullet.radius, bullet.position.y() - bullet.radius,
                        bullet.radius * 2.0, bullet.radius * 2.0);
            painter.setPen(QPen(QColor(80, 80, 80), 1));
            painter.drawRoundedRect(rock, 3, 3);
        } else {
            painter.drawEllipse(bullet.position, bullet.radius, bullet.radius);
        }
        painter.restore();
    }

    const bool blinkOff = (m_heartInvincibleMs > 0) && ((m_heartInvincibleMs / 80) % 2 == 0);
    if (!blinkOff) {
        painter.setBrush(QColor(235, 35, 60));
        painter.setPen(QPen(Qt::white, 1));
        const QPointF heart[4] = {
            QPointF(m_heartPosition.x(), m_heartPosition.y() - 8),
            QPointF(m_heartPosition.x() + 9, m_heartPosition.y()),
            QPointF(m_heartPosition.x(), m_heartPosition.y() + 11),
            QPointF(m_heartPosition.x() - 9, m_heartPosition.y())
        };
        painter.drawPolygon(heart, 4);
    }

    if (m_heartInvincibleMs > 0) {
        painter.setPen(QColor(255, 215, 90));
        painter.setFont(QFont(QStringLiteral("Arial"), 9, QFont::Bold));
        painter.drawText(QRectF(m_heartPosition.x() - 52, m_heartPosition.y() - 35, 104, 18).toRect(),
                         Qt::AlignCenter, QStringLiteral("-%1 HP").arg(m_lastDamageTaken));
    }
    if (m_shieldMs > 0) {
        painter.setBrush(QColor(85, 175, 255, 45));
        painter.setPen(QPen(QColor(130, 215, 255), 3));
        painter.drawEllipse(m_heartPosition, 20, 20);
    }
    QStringList availableUtilities;
    if (m_state.upgradeRank(QStringLiteral("Warrior")) > 0 || m_state.hasUtility(QStringLiteral("wind_step")))
        availableUtilities << QStringLiteral("1 Wind Step");
    if (m_state.upgradeRank(QStringLiteral("Guardian")) > 0 || m_state.hasUtility(QStringLiteral("thread_ward")))
        availableUtilities << QStringLiteral("2 Thread Ward");
    if (m_state.upgradeRank(QStringLiteral("Shaman")) > 0 || m_state.hasUtility(QStringLiteral("hearth_prayer")))
        availableUtilities << QStringLiteral("3 Hearth Prayer");
    if (m_state.upgradeRank(QStringLiteral("Shaman")) >= 3 || m_state.hasUtility(QStringLiteral("spirit_sight")))
        availableUtilities << QStringLiteral("4 Spirit Sight");
    painter.setFont(QFont(QStringLiteral("Arial"), 8, QFont::Bold));
    painter.setPen(m_abilityCooldownMs > 0 ? QColor(135, 140, 150) : QColor(255, 222, 130));
    painter.drawText(QRectF(m_dodgeBox.left(), m_dodgeBox.bottom() + 2, m_dodgeBox.width(), 16),
                     Qt::AlignCenter,
                     QStringLiteral("%1%2")
                         .arg(availableUtilities.isEmpty() ? QStringLiteral("No utilities unlocked")
                                                           : availableUtilities.join(QStringLiteral("   ")),
                              m_abilityCooldownMs > 0 ? QStringLiteral("  [cooldown]") : QString()));
}
void BattleSystem::drawBottomMenu(QPainter &painter, const QSize &viewportSize) const
{
    const QRect messagePanel(38, 412, viewportSize.width() - 76, 64);
    painter.setBrush(QColor(10, 12, 20, 220));
    painter.setPen(QPen(QColor(240, 220, 170, 120), 2));
    painter.drawRoundedRect(messagePanel, 12, 12);
    painter.setPen(QColor(245, 245, 235));
    painter.setFont(QFont(QStringLiteral("Arial"), 12, QFont::Bold));
    painter.drawText(messagePanel.adjusted(18, 6, -18, -6), Qt::TextWordWrap | Qt::AlignCenter, m_message);

    const QStringList labels{QStringLiteral("FIGHT"), QStringLiteral("ACT"), QStringLiteral("ITEM"), QStringLiteral("MERCY")};
    const QStringList hints{QStringLiteral("precision slider"),
                            QStringLiteral("tire enemy"), QStringLiteral("heal/tools"), QStringLiteral("spare/flee")};
    for (int i = 0; i < labels.size(); ++i) {
        const QRect rect = battleMenuButtonRect(i);
        const bool selected = (i == m_menuIndex && m_phase == Phase::Menu);
        QColor top = selected ? QColor(255, 210, 80) : QColor(28, 32, 46, 238);
        QColor bottom = selected ? QColor(210, 135, 35) : QColor(10, 12, 22, 238);
        if (labels.at(i) == QStringLiteral("MERCY") && mercyAvailable()) {
            top = QColor(255, 235, 105);
            bottom = QColor(220, 180, 55);
        }
        QLinearGradient g(rect.topLeft(), rect.bottomLeft());
        g.setColorAt(0, top);
        g.setColorAt(1, bottom);
        painter.setBrush(g);
        painter.setPen(QPen(selected ? QColor(255, 250, 220) : QColor(170, 180, 195), selected ? 3 : 2));
        painter.drawRoundedRect(rect, 12, 12);
        painter.setFont(QFont(QStringLiteral("Arial"), 13, QFont::Bold));
        painter.setPen(selected ? QColor(25, 18, 12) : QColor(245, 245, 245));
        painter.drawText(rect.adjusted(0, 3, 0, -13), Qt::AlignCenter, labels.at(i));
        painter.setFont(QFont(QStringLiteral("Arial"), 8));
        painter.drawText(rect.adjusted(0, 25, 0, -2), Qt::AlignCenter, hints.at(i));
    }

    if (m_phase == Phase::FightBar) drawFightBar(painter, viewportSize);
    if (m_phase == Phase::ActMenu) drawSubmenu(painter, viewportSize, currentActOptions(), QStringLiteral("ACT - phase choices change with the boss"));
    if (m_phase == Phase::ItemMenu) drawSubmenu(painter, viewportSize, itemOptions(), QStringLiteral("ITEM - inventory"));
    if (m_phase == Phase::MercyMenu) drawSubmenu(painter, viewportSize, mercyOptions(), QStringLiteral("MERCY"));
}
void BattleSystem::drawFightBar(QPainter &painter, const QSize &viewportSize) const
{
    const QRect panel(viewportSize.width() / 2 - 230, 438, 460, 58);
    painter.setBrush(QColor(0, 0, 0, 235));
    painter.setPen(QPen(QColor(255, 255, 255, 200), 2));
    painter.drawRoundedRect(panel, 10, 10);

    const QRect bar(panel.left() + 36, panel.top() + 23, panel.width() - 72, 18);
    painter.setPen(QPen(Qt::white, 2));
    painter.setBrush(QColor(45, 45, 55));
    painter.drawRect(bar);
    const double tolerance = m_scriptedBossBattle
        ? bossStrikeTolerance(m_state.bossNumber()) : 0.08;
    const int goodHalfWidth = qMax(1, qRound(bar.width() * tolerance));
    const int perfectHalfWidth = qMax(1, qRound(bar.width() * tolerance * (0.025 / 0.08)));
    painter.fillRect(QRect(bar.center().x() - goodHalfWidth, bar.top() + 4,
                           goodHalfWidth * 2, bar.height() - 8), QColor(215, 175, 65, 120));
    painter.fillRect(QRect(bar.center().x() - perfectHalfWidth, bar.top() + 2,
                           perfectHalfWidth * 2, bar.height() - 4), QColor(95, 210, 115));
    const int markerX = bar.left() + static_cast<int>(m_attackMarker * bar.width());
    painter.fillRect(QRect(markerX - 3, bar.top() - 8, 6, bar.height() + 16), QColor(255, 245, 90));
    painter.setFont(QFont(QStringLiteral("Arial"), 10, QFont::Bold));
    painter.setPen(QColor(245, 245, 235));
    painter.drawText(QRect(panel.left(), panel.top() + 3, panel.width(), 18), Qt::AlignCenter,
                     QStringLiteral("Fast strike: narrow gold = GOOD, tiny green = PERFECT"));
}

void BattleSystem::drawSubmenu(QPainter &painter, const QSize &viewportSize, const QStringList &options, const QString &title) const
{
    const QRect panel(viewportSize.width() / 2 - 210, 420, 420, 142);
    painter.setBrush(QColor(10, 10, 18, 246));
    painter.setPen(QPen(QColor(255, 245, 200), 2));
    painter.drawRoundedRect(panel, 12, 12);
    painter.setFont(QFont(QStringLiteral("Arial"), 11, QFont::Bold));
    painter.setPen(QColor(255, 230, 150));
    painter.drawText(QRect(panel.left(), panel.top() + 8, panel.width(), 20), Qt::AlignCenter, title);
    painter.setFont(QFont(QStringLiteral("Arial"), 11, QFont::Bold));
    for (int i = 0; i < options.size(); ++i) {
        const QRect row = submenuRowRect(i, viewportSize);
        const bool selected = i == m_submenuIndex;
        painter.setBrush(selected ? QColor(225, 165, 55, 210) : QColor(25, 28, 40, 190));
        painter.setPen(QPen(selected ? QColor(255, 245, 210) : QColor(110, 120, 135), 1));
        painter.drawRoundedRect(row, 7, 7);
        painter.setPen(selected ? QColor(20, 15, 10) : QColor(240, 240, 240));
        painter.drawText(row.adjusted(12, 0, -12, 0), Qt::AlignLeft | Qt::AlignVCenter,
                         QStringLiteral("%1  %2").arg(selected ? QStringLiteral("▶") : QStringLiteral(" ")).arg(options.at(i)));
    }
}
void BattleSystem::drawParticles(QPainter &painter) const
{
    painter.setPen(Qt::NoPen);
    for (const Particle &particle : m_particles) {
        painter.setBrush(particle.color);
        painter.drawEllipse(particle.position, 3, 3);
    }
}


QRect BattleSystem::battleMenuButtonRect(int index) const
{
    return QRect(82 + index * 170, 500, 130, 48);
}

QRect BattleSystem::submenuRowRect(int index, const QSize &viewportSize) const
{
    const QRect panel(viewportSize.width() / 2 - 210, 420, 420, 142);
    return QRect(panel.left() + 32,
                 panel.top() + 36 + index * 29,
                 panel.width() - 64,
                 25);
}

QStringList BattleSystem::currentActOptions() const
{
    QStringList options = m_enemy.actOptions();
    if (enemyPhase() >= 2) options << QStringLiteral("Hear the Hidden Sorrow");
    else if (enemyPhase() >= 1) options << QStringLiteral("Stand Without Striking");
    return options;
}

int BattleSystem::submenuOptionCount() const
{
    if (m_phase == Phase::ActMenu) {
        return static_cast<int>(currentActOptions().size());
    }
    if (m_phase == Phase::ItemMenu) {
        return static_cast<int>(itemOptions().size());
    }
    if (m_phase == Phase::MercyMenu) {
        return static_cast<int>(mercyOptions().size());
    }
    return 0;
}

void BattleSystem::confirm()
{
    if (m_phase == Phase::Victory || m_phase == Phase::Defeat) return;

    if (m_phase == Phase::Menu) {
        m_submenuIndex = 0;
        if (m_menuIndex == 0) {
            m_phase = Phase::FightBar;
            m_phaseTimerMs = 0;
            m_attackMarker = 0.0;
            m_attackMarkerVelocity = std::abs(m_attackMarkerVelocity);
            m_message = QStringLiteral("Stop the slider inside the center target.");
        } else if (m_menuIndex == 1) {
            m_phase = Phase::ActMenu;
        } else if (m_menuIndex == 2) {
            m_phase = Phase::ItemMenu;
        } else {
            m_phase = Phase::MercyMenu;
        }
        return;
    }

    if (m_phase == Phase::FightBar) {
        QString message;
        int damage = 0;
        if (m_vowUtilityRequired && !m_vowUtilityDemonstrated) {
            message = QStringLiteral("The Vow Guard turns the strike aside. During the dodge turn, use [%1] %2 to make the guardian vulnerable.")
                          .arg(requiredUtilityKey()).arg(requiredUtilityName());
        } else {
            const double bossTimingScale = m_scriptedBossBattle
                ? 0.08 / bossStrikeTolerance(m_state.bossNumber()) : 1.0;
            const double widenedMarker = 0.5 + (m_attackMarker - 0.5)
                                         * bossTimingScale
                                         * qMax(0.62, 1.0 - m_state.upgradeRank(QStringLiteral("Warrior")) * 0.07);
            damage = m_enemy.receiveFightDamage(widenedMarker,
                                                m_state.playerStrength() + m_state.fightPowerBonus(), &message);
        }
        m_enemyFlashMs = damage > 0 ? 520 : 0;
        if (m_enemy.isDefeated()) {
            finishKilled();
        } else {
            startEnemyTurn(message);
        }
        return;
    }

    if (m_phase == Phase::ActMenu) {
        if (m_vowUtilityRequired && !m_vowUtilityDemonstrated) {
            startEnemyTurn(QStringLiteral("The Vow Guard muffles your words. Survive and use [%1] %2; then the guardian can hear your ACT choices.")
                               .arg(requiredUtilityKey()).arg(requiredUtilityName()));
            return;
        }
        const int baseCount = static_cast<int>(m_enemy.actOptions().size());
        if (m_submenuIndex >= baseCount && enemyPhase() >= 2) {
            m_enemy.setPacified();
            startEnemyTurn(QStringLiteral("You listen beneath the anger and name the boss's hidden sorrow. SPARE is ready."));
        } else if (m_submenuIndex >= baseCount && enemyPhase() >= 1) {
            startEnemyTurn(QStringLiteral("You stand firm without striking back. %1")
                               .arg(m_enemy.performAct(0, 1 + m_state.actPowerBonus())));
        } else {
            startEnemyTurn(m_enemy.performAct(m_submenuIndex, m_state.actPowerBonus()));
        }
        return;
    }

    if (m_phase == Phase::ItemMenu) {
        const QStringList options = itemOptions();
        if (m_submenuIndex >= 0 && m_submenuIndex < options.size()) {
            const QString selected = options.at(m_submenuIndex);
            if (selected == QStringLiteral("BACK")) {
                cancelSubmenu();
                return;
            }
            if (selected == QStringLiteral("Khukuri")
                && m_vowUtilityRequired && !m_vowUtilityDemonstrated) {
                startEnemyTurn(QStringLiteral("The Vow Guard turns the Khukuri aside without consuming it. Use [%1] %2 first.")
                                   .arg(requiredUtilityKey()).arg(requiredUtilityName()));
                return;
            }
            const int beforeHp = m_state.playerHp();
            const QString message = m_enemy.useItem(selected, m_state);
            if (m_state.playerHp() > beforeHp) m_healSoundRequested = true;
            if (selected == QStringLiteral("Khukuri")) m_enemyFlashMs = 520;
            if (m_enemy.isDefeated()) finishKilled();
            else startEnemyTurn(message);
        }
        return;
    }

    if (m_phase == Phase::MercyMenu) {
        if (m_submenuIndex == 0) {
            if (mercySealedByVowGuard()) {
                startEnemyTurn(QStringLiteral("The Vow Guard seals the path to mercy. Use [%1] %2 so the guardian can hear your choice.")
                                   .arg(requiredUtilityKey()).arg(requiredUtilityName()));
            } else if (mercyAvailable()) {
                finishSpared();
            } else {
                startEnemyTurn(QStringLiteral("%1 is not ready to be spared.").arg(m_enemy.name()));
            }
        } else {
            const bool fleeWorks = QRandomGenerator::global()->bounded(100) < 65 || !m_scriptedBossBattle;
            if (fleeWorks) finishFled();
            else startEnemyTurn(QStringLiteral("You try to flee, but %1 cuts off the path.").arg(m_enemy.name()));
        }
    }
}

void BattleSystem::cancelSubmenu()
{
    if (m_phase == Phase::ActMenu || m_phase == Phase::ItemMenu || m_phase == Phase::MercyMenu || m_phase == Phase::FightBar) {
        m_phase = Phase::Menu;
        m_message = QStringLiteral("Choose your action.");
    }
}


BattleSystem::EnemyMood BattleSystem::enemyMood() const
{
    if (m_enemyFlashMs > 0) return EnemyMood::Hurt;
    const double hpRatio = static_cast<double>(qMax(0, m_enemy.hp())) / qMax(1, m_enemy.maxHp());
    if (m_enemy.canSpare() || m_enemy.tired() >= qMax(1, m_enemy.tiredMax() - 1) || hpRatio <= 0.25) {
        return EnemyMood::Sad;
    }
    if (hpRatio <= 0.60) return EnemyMood::Angry;
    return EnemyMood::Calm;
}

void BattleSystem::startEnemyTurn(const QString &message)
{
    m_phase = Phase::EnemyTurn;
    m_message = message;
    m_phaseTimerMs = 0;
    m_spawnTimerMs = 0;
    m_bullets.clear();
    m_heartPosition = m_dodgeBox.center();
    m_heartTrail.clear();
    m_heartTrail << m_heartPosition;
    m_recentHeartVelocity = QPointF();
    m_trailSampleTimerMs = 0;
    m_stillnessMs = 0;
    m_traceSpawnCursor = 0;
    m_lastAdaptiveSegment = 0;
    ++m_enemyTurnNumber;
    const int phase = enemyPhase();
    m_patternIndex = randomizedBossPattern(m_enemy.patternForTurn(m_enemyTurnNumber, phase));
    QString phaseMessage;
    if (phase > m_lastAnnouncedEnemyPhase) {
        m_lastAnnouncedEnemyPhase = phase;
        phaseMessage = phase == 1
            ? QStringLiteral(" PHASE 2: anger accelerates every pattern.")
            : QStringLiteral(" PHASE 3: sorrow changes the boss and unlocks a mercy ACT.");
    }
    if (m_scriptedBossBattle && !m_lowHealthEnrageAnnounced
        && bossLowHealthDamageMultiplier(m_state.bossNumber(), m_enemy.hp(), m_enemy.maxHp()) > 1.0) {
        m_lowHealthEnrageAnnounced = true;
        phaseMessage += QStringLiteral(" DESPERATION: low health empowers the guardian's attacks.");
    }
    m_message = QStringLiteral("%1%2  %3 The guardian is watching your route.")
                    .arg(message, phaseMessage, patternTelegraph(m_patternIndex));
}

void BattleSystem::updateEnemyTurn(int deltaMs)
{
    m_spawnTimerMs += deltaMs;
    static const int patternIntervalsMs[] = {620, 760, 280, 430, 350, 680, 900, 520, 820, 360, 620, 390};
    const int phase = enemyPhase();
    const int segmentLength = phase == 0 ? 2300 : (phase == 1 ? 1950 : 1650);
    const int segment = m_phaseTimerMs / segmentLength;
    const int basePattern = m_enemy.patternForTurn(m_enemyTurnNumber, phase, segment);
    if (segment != m_lastAdaptiveSegment) {
        const int randomizedPattern = randomizedBossPattern(basePattern);
        const int chainedPattern = adaptivePatternForPlayer(randomizedPattern, segment);
        if (chainedPattern != m_patternIndex) {
            m_patternIndex = chainedPattern;
            m_spawnTimerMs = 0;
            m_message = m_patternIndex == 11
                ? QStringLiteral("Movement echo! Your old route is marked—leave it before the gold warnings turn red.")
                : (m_patternIndex == 5
                       ? QStringLiteral("The guardian predicts your next step. Break direction after the red aim line appears.")
                       : QStringLiteral("The guardian changes its answer to your movement. %1")
                             .arg(patternTelegraph(m_patternIndex)));
        }
        m_lastAdaptiveSegment = segment;
    }
    const int pattern = qBound(0, m_patternIndex, 11);
    const int bossPressure = qMin(140, qMax(0, m_state.bossNumber() - 1) * 10);
    const int spawnEveryMs = qMax(190, patternIntervalsMs[pattern] - bossPressure - enemyPhase() * 55);
    while (m_spawnTimerMs >= spawnEveryMs) {
        m_spawnTimerMs -= spawnEveryMs;
        spawnPatternBullet();
    }
    updateBullets(deltaMs);
    checkBulletHits();
    if (m_phaseTimerMs >= enemyTurnDurationMs()) {
        m_phase = Phase::Menu;
        m_message = QStringLiteral("Your turn. Choose wisely.");
        m_bullets.clear();
        m_phaseTimerMs = 0;
    }
}

int BattleSystem::enemyPhase() const
{
    return m_enemy.phaseForCurrentHealth();
}

int BattleSystem::effectiveEnemyDamage() const
{
    if (!m_scriptedBossBattle) return m_enemy.damage();
    return qMax(1, qRound(m_enemy.damage()
                         * bossLowHealthDamageMultiplier(m_state.bossNumber(),
                                                         m_enemy.hp(), m_enemy.maxHp())));
}

int BattleSystem::randomizedBossPattern(int basePattern) const
{
    if (!m_scriptedBossBattle
        || QRandomGenerator::global()->bounded(100)
               >= bossObstacleRandomChancePercent(m_state.bossNumber())) {
        return basePattern;
    }

    const int patternCount = bossUnlockedObstaclePatternCount(m_state.bossNumber());
    int randomPattern = QRandomGenerator::global()->bounded(patternCount);
    if (patternCount > 1 && randomPattern == basePattern) {
        randomPattern = (randomPattern + 1 + QRandomGenerator::global()->bounded(patternCount - 1))
                        % patternCount;
    }
    return randomPattern;
}

int BattleSystem::enemyTurnDurationMs() const
{
    return 5600 + enemyPhase() * 700 + qMin(900, qMax(0, m_state.bossNumber() - 1) * 80);
}

QString BattleSystem::patternTelegraph(int pattern) const
{
    switch (pattern) {
    case 0: return QStringLiteral("Ice shards fan downward; slip between the widening gaps.");
    case 1: return QStringLiteral("The four corners glow: move away from the center line.");
    case 2: return QStringLiteral("A spiral forms at the center: circle around it.");
    case 3: return QStringLiteral("Wind gathers on the left: expect a weaving wave.");
    case 4: return QStringLiteral("The ceiling cracks: watch the falling-rock lanes.");
    case 5: return QStringLiteral("Red light tracks your heart: move after it locks on.");
    case 6: return QStringLiteral("A golden wall forms: find and follow its open lane.");
    case 7: return QStringLiteral("Warning lines flash at both sides: change lanes before the charge.");
    case 8: return QStringLiteral("A bead ring blooms from the center: cross it before it expands.");
    case 9: return QStringLiteral("Shadow feathers sweep diagonally; the second wave reverses direction.");
    case 10: return QStringLiteral("Blue frost hurts while you MOVE; orange frost hurts while you are STILL.");
    default: return QStringLiteral("Golden echoes mark the route you just took; leave it before the marks turn red.");
    }
}

int BattleSystem::adaptivePatternForPlayer(int basePattern, int segment) const
{
    if (segment <= 0 || m_heartTrail.size() < 5) return basePattern;

    // Standing still invites a predictive seeker. Re-entering an old loop or
    // continuously moving makes the boss paint delayed hazards over that route.
    if (m_stillnessMs >= 650) return 5;
    if (playerIsLooping() || (segment % 2) == 1) return 11;

    double minX = m_heartTrail.first().x(), maxX = minX;
    double minY = m_heartTrail.first().y(), maxY = minY;
    for (const QPointF &point : m_heartTrail) {
        minX = qMin(minX, point.x()); maxX = qMax(maxX, point.x());
        minY = qMin(minY, point.y()); maxY = qMax(maxY, point.y());
    }
    const double spanX = maxX - minX;
    const double spanY = maxY - minY;
    if (spanX > spanY * 1.55) return 4; // track repeated horizontal sweeps from above
    if (spanY > spanX * 1.55) return 7; // answer repeated vertical sweeps from the sides
    return 5;
}

QPointF BattleSystem::predictedHeartPosition(double secondsAhead) const
{
    QPointF predicted = m_heartPosition + m_recentHeartVelocity * secondsAhead;
    predicted.setX(qBound(m_dodgeBox.left() + 12.0, predicted.x(), m_dodgeBox.right() - 12.0));
    predicted.setY(qBound(m_dodgeBox.top() + 12.0, predicted.y(), m_dodgeBox.bottom() - 12.0));
    return predicted;
}

bool BattleSystem::playerIsLooping() const
{
    if (m_heartTrail.size() < 16) return false;
    const QPointF current = m_heartTrail.last();
    for (int i = 0; i < m_heartTrail.size() - 10; ++i) {
        const QPointF delta = current - m_heartTrail.at(i);
        if (delta.x() * delta.x() + delta.y() * delta.y() < 18.0 * 18.0) return true;
    }
    return false;
}

void BattleSystem::updateHeart(int deltaMs)
{
    const QPointF beforeMove = m_heartPosition;
    QPointF direction(0, 0);
    if (m_pressedKeys.contains(Qt::Key_Left) || m_pressedKeys.contains(Qt::Key_A)) direction.rx() -= 1.0;
    if (m_pressedKeys.contains(Qt::Key_Right) || m_pressedKeys.contains(Qt::Key_D)) direction.rx() += 1.0;
    if (m_pressedKeys.contains(Qt::Key_Up) || m_pressedKeys.contains(Qt::Key_W)) direction.ry() -= 1.0;
    if (m_pressedKeys.contains(Qt::Key_Down) || m_pressedKeys.contains(Qt::Key_S)) direction.ry() += 1.0;
    const double len = std::sqrt(direction.x() * direction.x() + direction.y() * direction.y());
    m_heartMoving = len > 0.0;
    if (len > 0.0) {
        direction.rx() /= len;
        direction.ry() /= len;
        double speed = 200.0 * deltaMs / 1000.0;
        if (m_pressedKeys.contains(Qt::Key_Shift)) speed *= 0.55;
        m_heartPosition += direction * speed;
    }
    m_heartPosition.setX(qBound(m_dodgeBox.left() + 10.0, m_heartPosition.x(), m_dodgeBox.right() - 10.0));
    m_heartPosition.setY(qBound(m_dodgeBox.top() + 10.0, m_heartPosition.y(), m_dodgeBox.bottom() - 10.0));

    const QPointF moved = m_heartPosition - beforeMove;
    const double movedSq = moved.x() * moved.x() + moved.y() * moved.y();
    if (movedSq > 0.01 && deltaMs > 0) {
        const QPointF instantaneous = moved * (1000.0 / deltaMs);
        m_recentHeartVelocity = m_recentHeartVelocity * 0.68 + instantaneous * 0.32;
        m_stillnessMs = 0;
    } else {
        m_recentHeartVelocity *= 0.82;
        m_stillnessMs += deltaMs;
    }

    m_trailSampleTimerMs += deltaMs;
    while (m_trailSampleTimerMs >= 90) {
        m_trailSampleTimerMs -= 90;
        m_heartTrail << m_heartPosition;
        while (m_heartTrail.size() > 30) m_heartTrail.removeFirst();
    }
}

void BattleSystem::spawnPatternBullet()
{
    const int pattern = qBound(0, m_patternIndex, 11);
    if (pattern == 0) spawnSpreadPattern();
    else if (pattern == 1) spawnCornerPattern();
    else if (pattern == 2) spawnSpiralPattern();
    else if (pattern == 3) spawnExtraPattern();
    else if (pattern == 4) spawnFallingRockPattern();
    else if (pattern == 5) spawnTargetedBurstPattern();
    else if (pattern == 6) spawnWallPattern();
    else if (pattern == 7) spawnCrossfirePattern();
    else if (pattern == 8) spawnPulseRingPattern();
    else if (pattern == 9) spawnFeatherSweepPattern();
    else if (pattern == 10) spawnStillnessPattern();
    else spawnTrailTracePattern();
}

void BattleSystem::spawnSpreadPattern()
{
    const double speed = 55.0 + m_enemy.projectileSpeed() * 20.0;
    for (int i = 0; i < 5; ++i) {
        Bullet b;
        b.position = QPointF(m_dodgeBox.left() + 35 + i * 58, m_dodgeBox.top() - 12);
        b.velocity = QPointF((i - 2) * 18.0, speed);
        b.radius = 6;
        b.ageMs = 0;
        b.color = QColor(120, 210, 255);
        b.type = 0;
        m_bullets << b;
    }
}

void BattleSystem::spawnCornerPattern()
{
    const QVector<QPointF> starts{
        QPointF(m_dodgeBox.left() - 10, m_dodgeBox.top() - 10),
        QPointF(m_dodgeBox.right() + 10, m_dodgeBox.top() - 10),
        QPointF(m_dodgeBox.left() - 10, m_dodgeBox.bottom() + 10),
        QPointF(m_dodgeBox.right() + 10, m_dodgeBox.bottom() + 10)
    };
    for (const QPointF &start : starts) {
        QPointF dir = m_dodgeBox.center() - start;
        const double len = std::sqrt(dir.x() * dir.x() + dir.y() * dir.y());
        if (len > 0.0) { dir.rx() /= len; dir.ry() /= len; }
        Bullet b;
        b.position = start;
        b.velocity = dir * (65.0 + m_enemy.projectileSpeed() * 22.0);
        b.radius = 7;
        b.ageMs = 0;
        b.color = QColor(210, 230, 255);
        b.type = 1;
        m_bullets << b;
    }
}

void BattleSystem::spawnSpiralPattern()
{
    const double t = m_phaseTimerMs / 1000.0;
    for (int i = 0; i < 2; ++i) {
        const double angle = t * 3.8 + i * Pi;
        QPointF dir(std::cos(angle), std::sin(angle));
        Bullet b;
        b.position = m_dodgeBox.center();
        b.velocity = dir * (70.0 + m_enemy.projectileSpeed() * 18.0);
        b.radius = 5;
        b.ageMs = 0;
        b.color = QColor(170, 160, 255);
        b.type = 2;
        m_bullets << b;
    }
}

void BattleSystem::spawnExtraPattern()
{
    Bullet b;
    b.position = QPointF(m_dodgeBox.left() - 12, m_dodgeBox.top() + QRandomGenerator::global()->bounded(static_cast<int>(m_dodgeBox.height())));
    b.velocity = QPointF(95.0 + m_enemy.projectileSpeed() * 20.0, std::sin(m_phaseTimerMs / 300.0) * 65.0);
    b.radius = 6;
    b.ageMs = 0;
    b.color = QColor(255, 190, 120);
    b.type = 3;
    m_bullets << b;
}

void BattleSystem::spawnFallingRockPattern()
{
    const int lanes = 7;
    const QPointF predicted = predictedHeartPosition(0.38);
    const double spacing = (m_dodgeBox.width() - 50) / (lanes - 1);
    int lane = qRound((predicted.x() - (m_dodgeBox.left() + 25)) / spacing);
    if (((m_phaseTimerMs / 350) % 3) == 2) lane += ((m_phaseTimerMs / 1050) % 2) == 0 ? -1 : 1;
    lane = qBound(0, lane, lanes - 1);
    Bullet b;
    b.position = QPointF(m_dodgeBox.left() + 25 + lane * spacing, m_dodgeBox.top() - 18);
    b.velocity = QPointF(std::sin(m_phaseTimerMs / 220.0) * 20.0, 120.0 + m_enemy.projectileSpeed() * 22.0);
    b.radius = 9;
    b.ageMs = 0;
    b.color = QColor(180, 180, 185);
    b.type = 4;
    m_bullets << b;
}

void BattleSystem::spawnTargetedBurstPattern()
{
    const QPointF predicted = predictedHeartPosition(0.34 + enemyPhase() * 0.05);
    const QPointF starts[2] = {
        QPointF(m_dodgeBox.left() - 14, m_heartPosition.y() - 24 + QRandomGenerator::global()->bounded(48)),
        QPointF(m_dodgeBox.right() + 14, m_heartPosition.y() - 24 + QRandomGenerator::global()->bounded(48))
    };
    for (const QPointF &start : starts) {
        QPointF dir = predicted - start;
        const double len = std::sqrt(dir.x() * dir.x() + dir.y() * dir.y());
        if (len > 0.0) { dir.rx() /= len; dir.ry() /= len; }
        Bullet b;
        b.position = start;
        b.velocity = dir * (96.0 + m_enemy.projectileSpeed() * 18.0);
        b.radius = 6;
        b.ageMs = 0;
        b.color = QColor(255, 110, 80);
        b.type = 5;
        b.behavior = 1;
        b.target = predicted;
        m_bullets << b;
    }
}

void BattleSystem::spawnWallPattern()
{
    const bool fromTop = QRandomGenerator::global()->bounded(2) == 0;
    const int gapLane = static_cast<int>(QRandomGenerator::global()->bounded(5));
    for (int i = 0; i < 6; ++i) {
        if (i == gapLane) continue;
        Bullet b;
        b.position = QPointF(m_dodgeBox.left() + 18 + i * ((m_dodgeBox.width() - 36) / 5.0), fromTop ? m_dodgeBox.top() - 16 : m_dodgeBox.bottom() + 16);
        b.velocity = QPointF(0.0, fromTop ? (105.0 + m_enemy.projectileSpeed() * 15.0) : -(105.0 + m_enemy.projectileSpeed() * 15.0));
        b.radius = 8;
        b.ageMs = 0;
        b.color = QColor(255, 220, 80);
        b.type = 6;
        m_bullets << b;
    }
}

void BattleSystem::spawnCrossfirePattern()
{
    const int lanes = 5;
    const QPointF predicted = predictedHeartPosition(0.30);
    const double laneSpacing = (m_dodgeBox.height() - 48) / (lanes - 1);
    int lane = qRound((predicted.y() - (m_dodgeBox.top() + 24)) / laneSpacing);
    lane = qBound(0, lane, lanes - 1);
    const double y = m_dodgeBox.top() + 24 + lane * laneSpacing;
    const double speed = 125.0 + m_enemy.projectileSpeed() * 18.0;
    for (int side = 0; side < 2; ++side) {
        Bullet b;
        b.position = QPointF(side == 0 ? m_dodgeBox.left() - 18 : m_dodgeBox.right() + 18, y);
        b.velocity = QPointF(side == 0 ? speed : -speed, side == 0 ? 18.0 : -18.0);
        b.radius = 8;
        b.ageMs = 0;
        b.color = QColor(225, 245, 255);
        b.type = 7;
        m_bullets << b;
    }
}

void BattleSystem::spawnPulseRingPattern()
{
    const double offset = (m_phaseTimerMs / 500.0);
    const double speed = 62.0 + m_enemy.projectileSpeed() * 14.0;
    for (int i = 0; i < 10; ++i) {
        const double angle = offset + (Pi * 2.0 * i) / 10.0;
        Bullet b;
        b.position = m_dodgeBox.center();
        b.velocity = QPointF(std::cos(angle) * speed, std::sin(angle) * speed);
        b.radius = 5;
        b.ageMs = 0;
        b.color = m_enemy.accentColor().lighter(125);
        b.type = 8;
        m_bullets << b;
    }
}

void BattleSystem::spawnFeatherSweepPattern()
{
    const bool reverse = ((m_phaseTimerMs / 1200) % 2) != 0;
    const double x = predictedHeartPosition(0.28).x();
    Bullet b;
    b.position = QPointF(x, m_dodgeBox.top() - 16);
    b.velocity = QPointF(reverse ? -88.0 : 88.0, 122.0 + m_enemy.projectileSpeed() * 13.0);
    b.radius = 6;
    b.ageMs = 0;
    b.color = QColor(175, 110, 235);
    b.type = 9;
    m_bullets << b;
}

void BattleSystem::spawnStillnessPattern()
{
    const bool blue = ((m_phaseTimerMs / 1150) % 2) == 0;
    const int count = 6;
    const double speed = 72.0 + m_enemy.projectileSpeed() * 12.0;
    for (int i = 0; i < count; ++i) {
        const double angle = (Pi * 2.0 * i) / count + m_phaseTimerMs / 900.0;
        Bullet b;
        b.position = m_dodgeBox.center();
        b.velocity = QPointF(std::cos(angle) * speed, std::sin(angle) * speed);
        b.radius = 7;
        b.ageMs = 0;
        b.color = blue ? QColor(70, 180, 255) : QColor(255, 155, 45);
        b.type = 10;
        b.collisionRule = blue ? 1 : 2;
        m_bullets << b;
    }
}

void BattleSystem::spawnTrailTracePattern()
{
    if (m_heartTrail.size() < 6) {
        spawnTargetedBurstPattern();
        return;
    }

    // Pick successive points from the recent route, leaving the newest few
    // samples untouched so the player always has somewhere fair to escape.
    const int usable = qMax(1, static_cast<int>(m_heartTrail.size()) - 4);
    const int index = (m_traceSpawnCursor * 4) % usable;
    ++m_traceSpawnCursor;
    Bullet echo;
    echo.position = m_heartTrail.at(index);
    echo.velocity = QPointF();
    echo.radius = 8.0;
    echo.ageMs = 0;
    echo.color = m_enemy.accentColor().lighter(135);
    echo.type = 11;
    echo.behavior = 2;
    echo.warningMs = qMax(520, 760 - enemyPhase() * 80);
    m_bullets << echo;
}

void BattleSystem::updateBullets(int deltaMs)
{
    for (Bullet &bullet : m_bullets) {
        bullet.ageMs += deltaMs;
        if (bullet.behavior == 1 && bullet.ageMs < 820) {
            bullet.target = predictedHeartPosition(0.20);
            QPointF desired = bullet.target - bullet.position;
            const double desiredLength = std::sqrt(desired.x() * desired.x() + desired.y() * desired.y());
            const double speed = std::sqrt(bullet.velocity.x() * bullet.velocity.x()
                                           + bullet.velocity.y() * bullet.velocity.y());
            if (desiredLength > 0.01 && speed > 0.01) {
                desired *= speed / desiredLength;
                bullet.velocity = bullet.velocity * 0.91 + desired * 0.09;
                const double blendedSpeed = std::sqrt(bullet.velocity.x() * bullet.velocity.x()
                                                      + bullet.velocity.y() * bullet.velocity.y());
                if (blendedSpeed > 0.01) bullet.velocity *= speed / blendedSpeed;
            }
        }
        bullet.position += bullet.velocity * (deltaMs / 1000.0);
        if (bullet.type == 3) {
            bullet.velocity.ry() += std::sin(bullet.ageMs / 180.0) * 4.0;
        } else if (bullet.type == 4) {
            bullet.velocity.rx() += std::sin(bullet.ageMs / 130.0) * 1.2;
        } else if (bullet.type == 5) {
            bullet.velocity.ry() += std::sin(bullet.ageMs / 150.0) * 0.6;
        } else if (bullet.type == 6) {
            bullet.velocity.rx() += std::sin(bullet.ageMs / 120.0) * 0.4;
        } else if (bullet.type == 7) {
            bullet.velocity.ry() += std::sin(bullet.ageMs / 90.0) * 1.0;
        } else if (bullet.type == 9) {
            bullet.velocity.rx() += std::sin(bullet.ageMs / 100.0) * 1.5;
        } else if (bullet.type == 11 && bullet.ageMs >= bullet.warningMs) {
            bullet.radius = qMin(13.0, 8.0 + (bullet.ageMs - bullet.warningMs) / 120.0);
        }
    }
    for (qsizetype cursor = m_bullets.size(); cursor > 0; --cursor) {
        const qsizetype i = cursor - 1;
        if (m_bullets.at(i).type == 11 && m_bullets.at(i).ageMs > 1750) {
            m_bullets.removeAt(i);
            continue;
        }
        const QPointF p = m_bullets.at(i).position;
        if (p.x() < m_dodgeBox.left() - 80 || p.x() > m_dodgeBox.right() + 80 || p.y() < m_dodgeBox.top() - 80 || p.y() > m_dodgeBox.bottom() + 80) {
            m_bullets.removeAt(i);
        }
    }
}

int BattleSystem::requiredUtilityKey() const
{
    switch (m_state.currentAreaNumber()) {
    case 1: return 2;
    case 2: return 1;
    case 3: return 4;
    case 4: return 3;
    default: return 0;
    }
}

QString BattleSystem::requiredUtilityName() const
{
    switch (m_state.currentAreaNumber()) {
    case 1: return QStringLiteral("Thread Ward");
    case 2: return QStringLiteral("Wind Step");
    case 3: return QStringLiteral("Spirit Sight");
    case 4: return QStringLiteral("Hearth Prayer");
    default: return QStringLiteral("regional utility");
    }
}

void BattleSystem::markVowUtilityUsed(int key)
{
    if (!m_vowUtilityRequired || m_vowUtilityDemonstrated || key != requiredUtilityKey()) return;
    m_vowUtilityDemonstrated = true;
    m_message += QStringLiteral(" The Vow Guard fractures—the guardian can now be harmed or reached through ACT.");
}

bool BattleSystem::tryUsePathAbility(int key)
{
    if (m_abilityCooldownMs > 0) return false;

    const int warriorRank = m_state.upgradeRank(QStringLiteral("Warrior"));
    const int guardianRank = m_state.upgradeRank(QStringLiteral("Guardian"));
    const int shamanRank = m_state.upgradeRank(QStringLiteral("Shaman"));

    if (key == Qt::Key_1 && (warriorRank > 0 || m_state.hasUtility(QStringLiteral("wind_step")))) {
        QPointF direction(0, -1);
        if (m_pressedKeys.contains(Qt::Key_Left) || m_pressedKeys.contains(Qt::Key_A)) direction = QPointF(-1, 0);
        if (m_pressedKeys.contains(Qt::Key_Right) || m_pressedKeys.contains(Qt::Key_D)) direction = QPointF(1, 0);
        if (m_pressedKeys.contains(Qt::Key_Down) || m_pressedKeys.contains(Qt::Key_S)) direction = QPointF(0, 1);
        m_heartPosition += direction * (48.0 + warriorRank * 4.0);
        m_heartPosition.setX(qBound(m_dodgeBox.left() + 10.0, m_heartPosition.x(), m_dodgeBox.right() - 10.0));
        m_heartPosition.setY(qBound(m_dodgeBox.top() + 10.0, m_heartPosition.y(), m_dodgeBox.bottom() - 10.0));
        m_dashInvincibleMs = 420;
        m_heartInvincibleMs = qMax(m_heartInvincibleMs, m_dashInvincibleMs);
        m_abilityCooldownMs = 3300;
        m_message = m_state.hasUtility(QStringLiteral("wind_step"))
                        ? QStringLiteral("Wind Step! Birkha's tempered edge parts the danger lane.")
                        : QStringLiteral("Warrior Dash! You cut through the danger lane.");
        markVowUtilityUsed(1);
        return true;
    }
    if (key == Qt::Key_2 && (guardianRank > 0 || m_state.hasUtility(QStringLiteral("thread_ward")))) {
        m_shieldMs = 950 + guardianRank * 220;
        m_abilityCooldownMs = 3800;
        m_message = m_state.hasUtility(QStringLiteral("thread_ward"))
                        ? QStringLiteral("Thread Ward! Ganesh's red thread turns danger aside.")
                        : QStringLiteral("Guardian Shield! The next projectiles will break harmlessly.");
        markVowUtilityUsed(2);
        return true;
    }
    if (key == Qt::Key_3 && (shamanRank > 0 || m_state.hasUtility(QStringLiteral("hearth_prayer")))) {
        const int before = m_state.playerHp();
        m_state.healPlayer(8 + shamanRank * 4
                           + (m_state.hasUtility(QStringLiteral("hearth_prayer")) ? 4 : 0));
        const int healed = m_state.playerHp() - before;
        m_healSoundRequested = healed > 0;
        m_abilityCooldownMs = 4200;
        m_message = QStringLiteral("Hearth Prayer restores %1 HP; the rescued pilgrim's warmth holds.").arg(healed);
        markVowUtilityUsed(3);
        return true;
    }
    if (key == Qt::Key_4 && (shamanRank >= 3 || m_state.hasUtility(QStringLiteral("spirit_sight")))) {
        int deflected = 0;
        const double radius = m_state.hasUtility(QStringLiteral("spirit_sight")) ? 115.0 : 92.0;
        for (qsizetype cursor = m_bullets.size(); cursor > 0; --cursor) {
            const qsizetype i = cursor - 1;
            const QPointF delta = m_bullets.at(i).position - m_heartPosition;
            if (delta.x() * delta.x() + delta.y() * delta.y() <= radius * radius) {
                m_bullets.removeAt(i);
                ++deflected;
            }
        }
        m_abilityCooldownMs = 3600;
        m_message = QStringLiteral("Spirit Sight reveals and disperses %1 false trail(s).").arg(deflected);
        markVowUtilityUsed(4);
        return true;
    }
    return false;
}

void BattleSystem::checkBulletHits()
{
    if (m_heartInvincibleMs > 0) {
        return;
    }

    for (qsizetype cursor = m_bullets.size(); cursor > 0; --cursor) {
        const qsizetype i = cursor - 1;
        const Bullet &b = m_bullets.at(i);
        // Movement echoes are only a promise of danger while their gold
        // telegraph is visible.  They become collidable when the trace turns
        // red, giving the player time to abandon the route the boss copied.
        if (b.type == 11 && b.ageMs < b.warningMs) {
            continue;
        }
        const double dx = b.position.x() - m_heartPosition.x();
        const double dy = b.position.y() - m_heartPosition.y();
        const double hit = b.radius + 7.0;
        if (dx * dx + dy * dy <= hit * hit) {
            if ((b.collisionRule == 1 && !m_heartMoving)
                || (b.collisionRule == 2 && m_heartMoving)) {
                continue;
            }
            if (m_shieldMs > 0 || m_dashInvincibleMs > 0) {
                m_bullets.removeAt(i);
                m_message = QStringLiteral("The projectile breaks against your protection.");
                continue;
            }
            if (m_utilityGuardCharges > 0) {
                m_bullets.removeAt(i);
                --m_utilityGuardCharges;
                m_heartInvincibleMs = 240;
                m_message = QStringLiteral("Ganesh's Protective Thread absorbs the strike. Use [2] to raise it again briefly.");
                continue;
            }
            m_bullets.removeAt(i);
            double hazardScale = 0.34;
            if (b.type == 4 || b.type == 6) hazardScale += 0.16;
            else if (b.type == 5) hazardScale += 0.08;
            const double vulnerability = m_state.currentAreaNumber() == 5
                    && m_state.spiritRealmModifier() == QStringLiteral("Fragile Ground") ? 0.12 : 0.0;
            const DamageResult hit = m_scriptedBossBattle
                ? DamageSystem::scriptedBossHazardHit(effectiveEnemyDamage(), hazardScale, enemyPhase(),
                                                      m_state.damageReductionPercent(), m_state.playerMaxHp(),
                                                      vulnerability)
                : DamageSystem::hazardHit(effectiveEnemyDamage(), hazardScale, enemyPhase(),
                                          m_state.damageReductionPercent(), vulnerability);
            const int damage = hit.finalDamage;
            m_state.damagePlayer(damage);
            m_heartInvincibleMs = 620;
            m_lastDamageTaken = damage;
            m_hitSoundRequested = true;
            m_message = hit.absorbedDamage > 0
                ? QStringLiteral("Hit! You lose %1 HP; your ward absorbs %2. Watch the pattern.")
                      .arg(damage).arg(hit.absorbedDamage)
                : QStringLiteral("Hit! You lose %1 HP. Watch the pattern and use small movements.").arg(damage);
            if (m_state.isPlayerDefeated()) {
                finishDefeated();
                return;
            }
        }
    }
}

void BattleSystem::updateParticles(int deltaMs)
{
    for (Particle &p : m_particles) {
        p.position += p.velocity * (deltaMs / 1000.0);
        p.velocity *= 0.96;
        p.lifeMs -= deltaMs;
    }
    for (qsizetype cursor = m_particles.size(); cursor > 0; --cursor) {
        const qsizetype i = cursor - 1;
        if (m_particles.at(i).lifeMs <= 0) m_particles.removeAt(i);
    }
}

void BattleSystem::finishKilled()
{
    if (m_scriptedBossBattle) {
        m_state.recordBossKill(m_enemy.id());
        m_message = QStringLiteral("The spirit falls. Karma -10. World darkness rises.");
    } else if (m_dungeonMinibossBattle) {
        m_state.addKarma(-2);
        m_message = QStringLiteral("The miniboss falls. The dungeon cache unlocks, but Karma -2.");
    } else {
        m_state.addKarma(-1);
        m_state.addItem(QStringLiteral("Forest Herb"));
        m_message = QStringLiteral("The goblin is defeated. You gain a Forest Herb, but Karma -1.");
    }
    m_result = Result::Killed;
    m_phase = Phase::Victory;
    m_resultDialog = m_enemy.killDialog();
    createParticles(QColor(70, 120, 180));
}

void BattleSystem::finishSpared()
{
    if (m_scriptedBossBattle) {
        m_state.recordBossSpare(m_enemy.id());
        m_message = QStringLiteral("You spared the spirit. Karma +10. The village remembers.");
    } else if (m_dungeonMinibossBattle) {
        m_state.addKarma(3);
        m_message = QStringLiteral("The miniboss yields the cache willingly. Karma +3.");
    } else {
        m_state.addKarma(2);
        m_state.addItem(QStringLiteral("Marigold Mala"));
        m_message = QStringLiteral("You spare the goblin. Karma +2 and it leaves a Marigold Mala.");
    }
    m_result = Result::Spared;
    m_phase = Phase::Victory;
    m_resultDialog = m_enemy.spareDialog();
    createParticles(QColor(255, 210, 80));
}

void BattleSystem::finishFled()
{
    m_result = Result::Fled;
    m_phase = Phase::Victory;
    m_message = QStringLiteral("You escaped into the old streets.");
    m_resultDialog = QStringLiteral("The wind fades behind you.");
}

void BattleSystem::finishDefeated()
{
    m_result = Result::Defeated;
    m_phase = Phase::Defeat;
    m_message = QStringLiteral("DEAD");
    m_resultDialog = QStringLiteral("You have fallen. Return to the recent checkpoint and try again.");
    createParticles(QColor(230, 40, 60));
}

void BattleSystem::createParticles(const QColor &color)
{
    for (int i = 0; i < 48; ++i) {
        const double angle = (Pi * 2.0 * i) / 48.0;
        const double speed = 80.0 + (QRandomGenerator::global()->generateDouble() * 90.0);
        Particle p;
        p.position = QPointF(400, 170);
        p.velocity = QPointF(std::cos(angle) * speed, std::sin(angle) * speed);
        p.color = color;
        p.lifeMs = 900 + QRandomGenerator::global()->bounded(500);
        m_particles << p;
    }
}

QStringList BattleSystem::itemOptions() const
{
    QStringList options;
    for (const QString &item : {QStringLiteral("Sel Roti"), QStringLiteral("Forest Herb"),
                                QStringLiteral("Marigold Mala"), QStringLiteral("Khukuri")}) {
        if (m_state.hasItem(item)) options << item;
    }
    if (options.isEmpty()) options << QStringLiteral("BACK");
    return options;
}

QStringList BattleSystem::mercyOptions() const
{
    const QString spareLabel = mercyAvailable()
        ? QStringLiteral("SPARE ✨")
        : (mercySealedByVowGuard() ? QStringLiteral("SPARE [VOW SEALED]")
                                   : QStringLiteral("SPARE"));
    return QStringList{spareLabel, QStringLiteral("FLEE")};
}
