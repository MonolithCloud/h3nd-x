#pragma once

#include <QAbstractListModel>
#include <QProcess>
#include <QTimer>
#include <QUrl>
#include <QVector>

struct Track {
    QUrl url;
    QString title;
    QString artist;
    QString album;
    qint64 duration = -1; // milliseconds, -1 until known
    bool probed = false;

    // The tag title, or the file name when the file has no tags.
    QString displayTitle() const;
};

// The tracks queued for playing, in order. Tags and durations come from
// ffprobe, one file at a time in the background, so adding a big folder
// shows up at once and fills in as it's read.
class Playlist : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(qint64 totalDuration READ totalDuration NOTIFY totalDurationChanged)

public:
    enum Role { TitleRole = Qt::UserRole + 1, ArtistRole, AlbumRole, DurationRole, UrlRole };

    // An empty ffprobe path looks it up on PATH; a missing tool leaves the
    // titles as file names.
    explicit Playlist(const QString &ffprobe = {}, QObject *parent = nullptr);
    ~Playlist() override;

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int count() const { return m_tracks.size(); }
    qint64 totalDuration() const;
    const QVector<Track> &tracks() const { return m_tracks; }
    Track at(int index) const { return m_tracks.value(index); }
    bool canProbe() const { return !m_ffprobe.isEmpty(); }

    void setTracks(const QVector<Track> &tracks);
    // Appends the files, returning the index of the first one, or -1.
    int append(const QList<QUrl> &files);
    void removeAt(int index);
    // Moves a track so it ends up at index to.
    void move(int from, int to);

    static const QStringList &audioExtensions();
    static bool isAudio(const QString &path);
    // Local audio files from files and folders (searched recursively), with
    // each folder's files in natural order ("2 …" before "10 …").
    static QList<QUrl> expand(const QList<QUrl> &urls);
    static void applyProbe(Track &track, const QByteArray &json);

signals:
    void countChanged();
    void totalDurationChanged();
    void trackUpdated(int index);

private:
    void enqueueUnprobed();
    void probeNext();
    void finishProbe(const QByteArray &json);

    QString m_ffprobe;
    QVector<Track> m_tracks;
    QList<QUrl> m_queue;
    QUrl m_probing;
    QTimer m_timeout;
    QProcess m_process;
};
