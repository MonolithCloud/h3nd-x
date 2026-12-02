#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "filepicker.h"
#include "playlist.h"
#include "theme.h"
#include "translator.h"

namespace {
class FakePicker : public FilePicker {
public:
    void openFiles() override { emit selected(files); }
    void openFolder() override {}
    QList<QUrl> files;
};

// ffprobe and ffmpeg that always fail, so tests never read real media.
const QString kNoTool = QStringLiteral("/bin/false");
}

class HayTests : public QObject {
    Q_OBJECT

private slots:
    void expandFindsAudioInNaturalOrder()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("album");
        for (const char *name : {"album/10 Ten.mp3", "album/2 Two.flac", "album/cover.jpg", "album/1 One.OGG"})
            touch(dir.filePath(name));

        const QList<QUrl> files = Playlist::expand({QUrl::fromLocalFile(dir.path())});
        QCOMPARE(names(files), QStringList({"1 One.OGG", "2 Two.flac", "10 Ten.mp3"}));
    }

    void expandSkipsNonAudioAndMissingFiles()
    {
        QTemporaryDir dir;
        touch(dir.filePath("notes.txt"));
        const QList<QUrl> files = Playlist::expand({QUrl::fromLocalFile(dir.filePath("notes.txt")),
                                                    QUrl::fromLocalFile(dir.filePath("gone.mp3")),
                                                    QUrl("https://example.com/a.mp3")});
        QVERIFY(files.isEmpty());
    }

    void probeReadsTagsFromFormatAndStream()
    {
        Track mp3{QUrl::fromLocalFile("/music/a.mp3")};
        Playlist::applyProbe(mp3, R"({"format": {"duration": "61.5", "tags": {"title": "Low Sun",
            "artist": "The Meadow Lanterns", "album": "Northern Fields"}}, "streams": [{}]})");
        QCOMPARE(mp3.title, QString("Low Sun"));
        QCOMPARE(mp3.artist, QString("The Meadow Lanterns"));
        QCOMPARE(mp3.album, QString("Northern Fields"));
        QCOMPARE(mp3.duration, qint64(61500));
        QVERIFY(mp3.probed);

        // Ogg keeps Vorbis comments, upper-case, on the stream.
        Track ogg{QUrl::fromLocalFile("/music/b.ogg")};
        Playlist::applyProbe(ogg, R"({"format": {"duration": "30.0"}, "streams": [{"tags": {"TITLE": "Bales",
            "ALBUM_ARTIST": "Ida"}}]})");
        QCOMPARE(ogg.title, QString("Bales"));
        QCOMPARE(ogg.artist, QString("Ida"));
    }

    void untaggedTracksShowTheirFileName()
    {
        Track track{QUrl::fromLocalFile("/music/07 Hayloft Waltz.mp3")};
        Playlist::applyProbe(track, "not json");
        QCOMPARE(track.displayTitle(), QString("07 Hayloft Waltz"));
        QCOMPARE(track.duration, qint64(-1));
    }

    void addingSelectsTheFirstTrack()
    {
        QTemporaryDir dir;
        Backend backend(dir.filePath("state"), dir.filePath("cache"), nullptr, nullptr, kNoTool, kNoTool);
        backend.add(makeAlbum(dir, 3));
        QCOMPARE(backend.playlist()->count(), 3);
        QCOMPARE(backend.currentIndex(), 0);
        QCOMPARE(backend.title(), QString("1 Song"));
        QVERIFY(!backend.playing());
    }

    void addingNothingSaysSo()
    {
        QTemporaryDir dir;
        Backend backend(dir.filePath("state"), dir.filePath("cache"), nullptr, nullptr, kNoTool, kNoTool);
        backend.dismissError();
        backend.add({QUrl::fromLocalFile(dir.path())});
        QCOMPARE(backend.playlist()->count(), 0);
        QVERIFY(!backend.error().isEmpty());
    }

    void pickerAddsWhatWasPicked()
    {
        QTemporaryDir dir;
        FakePicker picker;
        picker.files = makeAlbum(dir, 2);
        Backend backend(dir.filePath("state"), dir.filePath("cache"), &picker, nullptr, kNoTool, kNoTool);
        backend.addFiles();
        QCOMPARE(backend.playlist()->count(), 2);
    }

    void nextAndPreviousWrap()
    {
        QTemporaryDir dir;
        Backend backend(dir.filePath("state"), dir.filePath("cache"), nullptr, nullptr, kNoTool, kNoTool);
        backend.add(makeAlbum(dir, 3));
        backend.next();
        backend.next();
        QCOMPARE(backend.currentIndex(), 2);
        backend.next();
        QCOMPARE(backend.currentIndex(), 0);
        backend.previous();
        QCOMPARE(backend.currentIndex(), 2);
    }

    void shuffleVisitsEveryTrackOnce()
    {
        QTemporaryDir dir;
        Backend backend(dir.filePath("state"), dir.filePath("cache"), nullptr, nullptr, kNoTool, kNoTool);
        backend.add(makeAlbum(dir, 8));
        backend.playIndex(3);
        backend.setShuffle(true);
        QCOMPARE(backend.order().first(), 3);

        QSet<int> seen{backend.currentIndex()};
        for (int i = 0; i < 7; ++i) {
            backend.next();
            seen.insert(backend.currentIndex());
        }
        QCOMPARE(seen.size(), 8);
    }

    void removingKeepsTheCurrentTrack()
    {
        QTemporaryDir dir;
        Backend backend(dir.filePath("state"), dir.filePath("cache"), nullptr, nullptr, kNoTool, kNoTool);
        backend.add(makeAlbum(dir, 4));
        backend.playIndex(2);
        backend.pause();
        backend.removeAt(0);
        QCOMPARE(backend.currentIndex(), 1);
        QCOMPARE(backend.title(), QString("3 Song"));

        // Removing the current track moves on to the one that took its place.
        backend.removeAt(1);
        QCOMPARE(backend.title(), QString("4 Song"));
    }

    void undoAndRedoRemovals()
    {
        QTemporaryDir dir;
        Backend backend(dir.filePath("state"), dir.filePath("cache"), nullptr, nullptr, kNoTool, kNoTool);
        backend.add(makeAlbum(dir, 3));
        backend.next();
        backend.removeAt(0);
        QCOMPARE(backend.playlist()->count(), 2);
        backend.undo();
        QCOMPARE(backend.playlist()->count(), 3);
        QCOMPARE(backend.title(), QString("2 Song"));
        QCOMPARE(backend.currentIndex(), 1);
        backend.redo();
        QCOMPARE(backend.playlist()->count(), 2);

        backend.clear();
        QCOMPARE(backend.playlist()->count(), 0);
        QCOMPARE(backend.currentIndex(), -1);
        QCOMPARE(backend.duration(), qint64(-1));
        backend.undo();
        QCOMPARE(backend.playlist()->count(), 2);
        QVERIFY(backend.currentIndex() >= 0);
    }

    void sessionSurvivesARestart()
    {
        QTemporaryDir dir;
        {
            Backend backend(dir.filePath("state"), dir.filePath("cache"), nullptr, nullptr, kNoTool, kNoTool);
            backend.add(makeAlbum(dir, 3));
            backend.next();
            backend.setVolume(0.4);
            backend.setShuffle(true);
            backend.setRepeat(Backend::RepeatOne);
        }
        QVERIFY(QFile::exists(dir.filePath("state/session.json")));

        Backend backend(dir.filePath("state"), dir.filePath("cache"), nullptr, nullptr, kNoTool, kNoTool);
        QCOMPARE(backend.playlist()->count(), 3);
        QCOMPARE(backend.currentIndex(), 1);
        QCOMPARE(backend.volume(), 0.4);
        QVERIFY(backend.shuffle());
        QCOMPARE(backend.repeat(), int(Backend::RepeatOne));
        QVERIFY(!backend.playing());
    }

    void volumeStaysInRange()
    {
        QTemporaryDir dir;
        Backend backend(dir.filePath("state"), dir.filePath("cache"), nullptr, nullptr, kNoTool, kNoTool);
        backend.setMuted(true);
        backend.setVolume(0.98);
        backend.changeVolume(0.05);
        QCOMPARE(backend.volume(), 1.0);
        QVERIFY(!backend.muted());
        backend.setVolume(-1);
        QCOMPARE(backend.volume(), 0.0);
    }

    void themeFallsBack()
    {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QString("black"));
    }

    void themeReadsAccent()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("theme");
        write(dir.path() + "/theme/colors.toml", "accent = \"#112233\"\n");
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#112233"));
        QCOMPARE(theme.accentForeground(), QString("white"));
    }

    void themeFollowsHyprlandRounding()
    {
        QTemporaryDir dir;
        const QString response = dir.filePath("response.json"), command = dir.filePath("hyprctl");
        write(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n");
        QVERIFY(QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        write(response, "{\"int\":0}");

        Theme theme(dir.path(), nullptr, command);
        QCOMPARE(theme.radius(), 0);
        write(response, "{\"int\":6}");
        QTRY_COMPARE(theme.radius(), 6);
    }

    void translatorFallsBackToEnglish()
    {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Playlist").isNull());
    }

    void translatorFollowsTheLanguageFile()
    {
        QTemporaryDir dir;
        write(dir.path() + "/language", "de\n");
        Translator translator(dir.path() + "/language", QFINDTESTDATA("../src/i18n"));
        QCOMPARE(translator.language(), QString("de"));
        QCOMPARE(translator.translate("Main", "Playlist"), QString("Wiedergabeliste"));
        QCOMPARE(translator.translate("Main", "%n tracks", nullptr, 1), QString("%n Titel"));
    }

    void everyCatalogIsValidJson()
    {
        const QDir i18n(QFINDTESTDATA("../src/i18n"));
        const QStringList catalogs = i18n.entryList({"*.json"});
        QVERIFY(!catalogs.isEmpty());
        for (const QString &name : catalogs) {
            QFile file(i18n.filePath(name));
            QVERIFY(file.open(QIODevice::ReadOnly));
            QJsonParseError error;
            QJsonDocument::fromJson(file.readAll(), &error);
            QVERIFY2(error.error == QJsonParseError::NoError, qPrintable(name + ": " + error.errorString()));
        }
    }

private:
    static void touch(const QString &path) { write(path, "x"); }

    static void write(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(contents);
    }

    static QList<QUrl> makeAlbum(QTemporaryDir &dir, int count)
    {
        QDir(dir.path()).mkpath("album");
        for (int i = 1; i <= count; ++i)
            touch(dir.filePath(QString("album/%1 Song.mp3").arg(i)));
        return {QUrl::fromLocalFile(dir.filePath("album"))};
    }

    static QStringList names(const QList<QUrl> &urls)
    {
        QStringList result;
        for (const QUrl &url : urls)
            result.append(url.fileName());
        return result;
    }
};

QTEST_MAIN(HayTests)
#include "hay_tests.moc"
