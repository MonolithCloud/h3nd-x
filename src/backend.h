#pragma once

#include <QAudioBufferOutput>
#include <QColor>
#include <QImage>
#include <QVariantList>
#include <QAudioOutput>
#include <QMediaPlayer>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <QUrl>
#include <QVector>

#include "playlist.h"
#include "spectrum.h"
#include "waveform.h"

class FilePicker;

// Plays the playlist: what's current, what comes next, and the session that
// survives a restart.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(Playlist *playlist READ playlist CONSTANT)
    Q_PROPERTY(Spectrum *spectrum READ spectrum CONSTANT)
    Q_PROPERTY(Waveform *waveform READ waveform CONSTANT)
    Q_PROPERTY(int currentIndex READ currentIndex NOTIFY currentChanged)
    Q_PROPERTY(QString title READ title NOTIFY currentChanged)
    Q_PROPERTY(QString artist READ artist NOTIFY currentChanged)
    Q_PROPERTY(QString album READ album NOTIFY currentChanged)
    Q_PROPERTY(QUrl coverUrl READ coverUrl NOTIFY coverChanged)
    // The cover's strongest colours, for the background; empty without one.
    Q_PROPERTY(QVariantList mood READ mood NOTIFY coverChanged)
    Q_PROPERTY(bool playing READ playing NOTIFY playingChanged)
    Q_PROPERTY(qint64 position READ position NOTIFY positionChanged)
    Q_PROPERTY(qint64 duration READ duration NOTIFY durationChanged)
    Q_PROPERTY(double volume READ volume WRITE setVolume NOTIFY volumeChanged)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY volumeChanged)
    Q_PROPERTY(bool shuffle READ shuffle WRITE setShuffle NOTIFY modeChanged)
    Q_PROPERTY(int repeat READ repeat WRITE setRepeat NOTIFY modeChanged)
    // How much of the window the opened playlist covers, from 0 to 1.
    Q_PROPERTY(double playlistHeight READ playlistHeight WRITE setPlaylistHeight NOTIFY playlistHeightChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)

public:
    enum Repeat { RepeatOff, RepeatAll, RepeatOne };
    Q_ENUM(Repeat)

    // The session is kept in stateDirectory and cover art in cacheDirectory;
    // tests pass temp directories and fake tools.
    Backend(const QString &stateDirectory, const QString &cacheDirectory, FilePicker *picker,
            QObject *parent = nullptr, const QString &ffprobe = {}, const QString &ffmpeg = {});
    ~Backend() override;

    Playlist *playlist() { return &m_playlist; }
    Spectrum *spectrum() { return &m_spectrum; }
    Waveform *waveform() { return &m_waveform; }
    int currentIndex() const { return m_current; }
    QString title() const;
    QString artist() const;
    QString album() const;
    QUrl coverUrl() const { return m_cover; }
    QVariantList mood() const { return m_mood; }
    bool playing() const;
    qint64 position() const;
    qint64 duration() const;
    double volume() const { return m_volume; }
    bool muted() const { return m_muted; }
    bool shuffle() const { return m_shuffle; }
    int repeat() const { return m_repeat; }
    double playlistHeight() const { return m_playlistHeight; }
    bool canUndo() const { return !m_undo.isEmpty(); }
    bool canRedo() const { return !m_redo.isEmpty(); }
    QString error() const { return m_error; }

    void setVolume(double volume);
    void setMuted(bool muted);
    void setShuffle(bool shuffle);
    void setRepeat(int repeat);
    void setPlaylistHeight(double fraction);

    Q_INVOKABLE void addFiles();
    Q_INVOKABLE void addFolder();
    // Adds files and folders; with play, starts the first one added.
    Q_INVOKABLE void add(const QList<QUrl> &urls, bool play = false);
    Q_INVOKABLE void playIndex(int index);
    Q_INVOKABLE void togglePlay();
    Q_INVOKABLE void play();
    Q_INVOKABLE void pause();
    Q_INVOKABLE void stop();
    Q_INVOKABLE void next();
    Q_INVOKABLE void previous();
    Q_INVOKABLE void seek(qint64 position);
    Q_INVOKABLE void seekBy(qint64 offset);
    Q_INVOKABLE void changeVolume(double delta);
    Q_INVOKABLE void cycleRepeat();
    Q_INVOKABLE void removeAt(int index);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void dismissError();
    Q_INVOKABLE void raise() { emit raiseRequested(); }

    // Up to three colours that stand out in an image, evened out in
    // brightness; none for a grey one. Exposed for tests.
    static QList<QColor> moodOf(const QImage &image);

    // The order next() walks, shuffled or not; exposed for tests.
    QVector<int> order() const { return m_order; }
    void save();

signals:
    void currentChanged();
    void coverChanged();
    void playingChanged();
    void positionChanged();
    void durationChanged();
    void volumeChanged();
    void modeChanged();
    void playlistHeightChanged();
    void historyChanged();
    void errorChanged();
    // A jump in position the listener didn't get by playing (for MPRIS).
    void seeked(qint64 position);
    void raiseRequested();

private:
    struct Snapshot {
        QVector<Track> tracks;
        int current = -1;
    };

    void setCurrent(int index, bool autoplay);
    int neighbor(int direction, bool wrap) const;
    void rebuildOrder();
    void remember();
    void restore(const Snapshot &snapshot);
    void applyVolume();
    void setError(const QString &message);
    void requestCover();
    void setCover(const QUrl &cover);
    void load();
    void scheduleSave();

    QString m_stateDirectory;
    QString m_cacheDirectory;
    QString m_ffmpeg;
    FilePicker *m_picker;
    Playlist m_playlist;
    // Before the player, so it goes first and never points at a gone tap.
    Spectrum m_spectrum;
    QAudioBufferOutput m_tap;
    QMediaPlayer m_player;
    QAudioOutput m_audio;

    int m_current = -1;
    qint64 m_pendingPosition = 0;
    double m_volume = 0.8;
    bool m_muted = false;
    bool m_shuffle = false;
    int m_repeat = RepeatOff;
    double m_playlistHeight = 0.75;
    QVector<int> m_order;
    QVector<Snapshot> m_undo;
    QVector<Snapshot> m_redo;
    QString m_error;
    bool m_playbackError = false;
    QUrl m_cover;
    QVariantList m_mood;
    QString m_coverKey;
    QSet<QString> m_noCover;
    Waveform m_waveform;
    QTimer m_saveTimer;
};
