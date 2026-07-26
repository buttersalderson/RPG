/*
    AudioSystem.h
    Qt Multimedia wrapper for music, scene fades, and sound effects.
*/

#ifndef AUDIOSYSTEM_H
#define AUDIOSYSTEM_H

#include <QHash>
#include <QMediaPlayer>
#include <QSoundEffect>
#include <QString>
#include <QAudioOutput>

class AudioSystem
{
public:
    enum class MusicTrack
    {
        None,
        Village,
        Battle,
        Boss
    };

    AudioSystem();
    void load(const QString &assetsRootPath);
    void update(int deltaMs);

    void fadeToOverworld();
    void fadeToBattle(bool bossBattle);
    void stopMusic();
    void setMusicVolume(double volume);
    void setSfxVolume(double volume);
    double musicVolume() const;
    double sfxVolume() const;

    void playStep();
    void playHit();
    void playBell();
    void playHeal();

private:
    QString m_assetsRootPath;
    QMediaPlayer m_musicPlayer;
    QAudioOutput m_musicOutput;
    MusicTrack m_currentTrack;
    MusicTrack m_targetTrack;
    int m_fadeMs;
    bool m_fadingOut;
    double m_musicVolume;
    double m_sfxVolume;

    QSoundEffect m_step;
    QSoundEffect m_hit;
    QSoundEffect m_bell;
    QSoundEffect m_heal;

    void fadeTo(MusicTrack track);
    void switchToTrack(MusicTrack track);
    QString musicPath(MusicTrack track) const;
    void loadSfx(QSoundEffect &effect, const QString &fileName, double volume);
};

#endif // AUDIOSYSTEM_H
