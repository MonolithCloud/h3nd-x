#include "mpris.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QMimeDatabase>

#include "backend.h"
#include "playlist.h"

namespace {
const QString kPath = QStringLiteral("/org/mpris/MediaPlayer2");
const QString kPlayerInterface = QStringLiteral("org.mpris.MediaPlayer2.Player");

QDBusObjectPath trackId(int index) {
    return QDBusObjectPath(index < 0 ? QStringLiteral("/org/mpris/MediaPlayer2/TrackList/NoTrack")
                                     : QStringLiteral("/app/hay/track/%1").arg(index));
}
}

Mpris::Mpris(Backend *backend, QObject *parent) : QObject(parent), m_backend(backend) {
    auto *player = new MprisPlayer(this);
    new MprisRoot(this);

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;
    bus.registerObject(kPath, this);
    // A second Hay gets its own name, as MPRIS asks, rather than none.
    if (!bus.registerService(QStringLiteral("org.mpris.MediaPlayer2.hay")))
        bus.registerService(QStringLiteral("org.mpris.MediaPlayer2.hay.instance%1")
                                .arg(QCoreApplication::applicationPid()));

    connect(backend, &Backend::playingChanged, this, [this] { notify({"PlaybackStatus"}); });
    connect(backend, &Backend::currentChanged, this, [this] {
        notify({"Metadata", "CanGoNext", "CanGoPrevious", "CanPlay", "CanPause", "CanSeek"});
    });
    connect(backend, &Backend::coverChanged, this, [this] { notify({"Metadata"}); });
    connect(backend, &Backend::durationChanged, this, [this] { notify({"Metadata"}); });
    connect(backend, &Backend::volumeChanged, this, [this] { notify({"Volume"}); });
    connect(backend, &Backend::modeChanged, this, [this] { notify({"LoopStatus", "Shuffle"}); });
    connect(backend, &Backend::seeked, player, [player](qint64 position) { emit player->Seeked(position * 1000); });
}

// MPRIS clients learn about changes only from PropertiesChanged, which Qt's
// adaptors don't send on their own.
void Mpris::notify(const QStringList &properties) {
    auto *player = findChild<MprisPlayer *>();
    QVariantMap changed;
    for (const QString &name : properties)
        changed.insert(name, player->property(name.toLatin1().constData()));
    QDBusMessage signal = QDBusMessage::createSignal(kPath, QStringLiteral("org.freedesktop.DBus.Properties"),
                                                     QStringLiteral("PropertiesChanged"));
    signal << kPlayerInterface << changed << QStringList();
    QDBusConnection::sessionBus().send(signal);
}

QStringList MprisRoot::supportedMimeTypes() const {
    QStringList types;
    QMimeDatabase database;
    for (const QString &extension : Playlist::audioExtensions())
        types.append(database.mimeTypeForFile("x." + extension, QMimeDatabase::MatchExtension).name());
    types.removeDuplicates();
    return types;
}

void MprisRoot::Raise() { m_mpris->backend()->raise(); }
void MprisRoot::Quit() { QCoreApplication::quit(); }

QString MprisPlayer::playbackStatus() const {
    Backend *b = m_mpris->backend();
    if (b->playing())
        return QStringLiteral("Playing");
    return b->currentIndex() >= 0 && b->position() > 0 ? QStringLiteral("Paused") : QStringLiteral("Stopped");
}

QString MprisPlayer::loopStatus() const {
    switch (m_mpris->backend()->repeat()) {
    case Backend::RepeatAll: return QStringLiteral("Playlist");
    case Backend::RepeatOne: return QStringLiteral("Track");
    }
    return QStringLiteral("None");
}

void MprisPlayer::setLoopStatus(const QString &status) {
    m_mpris->backend()->setRepeat(status == "Playlist" ? Backend::RepeatAll
                                  : status == "Track"  ? Backend::RepeatOne
                                                       : Backend::RepeatOff);
}

bool MprisPlayer::shuffle() const { return m_mpris->backend()->shuffle(); }
void MprisPlayer::setShuffle(bool shuffle) { m_mpris->backend()->setShuffle(shuffle); }
double MprisPlayer::volume() const { return m_mpris->backend()->muted() ? 0.0 : m_mpris->backend()->volume(); }
void MprisPlayer::setVolume(double volume) { m_mpris->backend()->setMuted(false); m_mpris->backend()->setVolume(volume); }
qlonglong MprisPlayer::position() const { return m_mpris->backend()->position() * 1000; }
bool MprisPlayer::hasTracks() const { return m_mpris->backend()->playlist()->count() > 0; }

QVariantMap MprisPlayer::metadata() const {
    Backend *b = m_mpris->backend();
    QVariantMap map{{"mpris:trackid", QVariant::fromValue(trackId(b->currentIndex()))}};
    if (b->currentIndex() < 0)
        return map;
    const Track track = b->playlist()->at(b->currentIndex());
    map.insert("xesam:title", track.displayTitle());
    map.insert("xesam:url", track.url.toString());
    if (!track.artist.isEmpty())
        map.insert("xesam:artist", QStringList{track.artist});
    if (!track.album.isEmpty())
        map.insert("xesam:album", track.album);
    if (b->duration() > 0)
        map.insert("mpris:length", qlonglong(b->duration() * 1000));
    if (!b->coverUrl().isEmpty())
        map.insert("mpris:artUrl", b->coverUrl().toString());
    return map;
}

void MprisPlayer::Next() { m_mpris->backend()->next(); }
void MprisPlayer::Previous() { m_mpris->backend()->previous(); }
void MprisPlayer::Pause() { m_mpris->backend()->pause(); }
void MprisPlayer::PlayPause() { m_mpris->backend()->togglePlay(); }
void MprisPlayer::Stop() { m_mpris->backend()->stop(); }
void MprisPlayer::Play() { m_mpris->backend()->play(); }
void MprisPlayer::Seek(qlonglong offset) { m_mpris->backend()->seekBy(offset / 1000); }

void MprisPlayer::SetPosition(const QDBusObjectPath &id, qlonglong position) {
    // Ignored when it names a track that's no longer current, as MPRIS asks.
    if (id == trackId(m_mpris->backend()->currentIndex()))
        m_mpris->backend()->seek(position / 1000);
}

void MprisPlayer::OpenUri(const QString &uri) {
    m_mpris->backend()->add({QUrl(uri)}, true);
}
