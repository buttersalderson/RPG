/*
    AudioSystem.cpp
    Implements looping music and WAV sound effects with 1-second fades.
*/

#include "AudioSystem.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QUrl>
#include <QtGlobal>

AudioSystem::AudioSystem()
    : m_currentTrack(MusicTrack::None),
      m_targetTrack(MusicTrack::None),
      m_fadeMs(0),
      m_fadingOut(false),
      m_musicVolume(0.70),
      m_sfxVolume(0.75)
{
    m_musicPlayer.setAudioOutput(&m_musicOutput);
    m_musicOutput.setVolume(static_cast<float>(m_musicVolume));
    m_musicPlayer.setLoops(QMediaPlayer::Infinite);
}

void AudioSystem::load(const QString &assetsRootPath)
{
    m_assetsRootPath = assetsRootPath;
    loadSfx(m_step, QStringLiteral("step.wav"), 0.18);
    loadSfx(m_hit, QStringLiteral("hit.wav"), 0.45);
    loadSfx(m_bell, QStringLiteral("bell.wav"), 0.28);
    loadSfx(m_heal, QStringLiteral("heal.wav"), 0.45);
    fadeToOverworld();
}

void AudioSystem::update(int deltaMs)
{
    if (m_targetTrack == MusicTrack::None) return;

    m_fadeMs += deltaMs;
    const double t = qMin(1.0, m_fadeMs / 1000.0);
    if (m_fadingOut) {
        m_musicOutput.setVolume(static_cast<float>(m_musicVolume * (1.0 - t)));
        if (t >= 1.0) {
            switchToTrack(m_targetTrack);
            m_fadeMs = 0;
            m_fadingOut = false;
        }
    } else {
        m_musicOutput.setVolume(static_cast<float>(m_musicVolume * t));
        if (t >= 1.0) {
            m_currentTrack = m_targetTrack;
            m_targetTrack = MusicTrack::None;
        }
    }
}

void AudioSystem::fadeToOverworld()
{
    fadeTo(MusicTrack::Village);
}

void AudioSystem::fadeToBattle(bool bossBattle)
{
    fadeTo(bossBattle ? MusicTrack::Boss : MusicTrack::Battle);
}

void AudioSystem::stopMusic()
{
    m_musicPlayer.stop();
    m_currentTrack = MusicTrack::None;
    m_targetTrack = MusicTrack::None;
}

void AudioSystem::setMusicVolume(double volume)
{
    m_musicVolume = qBound(0.0, volume, 1.0);
    if (m_targetTrack == MusicTrack::None && !m_fadingOut) {
        m_musicOutput.setVolume(static_cast<float>(m_musicVolume));
    }
}

void AudioSystem::setSfxVolume(double volume)
{
    m_sfxVolume = qBound(0.0, volume, 1.0);
    m_step.setVolume(static_cast<float>(0.18 * m_sfxVolume));
    m_hit.setVolume(static_cast<float>(0.45 * m_sfxVolume));
    m_bell.setVolume(static_cast<float>(0.28 * m_sfxVolume));
    m_heal.setVolume(static_cast<float>(0.45 * m_sfxVolume));
}

double AudioSystem::musicVolume() const { return m_musicVolume; }
double AudioSystem::sfxVolume() const { return m_sfxVolume; }

void AudioSystem::playStep() { if (m_step.isLoaded()) m_step.play(); }
void AudioSystem::playHit() { if (m_hit.isLoaded()) m_hit.play(); }
void AudioSystem::playBell() { if (m_bell.isLoaded()) m_bell.play(); }
void AudioSystem::playHeal() { if (m_heal.isLoaded()) m_heal.play(); }

void AudioSystem::fadeTo(MusicTrack track)
{
    if (track == m_targetTrack) return;
    if (track == m_currentTrack && m_targetTrack == MusicTrack::None) {
        m_musicOutput.setVolume(static_cast<float>(m_musicVolume));
        return;
    }
    m_targetTrack = track;
    m_fadeMs = 0;
    m_fadingOut = m_currentTrack != MusicTrack::None && m_musicPlayer.playbackState() != QMediaPlayer::StoppedState;
    if (!m_fadingOut) {
        switchToTrack(track);
        m_fadingOut = false;
        m_fadeMs = 0;
    }
}

void AudioSystem::switchToTrack(MusicTrack track)
{
    const QString path = musicPath(track);
    if (path.isEmpty() || !QFileInfo::exists(path)) {
        qWarning() << "Music file missing:" << path;
        m_currentTrack = MusicTrack::None;
        return;
    }
    m_musicOutput.setVolume(0.0);
    m_musicPlayer.setSource(QUrl::fromLocalFile(path));
    m_musicPlayer.play();
    m_currentTrack = track;
    qDebug() << "Music track playing:" << path;
}

QString AudioSystem::musicPath(MusicTrack track) const
{
    QDir dir(QDir(m_assetsRootPath).filePath(QStringLiteral("music")));
    if (track == MusicTrack::Village) return dir.filePath(QStringLiteral("village.mp3"));
    if (track == MusicTrack::Battle) return dir.filePath(QStringLiteral("battle.mp3"));
    if (track == MusicTrack::Boss) return dir.filePath(QStringLiteral("boss.mp3"));
    return QString();
}

void AudioSystem::loadSfx(QSoundEffect &effect, const QString &fileName, double volume)
{
    const QString path = QDir(m_assetsRootPath).filePath(QStringLiteral("sfx/%1").arg(fileName));
    if (!QFileInfo::exists(path)) {
        qWarning() << "SFX missing:" << path;
        return;
    }
    effect.setSource(QUrl::fromLocalFile(path));
    effect.setVolume(static_cast<float>(volume * m_sfxVolume));
    qDebug() << "SFX loaded:" << path;
}
