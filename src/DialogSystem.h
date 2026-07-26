/*
    DialogSystem.h
    Bottom-screen dialog box with typewriter text, speaker name, and portrait.
*/

#ifndef DIALOGSYSTEM_H
#define DIALOGSYSTEM_H

#include <QHash>
#include <QPixmap>
#include <QString>
#include <QStringList>

class QPainter;
class QSize;

class DialogSystem
{
public:
    DialogSystem();

    void load(const QString &assetsRootPath);
    void startDialog(const QString &speakerName, const QStringList &lines, const QString &portraitFileName);
    void start(const QStringList &lines, const QString &portraitFileName);
    void startSingleLine(const QString &line, const QString &portraitFileName);
    void update(int deltaMs);
    void draw(QPainter &painter, const QSize &viewportSize) const;
    void handleAdvanceKey();
    bool isActive() const;
    bool justFinished();

private:
    QString m_assetsRootPath;
    QString m_speakerName;
    QStringList m_lines;
    int m_currentLine;
    int m_visibleCharacters;
    int m_characterTimerMs;
    bool m_active;
    bool m_finishedFlag;
    bool m_portraitRequested;
    QPixmap m_portrait;
    QHash<QString, QPixmap> m_portraitCache;

    QString currentLine() const;
    void loadPortrait(const QString &portraitFileName);
};

#endif // DIALOGSYSTEM_H
