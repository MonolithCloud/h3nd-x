#include "backend.h"

#include <QAudioDevice>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMediaDevices>
#include <QProcess>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStandardPaths>
#include <QtAudio>
#include <algorithm>
#include <numeric>

#include "filepicker.h"

namespace {
constexpr int kUndoLimit = 50;
// Previous restarts the track instead of going back once this far in.
constexpr qint64 kRestartThreshold = 3000;
}

Backend::Backend(const QString &stateDirectory, const QString &cacheDirectory, FilePicker *picker,
                 QObject *parent, const QString &ffprobe, const QString &ffmpeg)
    : QObject(parent),
      m_stateDirectory(stateDirectory),
      m_cacheDirectory(cacheDirectory),
      m_ffmpeg(ffmpeg.isEmpty() ? QStandardPaths::findExecutable(QStringLiteral("ffmpeg")) : ffmpeg),
      m_picker(picker),
      m_playlist(ffprobe),
      m_waveform(cacheDirectory, m_ffmpeg) {
    m_player.setAudioOutput(&m_audio);
    // A copy of the audio as it plays, for the wave ring; playback doesn't wait on it.
    m_player.setAudioBufferOutput(&m_tap);
    connect(&m_tap, &QAudioBufferOutput::audioBufferReceived, &m_spectrum,
            qOverload<const QAudioBuffer &>(&Spectrum::push));
    connect(&m_player, &QMediaPlayer::playbackStateChanged, &m_spectrum,
            [this] { m_spectrum.setPlaying(playing()); });
    // The pulse follows the track's beat grid, from where playback is.
    connect(&m_player, &QMediaPlayer::positionChanged, &m_spectrum, &Spectrum::syncPosition);
    connect(&m_waveform, &Waveform::rhythmChanged, &m_spectrum,
            [this] { m_spectrum.setRhythm(m_waveform.rhythm()); });

    connect(&m_player, &QMediaPlayer::playbackStateChanged, this, &Backend::playingChanged);
    connect(&m_player, &QMediaPlayer::positionChanged, this, &Backend::positionChanged);
    connect(&m_player, &QMediaPlayer::durationChanged, this, &Backend::durationChanged);
    connect(&m_player, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus status) {
        if (status == QMediaPlayer::LoadedMedia && m_pendingPosition > 0) {
            m_player.setPosition(m_pendingPosition);
            m_pendingPosition = 0;
        }
        if (status != QMediaPlayer::EndOfMedia)
            return;
        if (m_repeat == RepeatOne) {
            m_player.setPosition(0);
            m_player.play();
            return;
        }
        const int following = neighbor(1, m_repeat == RepeatAll);
        if (following >= 0) {
            setCurrent(following, true);
        } else {
            // The end of the list: rewind to the start, ready to play again.
            setCurrent(m_order.value(0, -1), false);
        }
    });
    connect(&m_player, &QMediaPlayer::errorOccurred, this, [this](QMediaPlayer::Error error, const QString &message) {
        if (error == QMediaPlayer::NoError)
            return;
        setError(tr("Can't play “%1”: %2").arg(title(), message));
        m_playbackError = true;
    });

    // Qt keeps playing on the device it started with, so follow the system
    // default when headphones or a dock come and go.
    auto *devices = new QMediaDevices(this);
    connect(devices, &QMediaDevices::audioOutputsChanged, this, [this] {
        m_audio.setDevice(QMediaDevices::defaultAudioOutput());
    });

    connect(&m_playlist, &Playlist::trackUpdated, this, [this](int index) {
        if (index == m_current)
            emit currentChanged();
        scheduleSave();
    });

    if (m_picker) {
        connect(m_picker, &FilePicker::selected, this, [this](const QList<QUrl> &urls) { add(urls); });
        connect(m_picker, &FilePicker::failed, this, &Backend::setError);
    }

    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(500);
    connect(&m_saveTimer, &QTimer::timeout, this, &Backend::save);

    load();
    applyVolume();

    if (QMediaDevices::audioOutputs().isEmpty())
        setError(tr("No audio output device was found."));
    else if (!m_playlist.canProbe())
        setError(tr("ffprobe is missing, so tracks show their file names instead of their tags."));
}

Backend::~Backend() {
    save();
    // Cover extractions still running would report back into a
    // half-destroyed backend, so they're cut loose first.
    for (QProcess *process : findChildren<QProcess *>(Qt::FindDirectChildrenOnly)) {
        process->disconnect(this);
        process->kill();
        process->waitForFinished(1000);
    }
}

QString Backend::title() const {
    return m_current < 0 ? QString() : m_playlist.at(m_current).displayTitle();
}

QString Backend::artist() const {
    return m_playlist.at(m_current).artist;
}

QString Backend::album() const {
    return m_playlist.at(m_current).album;
}

bool Backend::playing() const {
    return m_player.playbackState() == QMediaPlayer::PlayingState;
}

qint64 Backend::position() const {
    if (m_current < 0)
        return 0;
    return m_pendingPosition > 0 ? m_pendingPosition : m_player.position();
}

qint64 Backend::duration() const {
    if (m_current < 0)
        return -1;
    const qint64 fromPlayer = m_player.duration();
    return fromPlayer > 0 ? fromPlayer : m_playlist.at(m_current).duration;
}

void Backend::setVolume(double volume) {
    volume = qBound(0.0, volume, 1.0);
    if (qFuzzyCompare(volume + 1, m_volume + 1))
        return;
    m_volume = volume;
    applyVolume();
    emit volumeChanged();
    scheduleSave();
}

void Backend::setPlaylistHeight(double fraction) {
    fraction = qBound(0.0, fraction, 1.0);
    if (qFuzzyCompare(fraction + 1, m_playlistHeight + 1))
        return;
    m_playlistHeight = fraction;
    emit playlistHeightChanged();
    scheduleSave();
}

void Backend::setMuted(bool muted) {
    if (muted == m_muted)
        return;
    m_muted = muted;
    applyVolume();
    emit volumeChanged();
    scheduleSave();
}

// The slider moves in steps that sound even, so map it onto the output's
// linear scale.
void Backend::applyVolume() {
    m_audio.setVolume(QtAudio::convertVolume(m_volume, QtAudio::LogarithmicVolumeScale,
                                             QtAudio::LinearVolumeScale));
    m_audio.setMuted(m_muted);
}

void Backend::changeVolume(double delta) {
    if (m_muted)
        setMuted(false);
    setVolume(m_volume + delta);
}

void Backend::setShuffle(bool shuffle) {
    if (shuffle == m_shuffle)
        return;
    m_shuffle = shuffle;
    rebuildOrder();
    emit modeChanged();
    scheduleSave();
}

void Backend::setRepeat(int repeat) {
    repeat = qBound(int(RepeatOff), repeat, int(RepeatOne));
    if (repeat == m_repeat)
        return;
    m_repeat = repeat;
    emit modeChanged();
    scheduleSave();
}

void Backend::cycleRepeat() {
    setRepeat((m_repeat + 1) % 3);
}

void Backend::addFiles() {
    if (m_picker)
        m_picker->openFiles();
}

void Backend::addFolder() {
    if (m_picker)
        m_picker->openFolder();
}

void Backend::add(const QList<QUrl> &urls, bool play) {
    const QList<QUrl> files = Playlist::expand(urls);
    if (files.isEmpty()) {
        setError(tr("No music files were found there."));
        return;
    }
    remember();
    const bool wasEmpty = m_playlist.count() == 0;
    const int first = m_playlist.append(files);
    rebuildOrder();
    if (play)
        setCurrent(first, true);
    else if (wasEmpty || m_current < 0)
        setCurrent(m_shuffle ? m_order.value(0) : first, false);
    scheduleSave();
}

void Backend::playIndex(int index) {
    if (index < 0 || index >= m_playlist.count())
        return;
    if (index == m_current) {
        m_player.setPosition(0);
        play();
        return;
    }
    setCurrent(index, true);
}

void Backend::togglePlay() {
    if (playing())
        pause();
    else
        play();
}

void Backend::play() {
    if (m_current < 0) {
        if (m_playlist.count() == 0)
            return;
        setCurrent(m_order.value(0, 0), true);
        return;
    }
    m_player.play();
}

void Backend::pause() {
    m_player.pause();
}

void Backend::stop() {
    m_player.stop();
}

void Backend::next() {
    const int following = neighbor(1, true);
    if (following >= 0)
        setCurrent(following, playing() || m_current < 0);
}

void Backend::previous() {
    if (m_current >= 0 && position() > kRestartThreshold) {
        seek(0);
        return;
    }
    const int before = neighbor(-1, true);
    if (before >= 0)
        setCurrent(before, playing());
}

void Backend::seek(qint64 position) {
    if (m_current < 0)
        return;
    const qint64 length = duration();
    position = qMax<qint64>(0, length > 0 ? qMin(position, length) : position);
    if (m_player.mediaStatus() == QMediaPlayer::LoadingMedia) {
        m_pendingPosition = position;
        emit positionChanged();
    } else {
        m_pendingPosition = 0;
        m_player.setPosition(position);
    }
    m_spectrum.reset();
    emit seeked(position);
}

void Backend::seekBy(qint64 offset) {
    seek(position() + offset);
}

void Backend::removeAt(int index) {
    if (index < 0 || index >= m_playlist.count())
        return;
    remember();
    const bool wasPlaying = playing();
    m_playlist.removeAt(index);
    if (index < m_current) {
        --m_current;
        rebuildOrder();
        emit currentChanged();
    } else if (index == m_current) {
        // The track that took its place carries on, unless it was the last.
        rebuildOrder();
        m_current = -1;
        const int replacement = qMin(index, m_playlist.count() - 1);
        if (replacement >= 0) {
            setCurrent(replacement, wasPlaying);
        } else {
            m_player.stop();
            m_player.setSource({});
            emit currentChanged();
            emit durationChanged();
            emit positionChanged();
            requestCover();
        }
    } else {
        rebuildOrder();
    }
    scheduleSave();
}

void Backend::clear() {
    if (m_playlist.count() == 0)
        return;
    remember();
    restore({});
    scheduleSave();
}

void Backend::remember() {
    m_undo.append({m_playlist.tracks(), m_current});
    if (m_undo.size() > kUndoLimit)
        m_undo.removeFirst();
    m_redo.clear();
    emit historyChanged();
}

void Backend::undo() {
    if (m_undo.isEmpty())
        return;
    m_redo.append({m_playlist.tracks(), m_current});
    restore(m_undo.takeLast());
    emit historyChanged();
    scheduleSave();
}

void Backend::redo() {
    if (m_redo.isEmpty())
        return;
    m_undo.append({m_playlist.tracks(), m_current});
    restore(m_redo.takeLast());
    emit historyChanged();
    scheduleSave();
}

// Puts a playlist back, keeping the playing track playing when it's still in
// there, so undoing a removal never interrupts the music.
void Backend::restore(const Snapshot &snapshot) {
    const QUrl playingUrl = m_playlist.at(m_current).url;
    m_playlist.setTracks(snapshot.tracks);

    int keep = -1;
    if (!playingUrl.isEmpty()) {
        const int preferred = snapshot.current;
        if (preferred >= 0 && snapshot.tracks.value(preferred).url == playingUrl)
            keep = preferred;
        for (int i = 0; keep < 0 && i < snapshot.tracks.size(); ++i)
            if (snapshot.tracks.at(i).url == playingUrl)
                keep = i;
    }

    if (keep >= 0) {
        m_current = keep;
        rebuildOrder();
        emit currentChanged();
    } else {
        m_player.stop();
        m_current = -1;
        rebuildOrder();
        if (snapshot.tracks.isEmpty()) {
            m_player.setSource({});
            emit currentChanged();
            emit durationChanged();
            emit positionChanged();
            requestCover();
        } else {
            setCurrent(qBound(0, snapshot.current, int(snapshot.tracks.size()) - 1), false);
        }
    }
}

void Backend::setCurrent(int index, bool autoplay) {
    if (index < 0 || index >= m_playlist.count())
        return;
    m_current = index;
    m_pendingPosition = 0;
    m_player.setSource(m_playlist.at(index).url);
    // A track that couldn't play stops being news once another is picked.
    if (m_playbackError)
        dismissError();
    emit currentChanged();
    emit durationChanged();
    emit positionChanged();
    requestCover();
    if (autoplay)
        m_player.play();
    scheduleSave();
}

int Backend::neighbor(int direction, bool wrap) const {
    const int count = m_order.size();
    if (count == 0)
        return -1;
    if (m_current < 0)
        return m_order.first();
    int position = m_order.indexOf(m_current) + direction;
    if (position < 0 || position >= count) {
        if (!wrap)
            return -1;
        position = (position + count) % count;
    }
    return m_order.at(position);
}

// Shuffle plays every track once before repeating any, starting from the
// current one, rather than drawing a random track each time.
void Backend::rebuildOrder() {
    m_order.resize(m_playlist.count());
    std::iota(m_order.begin(), m_order.end(), 0);
    if (!m_shuffle)
        return;
    std::shuffle(m_order.begin(), m_order.end(), *QRandomGenerator::global());
    const auto current = std::find(m_order.begin(), m_order.end(), m_current);
    if (current != m_order.end())
        std::iter_swap(m_order.begin(), current);
}

void Backend::setError(const QString &message) {
    if (message == m_error)
        return;
    m_error = message;
    m_playbackError = false;
    emit errorChanged();
}

void Backend::dismissError() {
    setError({});
}

// Embedded cover art is pulled out once with ffmpeg and cached by file and
// modification time, so a changed file gets its new cover.
void Backend::requestCover() {
    const Track track = m_playlist.at(m_current);
    // The track's shape comes from the same file, so it's asked for here too.
    m_waveform.request(track.url);
    if (!track.url.isLocalFile()) {
        m_coverKey.clear();
        setCover({});
        return;
    }
    const QFileInfo info(track.url.toLocalFile());
    const QString key = QString::fromLatin1(QCryptographicHash::hash(
        (info.absoluteFilePath() + QString::number(info.lastModified().toMSecsSinceEpoch())).toUtf8(),
        QCryptographicHash::Sha1).toHex());
    const QString directory = m_cacheDirectory + "/covers";
    const QString target = directory + "/" + key + ".png";
    m_coverKey = key;

    if (QFileInfo::exists(target)) {
        setCover(QUrl::fromLocalFile(target));
        return;
    }
    setCover({});
    if (m_ffmpeg.isEmpty() || m_noCover.contains(key) || !QDir().mkpath(directory))
        return;

    // Written beside the target and renamed, so a half-written cover is never shown.
    const QString part = target + ".part";
    auto *process = new QProcess(this);
    connect(process, &QProcess::finished, this, [=, this](int code, QProcess::ExitStatus status) {
        process->deleteLater();
        if (code == 0 && status == QProcess::NormalExit && QFileInfo(part).size() > 0) {
            QFile::remove(target);
            QFile::rename(part, target);
        } else {
            QFile::remove(part);
            m_noCover.insert(key);
        }
        if (m_coverKey == key && QFileInfo::exists(target))
            setCover(QUrl::fromLocalFile(target));
    });
    connect(process, &QProcess::errorOccurred, this, [=, this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            process->deleteLater();
            m_noCover.insert(key);
        }
    });
    process->start(m_ffmpeg, {"-nostdin", "-v", "error", "-y", "-i", info.absoluteFilePath(),
                              "-map", "0:v:0", "-frames:v", "1",
                              "-vf", "scale=600:600:force_original_aspect_ratio=decrease",
                              "-f", "image2", "-c:v", "png", part});
}

void Backend::setCover(const QUrl &cover) {
    if (cover == m_cover)
        return;
    m_cover = cover;
    m_mood.clear();
    if (cover.isLocalFile()) {
        for (const QColor &color : moodOf(QImage(cover.toLocalFile())))
            m_mood.append(color);
    }
    emit coverChanged();
}

QList<QColor> Backend::moodOf(const QImage &image) {
    if (image.isNull())
        return {};
    // A thumbnail is plenty to see what colours there are.
    const QImage small = image.scaled(32, 32, Qt::IgnoreAspectRatio, Qt::SmoothTransformation)
                             .convertToFormat(QImage::Format_RGB32);
    // Sorted into twelve hues, each pixel counting as much as it's vivid.
    struct Bucket {
        double r = 0, g = 0, b = 0, weight = 0;
    };
    Bucket buckets[12];
    double total = 0;
    for (int y = 0; y < small.height(); ++y) {
        for (int x = 0; x < small.width(); ++x) {
            const QColor pixel = small.pixelColor(x, y);
            const qreal saturation = pixel.hsvSaturationF(), value = pixel.valueF();
            if (pixel.hsvHue() < 0 || saturation < 0.2 || value < 0.15)
                continue;
            const double weight = saturation * value;
            Bucket &bucket = buckets[pixel.hsvHue() / 30];
            bucket.r += pixel.redF() * weight;
            bucket.g += pixel.greenF() * weight;
            bucket.b += pixel.blueF() * weight;
            bucket.weight += weight;
            total += weight;
        }
    }
    if (total <= 0)
        return {};

    QList<const Bucket *> order;
    for (const Bucket &bucket : buckets)
        order.append(&bucket);
    std::sort(order.begin(), order.end(), [](const Bucket *a, const Bucket *b) { return a->weight > b->weight; });

    QList<QColor> colors;
    for (const Bucket *bucket : order) {
        // Only hues that really are in the picture, not a stray pixel.
        if (colors.size() == 3 || bucket->weight < total * 0.08)
            break;
        QColor color = QColor::fromRgbF(bucket->r / bucket->weight, bucket->g / bucket->weight,
                                        bucket->b / bucket->weight);
        // Even brightness, and colourful but not garish, so they glow alike.
        color.setHsvF(color.hsvHueF(), qBound(0.45, color.hsvSaturationF(), 0.85), 0.8);
        colors.append(color);
    }
    return colors;
}

void Backend::scheduleSave() {
    m_saveTimer.start();
}

void Backend::save() {
    m_saveTimer.stop();
    if (m_stateDirectory.isEmpty() || !QDir().mkpath(m_stateDirectory))
        return;

    QJsonArray tracks;
    for (const Track &track : m_playlist.tracks()) {
        tracks.append(QJsonObject{
            {"url", track.url.toString()},
            {"title", track.title},
            {"artist", track.artist},
            {"album", track.album},
            {"duration", track.duration},
            {"probed", track.probed},
        });
    }
    const QJsonObject root{
        {"tracks", tracks},
        {"current", m_current},
        {"position", position()},
        {"volume", m_volume},
        {"muted", m_muted},
        {"shuffle", m_shuffle},
        {"repeat", m_repeat},
        {"playlistHeight", m_playlistHeight},
    };

    // QSaveFile writes beside the session and renames over it, so a crash
    // mid-write never loses the playlist.
    QSaveFile file(m_stateDirectory + "/session.json");
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(root).toJson());
        file.commit();
    }
}

void Backend::load() {
    QFile file(m_stateDirectory + "/session.json");
    if (!file.open(QIODevice::ReadOnly))
        return;
    const QJsonObject root = QJsonDocument::fromJson(file.readAll()).object();

    QVector<Track> tracks;
    for (const QJsonValue &value : root.value("tracks").toArray()) {
        const QJsonObject object = value.toObject();
        Track track;
        track.url = QUrl(object.value("url").toString());
        if (track.url.isEmpty())
            continue;
        track.title = object.value("title").toString();
        track.artist = object.value("artist").toString();
        track.album = object.value("album").toString();
        track.duration = qint64(object.value("duration").toDouble(-1));
        track.probed = object.value("probed").toBool();
        tracks.append(track);
    }

    m_volume = qBound(0.0, root.value("volume").toDouble(0.8), 1.0);
    m_muted = root.value("muted").toBool();
    m_shuffle = root.value("shuffle").toBool();
    m_repeat = qBound(int(RepeatOff), root.value("repeat").toInt(), int(RepeatOne));
    m_playlistHeight = qBound(0.0, root.value("playlistHeight").toDouble(0.75), 1.0);
    m_playlist.setTracks(tracks);

    const int current = root.value("current").toInt(-1);
    m_current = -1;
    rebuildOrder();
    if (current >= 0 && current < tracks.size()) {
        setCurrent(current, false);
        m_pendingPosition = qMax<qint64>(0, qint64(root.value("position").toDouble()));
        rebuildOrder();
    }
}
