/*
    DialogSystem.cpp
    Implements a readable dialog UI with typewriter effect.
*/

#include "DialogSystem.h"

#include <QDebug>
#include <QDir>
#include <QFont>
#include <QImage>
#include <QLinearGradient>
#include <QPainter>
#include <QPen>
#include <QRadialGradient>

namespace
{
QFont manuscriptFont(int pointSize, int weight = QFont::Normal, bool italic = false)
{
    QFont font(QStringLiteral("Garamond"), pointSize, weight, italic);
    font.setStyleHint(QFont::Serif);
    font.setStyleStrategy(QFont::PreferAntialias);
    return font;
}

QFont displayFont(int pointSize, int weight = QFont::Normal, double tracking = 0.0)
{
    QFont font(QStringLiteral("Cinzel"), pointSize, weight);
    font.setStyleHint(QFont::Serif);
    font.setStyleStrategy(QFont::PreferAntialias);
    if (tracking != 0.0) font.setLetterSpacing(QFont::AbsoluteSpacing, tracking);
    return font;
}

QPixmap trimTransparentBorder(const QPixmap &pixmap)
{
    if (pixmap.isNull()) return pixmap;
    const QImage image = pixmap.toImage().convertToFormat(QImage::Format_ARGB32);
    int left = image.width();
    int right = -1;
    int top = image.height();
    int bottom = -1;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (qAlpha(image.pixel(x, y)) > 10) {
                left = qMin(left, x);
                right = qMax(right, x);
                top = qMin(top, y);
                bottom = qMax(bottom, y);
            }
        }
    }
    if (right < left || bottom < top) return pixmap;
    return QPixmap::fromImage(image.copy(QRect(QPoint(left, top), QPoint(right, bottom))));
}

void drawParchment(QPainter &painter, const QRect &rect)
{
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 95));
    painter.drawRoundedRect(rect.translated(0, 12).adjusted(-8, -7, 8, 10), 8, 8);

    QLinearGradient paper(rect.topLeft(), rect.bottomRight());
    paper.setColorAt(0.0, QColor(242, 225, 171));
    paper.setColorAt(0.24, QColor(255, 245, 202));
    paper.setColorAt(0.68, QColor(237, 215, 158));
    paper.setColorAt(1.0, QColor(207, 177, 116));
    painter.setBrush(paper);
    painter.setPen(QPen(QColor(93, 61, 29, 225), 2));
    painter.drawRoundedRect(rect, 7, 7);

    QRadialGradient age(rect.center(), rect.width() * 0.7);
    age.setColorAt(0.0, QColor(255, 255, 230, 28));
    age.setColorAt(0.72, QColor(110, 66, 28, 8));
    age.setColorAt(1.0, QColor(61, 35, 16, 82));
    painter.setPen(Qt::NoPen);
    painter.setBrush(age);
    painter.drawRoundedRect(rect.adjusted(3, 3, -3, -3), 5, 5);

    // Deterministic fibers and age marks keep the sheet from feeling like a
    // flat UI rectangle without requiring another texture asset.
    for (int i = 0; i < 48; ++i) {
        const int x = rect.left() + 12 + ((i * 83 + 17) % qMax(1, rect.width() - 24));
        const int y = rect.top() + 12 + ((i * 47 + 29) % qMax(1, rect.height() - 24));
        const int radius = 1 + (i % 4);
        painter.setBrush(QColor(91, 57, 25, 5 + (i % 4) * 2));
        painter.drawEllipse(QPoint(x, y), radius * 2, radius);
    }

    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(QColor(126, 83, 37, 135), 1));
    painter.drawRoundedRect(rect.adjusted(8, 8, -8, -8), 4, 4);
    painter.restore();
}
}

DialogSystem::DialogSystem()
    : m_currentLine(0),
      m_visibleCharacters(0),
      m_characterTimerMs(0),
      m_active(false),
      m_finishedFlag(false),
      m_portraitRequested(false)
{
}

void DialogSystem::load(const QString &assetsRootPath)
{
    if (m_assetsRootPath != assetsRootPath) {
        m_portraitCache.clear();
    }
    m_assetsRootPath = assetsRootPath;
}

void DialogSystem::startDialog(const QString &speakerName, const QStringList &lines, const QString &portraitFileName)
{
    m_speakerName = speakerName.trimmed().isEmpty() ? QStringLiteral("गाउँले") : speakerName.trimmed();
    m_lines = lines.isEmpty() ? QStringList{QStringLiteral("...")} : lines;
    m_currentLine = 0;
    m_visibleCharacters = 0;
    m_characterTimerMs = 0;
    m_active = true;
    m_finishedFlag = false;
    m_portraitRequested = !portraitFileName.trimmed().isEmpty();
    loadPortrait(portraitFileName);
}

void DialogSystem::start(const QStringList &lines, const QString &portraitFileName)
{
    startDialog(QStringLiteral("गाउँलेको व्यथा"), lines, portraitFileName);
}

void DialogSystem::startSingleLine(const QString &line, const QString &portraitFileName)
{
    startDialog(QStringLiteral("गाउँलेको व्यथा"), QStringList{line}, portraitFileName);
}

void DialogSystem::update(int deltaMs)
{
    if (!m_active) return;
    m_characterTimerMs += deltaMs;
    while (m_characterTimerMs >= 28) {
        m_characterTimerMs -= 28;
        if (m_visibleCharacters < currentLine().size()) {
            ++m_visibleCharacters;
        } else {
            break;
        }
    }
}

void DialogSystem::draw(QPainter &painter, const QSize &viewportSize) const
{
    if (!m_active) return;

    const QRect boxRect(viewportSize.width() / 2 - 292, viewportSize.height() - 322, 584, 294);
    const QRect portraitRect(boxRect.left() + 35, boxRect.top() + 82, 96, 96);
    const QRect nameRect(boxRect.left() + 38, boxRect.top() + 24, boxRect.width() - 76, 36);
    const QRect textRect = m_portraitRequested
                               ? QRect(portraitRect.right() + 28, boxRect.top() + 87,
                                       boxRect.width() - 198, 150)
                               : QRect(boxRect.left() + 46, boxRect.top() + 87,
                                       boxRect.width() - 92, 150);

    painter.save();
    painter.fillRect(QRect(QPoint(0, 0), viewportSize), QColor(4, 4, 5, 132));
    drawParchment(painter, boxRect);

    if (m_portraitRequested) {
        painter.setPen(QPen(QColor(90, 55, 25), 2));
        painter.setBrush(QColor(187, 153, 96, 105));
        painter.drawRect(portraitRect.adjusted(-5, -5, 5, 5));
        if (!m_portrait.isNull()) {
            painter.drawPixmap(portraitRect, m_portrait);
        } else {
            painter.setPen(QColor(70, 44, 22));
            painter.setFont(manuscriptFont(13, QFont::Bold));
            painter.drawText(portraitRect, Qt::AlignCenter, QStringLiteral("NPC"));
        }
    }

    painter.setPen(QColor(64, 38, 17));
    QFont speakerFont = displayFont(18, QFont::DemiBold, 0.9);
    painter.setFont(speakerFont);
    painter.drawText(nameRect, Qt::AlignCenter | Qt::AlignVCenter, m_speakerName);

    painter.setPen(QPen(QColor(117, 72, 30, 150), 1));
    painter.drawLine(boxRect.left() + 82, boxRect.top() + 68,
                     boxRect.right() - 82, boxRect.top() + 68);

    painter.setPen(QColor(50, 35, 22));
    painter.setFont(manuscriptFont(15));
    painter.drawText(textRect, Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop, currentLine().left(m_visibleCharacters));

    painter.setFont(manuscriptFont(10, QFont::DemiBold, true));
    painter.setPen(QColor(91, 59, 29));
    const bool lineComplete = m_visibleCharacters >= currentLine().size();
    painter.drawText(QRect(boxRect.left() + 42, boxRect.bottom() - 38, boxRect.width() - 84, 22),
                     Qt::AlignRight,
                     QStringLiteral("%1 / %2   •   Z / Enter: %3")
                         .arg(m_currentLine + 1)
                         .arg(m_lines.size())
                         .arg(lineComplete ? QStringLiteral("continue")
                                           : QStringLiteral("reveal text")));
    painter.restore();
}

void DialogSystem::handleAdvanceKey()
{
    if (!m_active) return;
    if (m_visibleCharacters < currentLine().size()) {
        m_visibleCharacters = static_cast<int>(currentLine().size());
        return;
    }
    ++m_currentLine;
    if (m_currentLine >= m_lines.size()) {
        m_active = false;
        m_finishedFlag = true;
        return;
    }
    m_visibleCharacters = 0;
    m_characterTimerMs = 0;
}

bool DialogSystem::isActive() const { return m_active; }

bool DialogSystem::justFinished()
{
    const bool value = m_finishedFlag;
    m_finishedFlag = false;
    return value;
}

QString DialogSystem::currentLine() const
{
    if (m_currentLine < 0 || m_currentLine >= m_lines.size()) {
        return QStringLiteral("...");
    }
    return m_lines.at(m_currentLine);
}

void DialogSystem::loadPortrait(const QString &portraitFileName)
{
    m_portrait = QPixmap();
    const QString cacheKey = portraitFileName.trimmed();
    if (cacheKey.isEmpty()) return;
    const auto cached = m_portraitCache.constFind(cacheKey);
    if (cached != m_portraitCache.cend()) {
        m_portrait = cached.value();
        return;
    }

    QString portraitPath = QDir(m_assetsRootPath).filePath(QStringLiteral("portraits/%1").arg(cacheKey));
    m_portrait = QPixmap(portraitPath);
    bool loadedMovementSheet = false;
    if (m_portrait.isNull()) {
        portraitPath = QDir(m_assetsRootPath).filePath(QStringLiteral("characters/%1").arg(cacheKey));
        m_portrait = QPixmap(portraitPath);
        loadedMovementSheet = cacheKey == QStringLiteral("player_male.png")
                              || cacheKey == QStringLiteral("player_female.png");
    }
    if (m_portrait.isNull()) {
        portraitPath = QDir(m_assetsRootPath).filePath(QStringLiteral("animals/%1").arg(cacheKey));
        m_portrait = QPixmap(portraitPath);
        // Animal art uses the same 4x4 directional sheet convention. Dialogs
        // should show one calm front-facing frame, not the full sheet.
        loadedMovementSheet = !m_portrait.isNull();
    }

    if (!m_portrait.isNull()) {
        if (loadedMovementSheet && m_portrait.width() % 4 == 0 && m_portrait.height() % 4 == 0) {
            // Generic villagers use a 4x4 directional walk sheet in the world.
            // A dialog portrait must show one stable front-facing idle frame,
            // never the entire sheet squeezed into the portrait box.
            m_portrait = m_portrait.copy(0, 0, m_portrait.width() / 4, m_portrait.height() / 4);
        }
        m_portrait = trimTransparentBorder(m_portrait);
        const Qt::TransformationMode transform = loadedMovementSheet
                                                     ? Qt::FastTransformation
                                                     : Qt::SmoothTransformation;
        const QPixmap fitted = m_portrait.scaled(94, 94, Qt::KeepAspectRatio, transform);
        QPixmap canvas(98, 98);
        canvas.fill(Qt::transparent);
        QPainter canvasPainter(&canvas);
        canvasPainter.drawPixmap((canvas.width() - fitted.width()) / 2,
                                 canvas.height() - fitted.height() - 2,
                                 fitted);
        canvasPainter.end();
        m_portrait = canvas;
        m_portraitCache.insert(cacheKey, m_portrait);
        qDebug() << "Dialog portrait loaded:" << portraitPath;
    } else {
        qWarning() << "Dialog portrait missing, using fallback:" << cacheKey;
    }
}
