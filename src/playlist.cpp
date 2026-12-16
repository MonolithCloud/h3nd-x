#include "playlist.h"

#include <QCollator>
#include <QDirIterator>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

QString Track::displayTitle() const {
    return title.isEmpty() ? QFileInfo(url.toLocalFile()).completeBaseName() : title;
}

Playlist::Playlist(const QString &ffprobe, QObject *parent)
    : QAbstractListModel(parent),
      m_ffprobe(ffprobe.isEmpty() ? QStandardPaths::findExecutable(QStringLiteral("ffprobe")) : ffprobe) {
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(10000);
    connect(&m_timeout, &QTimer::timeout, &m_process, &QProcess::kill);
    connect(&m_process, &QProcess::finished, this, [this](int code, QProcess::ExitStatus status) {
        m_timeout.stop();
        const QByteArray out = m_process.readAllStandardOutput();
        finishProbe(code == 0 && status == QProcess::NormalExit ? out : QByteArray());
    });
    connect(&m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        // A crash or kill also ends in finished(); only a failed start doesn't.
        if (error == QProcess::FailedToStart) {
            m_timeout.stop();
            m_ffprobe.clear();
            finishProbe({});
        }
    });
}

// A probe still running at exit would report back into a half-destroyed
// playlist, so it's cut loose first.
Playlist::~Playlist() {
    m_process.disconnect(this);
    if (m_process.state() != QProcess::NotRunning) {
        m_process.kill();
        m_process.waitForFinished(1000);
    }
}

int Playlist::rowCount(const QModelIndex &parent) const {
    return parent.isValid() ? 0 : m_tracks.size();
}

QVariant Playlist::data(const QModelIndex &index, int role) const {
    if (!index.isValid() || index.row() >= m_tracks.size())
        return {};
    const Track &track = m_tracks.at(index.row());
    switch (role) {
    case Qt::DisplayRole:
    case TitleRole: return track.displayTitle();
    case ArtistRole: return track.artist;
    case AlbumRole: return track.album;
    case DurationRole: return track.duration;
    case UrlRole: return track.url;
    }
    return {};
}

QHash<int, QByteArray> Playlist::roleNames() const {
    return {{TitleRole, "title"}, {ArtistRole, "artist"}, {AlbumRole, "album"},
            {DurationRole, "duration"}, {UrlRole, "url"}};
}

qint64 Playlist::totalDuration() const {
    qint64 total = 0;
    for (const Track &track : m_tracks)
        total += qMax<qint64>(0, track.duration);
    return total;
}

void Playlist::setTracks(const QVector<Track> &tracks) {
    beginResetModel();
    m_tracks = tracks;
    endResetModel();
    emit countChanged();
    emit totalDurationChanged();
    enqueueUnprobed();
}

int Playlist::append(const QList<QUrl> &files) {
    if (files.isEmpty())
        return -1;
    const int first = m_tracks.size();
    beginInsertRows({}, first, first + files.size() - 1);
    for (const QUrl &url : files)
        {
        Track track;
        track.url = url;
        m_tracks.append(track);
    }
    endInsertRows();
    emit countChanged();
    enqueueUnprobed();
    return first;
}

void Playlist::removeAt(int index) {
    if (index < 0 || index >= m_tracks.size())
        return;
    beginRemoveRows({}, index, index);
    m_tracks.removeAt(index);
    endRemoveRows();
    emit countChanged();
    emit totalDurationChanged();
}

void Playlist::move(int from, int to) {
    if (from < 0 || from >= m_tracks.size() || to < 0 || to >= m_tracks.size() || from == to)
        return;
    // Qt counts the destination as the row the track lands before, taken
    // before it's lifted out: one further on when moving down.
    beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
    m_tracks.move(from, to);
    endMoveRows();
}

const QStringList &Playlist::audioExtensions() {
    static const QStringList extensions{
        "mp3", "flac", "ogg", "oga", "opus", "m4a", "m4b", "aac", "wav", "aif", "aiff",
        "wma", "alac", "ape", "mka", "wv", "mpc"};
    return extensions;
}

bool Playlist::isAudio(const QString &path) {
    return audioExtensions().contains(QFileInfo(path).suffix().toLower());
}

QList<QUrl> Playlist::expand(const QList<QUrl> &urls) {
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);

    QList<QUrl> files;
    for (const QUrl &url : urls) {
        if (!url.isLocalFile())
            continue;
        const QFileInfo info(url.toLocalFile());
        if (info.isDir()) {
            QStringList found;
            QDirIterator it(info.absoluteFilePath(), QDir::Files | QDir::Readable,
                            QDirIterator::Subdirectories | QDirIterator::FollowSymlinks);
            while (it.hasNext()) {
                const QString path = it.next();
                if (isAudio(path))
                    found.append(path);
            }
            std::sort(found.begin(), found.end(), [&](const QString &a, const QString &b) {
                return collator.compare(a, b) < 0;
            });
            for (const QString &path : found)
                files.append(QUrl::fromLocalFile(path));
        } else if (info.isFile() && isAudio(info.filePath())) {
            files.append(QUrl::fromLocalFile(info.absoluteFilePath()));
        }
    }
    return files;
}

// Tags live on the container for most formats and on the audio stream for
// Ogg and Opus, and their keys differ in case between formats, so both are
// read with lowercased keys.
void Playlist::applyProbe(Track &track, const QByteArray &json) {
    track.probed = true;
    const QJsonObject root = QJsonDocument::fromJson(json).object();
    const QJsonObject format = root.value("format").toObject();
    const QJsonObject stream = root.value("streams").toArray().first().toObject();

    QHash<QString, QString> tags;
    for (const QJsonObject &source : {stream.value("tags").toObject(), format.value("tags").toObject()})
        for (auto it = source.begin(); it != source.end(); ++it)
            tags.insert(it.key().toLower(), it.value().toString().trimmed());

    track.title = tags.value("title");
    track.artist = tags.value("artist", tags.value("album_artist"));
    track.album = tags.value("album");

    bool ok = false;
    double seconds = format.value("duration").toString().toDouble(&ok);
    if (!ok)
        seconds = stream.value("duration").toString().toDouble(&ok);
    if (ok && seconds > 0)
        track.duration = qint64(seconds * 1000.0);
}

void Playlist::enqueueUnprobed() {
    for (const Track &track : m_tracks)
        if (!track.probed && !m_queue.contains(track.url) && track.url != m_probing)
            m_queue.append(track.url);
    probeNext();
}

void Playlist::probeNext() {
    if (m_process.state() != QProcess::NotRunning || !m_probing.isEmpty() || m_ffprobe.isEmpty())
        return;
    while (!m_queue.isEmpty()) {
        m_probing = m_queue.takeFirst();
        const bool stillListed = std::any_of(m_tracks.cbegin(), m_tracks.cend(), [&](const Track &t) {
            return t.url == m_probing && !t.probed;
        });
        if (!stillListed)
            continue;
        m_process.start(m_ffprobe, {"-v", "error", "-print_format", "json", "-show_format",
                                    "-show_streams", "-select_streams", "a:0", m_probing.toLocalFile()});
        m_timeout.start();
        return;
    }
    m_probing.clear();
}

void Playlist::finishProbe(const QByteArray &json) {
    const QUrl url = m_probing;
    m_probing.clear();
    bool durationChanged = false;
    for (int i = 0; i < m_tracks.size(); ++i) {
        Track &track = m_tracks[i];
        if (track.url != url || track.probed)
            continue;
        applyProbe(track, json);
        durationChanged = durationChanged || track.duration > 0;
        emit dataChanged(index(i), index(i));
        emit trackUpdated(i);
    }
    if (durationChanged)
        emit totalDurationChanged();
    probeNext();
}
