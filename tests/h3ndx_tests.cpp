#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "filepicker.h"
#include "playlist.h"
#include "rhythm.h"
#include "spectrum.h"
#include "theme.h"
#include "translator.h"
#include "waveform.h"
#include "wavering.h"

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

class H3ndXTests : public QObject {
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

    void droppingAppendsAndPlaysTheFirstAdded()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("a");
        QDir(dir.path()).mkpath("b");
        for (const char *name : {"a/1.mp3", "a/2.mp3", "b/1.flac", "b/2.flac", "b/notes.txt"})
            touch(dir.filePath(name));
        Backend backend(dir.filePath("state"), dir.filePath("cache"), nullptr, nullptr, kNoTool, kNoTool);
        backend.add({QUrl::fromLocalFile(dir.filePath("a"))});
        QCOMPARE(backend.currentIndex(), 0);

        // A folder dropped later: its audio goes to the end, and its first plays.
        backend.add({QUrl::fromLocalFile(dir.filePath("b"))}, true);
        QCOMPARE(backend.playlist()->count(), 4);
        QCOMPARE(backend.currentIndex(), 2);
        QVERIFY(backend.playlist()->at(2).url.toLocalFile().endsWith("b/1.flac"));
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

    void movingKeepsTheCurrentTrack()
    {
        QTemporaryDir dir;
        Backend backend(dir.filePath("state"), dir.filePath("cache"), nullptr, nullptr, kNoTool, kNoTool);
        backend.add(makeAlbum(dir, 4));
        backend.playIndex(1);
        backend.pause();

        // The playing track carried down, then a track moved past it.
        backend.move(1, 3);
        QCOMPARE(backend.currentIndex(), 3);
        QCOMPARE(backend.title(), QString("2 Song"));
        QCOMPARE(backend.playlist()->at(1).displayTitle(), QString("3 Song"));
        backend.move(0, 3);
        QCOMPARE(backend.currentIndex(), 2);
        QCOMPARE(backend.title(), QString("2 Song"));

        // next() follows the new order.
        backend.next();
        QCOMPARE(backend.title(), QString("1 Song"));

        backend.undo();
        QCOMPARE(backend.playlist()->at(3).displayTitle(), QString("2 Song"));
    }

    void movingWhileShuffledKeepsWhatsLeft()
    {
        QTemporaryDir dir;
        Backend backend(dir.filePath("state"), dir.filePath("cache"), nullptr, nullptr, kNoTool, kNoTool);
        backend.add(makeAlbum(dir, 6));
        backend.setShuffle(true);
        QStringList before;
        for (int i : backend.order())
            before << backend.playlist()->at(i).displayTitle();
        backend.move(5, 0);
        QStringList after;
        for (int i : backend.order())
            after << backend.playlist()->at(i).displayTitle();
        QCOMPARE(after, before);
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
            backend.setPlaylistHeight(0.5);
            backend.setVisualization(Backend::Horizontal);
        }
        QVERIFY(QFile::exists(dir.filePath("state/session.json")));

        Backend backend(dir.filePath("state"), dir.filePath("cache"), nullptr, nullptr, kNoTool, kNoTool);
        QCOMPARE(backend.playlist()->count(), 3);
        QCOMPARE(backend.currentIndex(), 1);
        QCOMPARE(backend.volume(), 0.4);
        QVERIFY(backend.shuffle());
        QCOMPARE(backend.repeat(), int(Backend::RepeatOne));
        QCOMPARE(backend.playlistHeight(), 0.5);
        QCOMPARE(backend.visualization(), int(Backend::Horizontal));
        QVERIFY(!backend.playing());
    }

    void visualizationCyclesRound()
    {
        QTemporaryDir dir;
        Backend backend(dir.filePath("state"), dir.filePath("cache"), nullptr, nullptr, kNoTool, kNoTool);
        QCOMPARE(backend.visualization(), int(Backend::Radial));
        backend.cycleVisualization();
        QCOMPARE(backend.visualization(), int(Backend::Horizontal));
        backend.cycleVisualization();
        QCOMPARE(backend.visualization(), int(Backend::NoVisualization));
        backend.cycleVisualization();
        QCOMPARE(backend.visualization(), int(Backend::Radial));
        backend.setVisualization(7);
        QCOMPARE(backend.visualization(), int(Backend::NoVisualization));
    }

    void ringFindsWhereAPointIsAlongIt()
    {
        WaveRing ring;
        ring.setSize(QSizeF(200, 200));
        ring.setRadius(50);
        ring.setReach(30);
        // Round: clockwise from the top, and nothing off the ticks.
        QCOMPARE(ring.alongAt(100, 40), 0.0);
        QCOMPARE(ring.alongAt(160, 100), 0.25);
        QCOMPARE(ring.alongAt(100, 160), 0.5);
        QCOMPARE(ring.alongAt(100, 100), -1.0);
        QCOMPARE(ring.alongAt(100, 100, true), 0.5);
        ring.setShift(0.25);
        QCOMPARE(ring.alongAt(160, 100), 0.0);

        // Along a line with room for the button in the middle: the track
        // closes up either side of it.
        ring.setShift(0);
        ring.setHorizontal(true);
        ring.setLineWidth(4);
        ring.setRadius(2);
        ring.setSize(QSizeF(208, 100));
        ring.setGap(100);
        // 4 px margins, 50 px of track either side of the gap.
        QCOMPARE(ring.alongAt(4, 50), 0.0);
        QCOMPARE(ring.alongAt(29, 50), 0.25);
        QCOMPARE(ring.alongAt(154, 50), 0.5);
        QCOMPARE(ring.alongAt(179, 50), 0.75);
        QCOMPARE(ring.alongAt(204, 50), 1.0);
        QCOMPARE(ring.alongAt(100, 50), -1.0);            // the button
        QCOMPARE(ring.alongAt(29, 0), -1.0);              // above the ticks
        QCOMPARE(ring.alongAt(29, 0, true), 0.25);
    }

    void spectrumRestsWhenNothingShowsIt()
    {
        Spectrum spectrum;
        spectrum.setPlaying(true);
        QVector<float> tone(Spectrum::WindowSize * 2);
        for (int i = 0; i < tone.size(); ++i)
            tone[i] = 0.8f * float(std::sin(2 * M_PI * 220 * i / 48000.0));
        const auto loudest = [&] {
            qreal top = 0;
            for (qreal level : spectrum.levels())
                top = qMax(top, level);
            return top;
        };

        // Listening, a tone shows up in the levels.
        spectrum.push(tone.constData(), int(tone.size()), 48000);
        QTRY_VERIFY_WITH_TIMEOUT(loudest() > 0.1, 1000);

        // Switched off, the levels drop at once and stay down.
        QSignalSpy toggled(&spectrum, &Spectrum::activeChanged);
        spectrum.setActive(false);
        QCOMPARE(toggled.count(), 1);
        QVERIFY(!spectrum.listening());
        QCOMPARE(loudest(), 0.0);
        spectrum.push(tone.constData(), int(tone.size()), 48000);
        QTest::qWait(150);
        QCOMPARE(loudest(), 0.0);

        // Hidden counts as off too, whatever active says.
        spectrum.setActive(true);
        QVERIFY(spectrum.listening());
        spectrum.setHidden(true);
        QVERIFY(!spectrum.listening());
        spectrum.setHidden(false);
        spectrum.push(tone.constData(), int(tone.size()), 48000);
        QTRY_VERIFY_WITH_TIMEOUT(loudest() > 0.1, 1000);
    }

    void phraseStaysInRangeAndSwellsWithLoudness()
    {
        qreal quiet = 0, loud = 0;
        for (int i = 0; i < 128; ++i) {
            const qreal soft = WaveRing::phraseLevel(i, 128, 3.7, 0);
            const qreal full = WaveRing::phraseLevel(i, 128, 3.7, 1);
            QVERIFY(soft >= 0.1 && soft <= 1);
            QVERIFY(full >= soft);
            quiet += soft;
            loud += full;
        }
        QVERIFY(loud > quiet * 1.5);
        QCOMPARE(WaveRing::phraseLevel(0, 0, 0, 0), 0.0);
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

    void themeReadsBackgroundAndForeground()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("theme");
        write(dir.path() + "/theme/colors.toml",
              "accent = \"#7daea3\"\nbackground = \"#282828\"\ndark_background = \"#1e1e1e\"\n"
              "foreground = \"#d4be98\"\n");
        Theme theme(dir.path());
        QCOMPARE(theme.background(), QColor("#282828"));
        QCOMPARE(theme.foreground(), QColor("#d4be98"));
        QVERIFY(theme.dark());
        QCOMPARE(theme.sunken(), QColor("#1e1e1e"));   // the theme's own dark_background
        // Shades run from the background to the foreground, in order.
        const QList<QColor> shades{theme.background(), theme.surface(), theme.hover(), theme.line(),
                                   theme.faint(), theme.hint(), theme.subtle(), theme.muted(), theme.foreground()};
        for (int i = 1; i < shades.size(); ++i)
            QVERIFY(shades[i].lightnessF() > shades[i - 1].lightnessF());

        // A light theme reads as light, and a theme without colours keeps H3nd-X's own.
        write(dir.path() + "/theme/colors.toml", "background = \"#fbf1c7\"\nforeground = \"#3c3836\"\n");
        QTRY_VERIFY(!theme.dark());
        // Without a dark_background, a darker shade of the background.
        QVERIFY(theme.sunken().lightnessF() < theme.background().lightnessF());
        QTemporaryDir empty;
        Theme fallback(empty.path());
        QCOMPARE(fallback.background(), QColor("#0e0e10"));
        QVERIFY(fallback.dark());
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

    void spectrumFindsAToneInItsBand()
    {
        const int rate = 48000;
        QVector<float> tone(Spectrum::WindowSize);
        for (int i = 0; i < tone.size(); ++i)
            tone[i] = 0.5f * std::sin(2 * M_PI * 1000 * i / rate);
        const QVector<qreal> bands = Spectrum::analyze(tone, rate);
        QCOMPARE(bands.size(), Spectrum::Bands);

        const int loudest = int(std::max_element(bands.begin(), bands.end()) - bands.begin());
        QVERIFY(bands[loudest] > 0.9);
        // Bands are log-spaced from 45 Hz to 15 kHz.
        const int expected = int(Spectrum::Bands * std::log(1000.0 / 45) / std::log(15000.0 / 45));
        QVERIFY2(qAbs(loudest - expected) <= 1, qPrintable(QString::number(loudest)));
        QCOMPARE(bands.first(), 0.0);
        QCOMPARE(bands.last(), 0.0);
    }

    void spectrumIsFlatInSilence()
    {
        const QVector<qreal> bands = Spectrum::analyze(QVector<float>(Spectrum::WindowSize, 0.0f), 48000);
        for (qreal band : bands)
            QCOMPARE(band, 0.0);
    }

    void spectrumSettlesWhenPaused()
    {
        Spectrum spectrum;
        QVector<float> noise(Spectrum::WindowSize * 2);
        for (int i = 0; i < noise.size(); ++i)
            noise[i] = (i * 7919 % 2003) / 1001.5f - 1;
        spectrum.setPlaying(true);
        spectrum.push(noise.constData(), noise.size(), 48000);
        const auto peak = [&] {
            const QList<qreal> levels = spectrum.levels();
            return *std::max_element(levels.begin(), levels.end());
        };
        QTRY_VERIFY(peak() > 0.1);

        spectrum.setPlaying(false);
        QTRY_COMPARE_WITH_TIMEOUT(peak(), 0.0, 5000);
    }

    void waveformFollowsTheTracksLoudness()
    {
        // A quiet first half, a loud second half, and silence at the very end.
        QVector<float> loudness;
        for (int i = 0; i < 100; ++i)
            loudness.append(i < 50 ? 0.05f : 0.5f);
        loudness.append(0.0f);
        const QList<qreal> levels = Waveform::summarize(loudness, 20);
        QCOMPARE(levels.size(), 20);
        QCOMPARE(*std::max_element(levels.begin(), levels.end()), 1.0);
        // The track's own quiet is the bottom of the scale, its loud the top.
        QCOMPARE(levels.first(), 0.0);
        QCOMPARE(levels[15], 1.0);
    }

    void waveformStretchesShortTracks()
    {
        const QList<qreal> levels = Waveform::summarize({0.1f, 0.2f, 0.4f}, 9);
        QCOMPARE(levels.size(), 9);
        QVERIFY(levels[0] < levels[4] && levels[4] < levels[8]);
        QCOMPARE(levels[8], 1.0);
        QVERIFY(Waveform::summarize({}, 9).isEmpty());
        // Steady loudness is a steady ring, not noise blown up to full range.
        const QList<qreal> flat = Waveform::summarize({0.30f, 0.31f, 0.30f, 0.29f}, 4);
        for (qreal level : flat)
            QVERIFY(level > 0.8);
    }

    void waveformIsEmptyWithoutFfmpeg()
    {
        QTemporaryDir dir;
        touch(dir.filePath("a.mp3"));
        Waveform waveform(dir.filePath("cache"), kNoTool);
        waveform.request(QUrl::fromLocalFile(dir.filePath("a.mp3")));
        QTest::qWait(200);
        QVERIFY(waveform.levels().isEmpty());
        QVERIFY(!QFileInfo::exists(dir.filePath("cache/waves")));
    }

    void beatPositionCountsFromTheOne()
    {
        Rhythm rhythm;
        for (int k = 0; k < 16; ++k)
            rhythm.beats.append(1000 + k * 500);   // 120 BPM from 1 s
        rhythm.bpm = 120;
        rhythm.downbeat = 1;                        // bars start at 1.5 s, 3.5 s, ...
        QCOMPARE(Spectrum::beatPositionAt(rhythm, 1500), 0.0);
        QCOMPARE(Spectrum::beatPositionAt(rhythm, 2000), 1.0);
        QCOMPARE(Spectrum::beatPositionAt(rhythm, 2750), 2.5);
        QCOMPARE(Spectrum::beatPositionAt(rhythm, 3500), 4.0);
        // Before the first beat and after the last, it keeps counting.
        QCOMPARE(Spectrum::beatPositionAt(rhythm, 500), -2.0);
        QCOMPARE(Spectrum::beatPositionAt(rhythm, 9500), 16.0);
        QCOMPARE(Spectrum::beatPositionAt(Rhythm(), 2000), 0.0);
    }

    void beatsAreSuddenRisesInTheLowEnd()
    {
        BeatDetector detector;
        QVector<qreal> bands(Spectrum::Bands, 0.3);
        qint64 ms = 0;
        int beats = 0;
        // Steady music with a little wobble: no beats.
        for (int frame = 0; frame < 120; ++frame, ms += 16) {
            for (int i = 0; i < bands.size(); ++i)
                bands[i] = 0.3 + 0.02 * ((frame * 7 + i * 3) % 5) / 4.0;
            beats += detector.feed(bands, ms) > 0;
        }
        QCOMPARE(beats, 0);

        // A kick every half second: the low end jumps, then falls back.
        for (int frame = 0; frame < 300; ++frame, ms += 16) {
            const bool kick = frame % 31 == 0;
            for (int i = 0; i < bands.size(); ++i)
                bands[i] = (kick && i < 12 ? 0.9 : 0.3) + 0.02 * ((frame * 7 + i * 3) % 5) / 4.0;
            const qreal strength = detector.feed(bands, ms);
            if (strength > 0) {
                QVERIFY2(kick, qPrintable(QString("beat without a kick at frame %1").arg(frame)));
                QVERIFY(strength >= 0.7 && strength <= 1);
                ++beats;
            }
        }
        QCOMPARE(beats, 10);
    }

    void beatsAreNeverCloserThanTheRefractoryTime()
    {
        BeatDetector detector;
        QVector<qreal> bands(Spectrum::Bands, 0.2);
        for (int frame = 0; frame < 60; ++frame)
            detector.feed(bands, frame * 16);
        // Hits every 4 frames (64 ms) only count every 200 ms.
        int beats = 0;
        for (int frame = 60; frame < 60 + 125; ++frame) {
            bands.fill(frame % 4 == 0 ? 0.9 : 0.2);
            beats += detector.feed(bands, frame * 16) > 0;
        }
        QVERIFY2(beats >= 7 && beats <= 10, qPrintable(QString::number(beats)));
    }

    void rhythmFindsTheBeatsAndTheOne()
    {
        // 120 BPM from 0.31 s: a snare-ish click on every beat, and a kick on
        // every fourth from the third, which makes that one the downbeat.
        QVector<qreal> truth;
        for (qreal t = 0.31; t < 60; t += 0.5)
            truth.append(t);
        const QVector<float> audio = drums(truth, 2, 60);
        const Rhythm rhythm = Rhythm::track(Rhythm::onsets(audio, Rate));
        QVERIFY(rhythm.isValid());
        QVERIFY2(qAbs(rhythm.bpm - 120) < 1.5, qPrintable(QString::number(rhythm.bpm)));
        QVERIFY2(matched(rhythm.beats, truth) > 0.95, qPrintable(QString::number(matched(rhythm.beats, truth))));
        // The detected beat that's a kick is a downbeat.
        const qreal one = rhythm.beats[rhythm.downbeat] / 1000;
        const int nearest = int(std::lround((one - 0.31) / 0.5));
        QCOMPARE(nearest % 4, 2);
    }

    void rhythmFollowsATempoThatDrifts()
    {
        // From 120 to 126 BPM over two minutes: a single fixed tempo would be
        // beats off by the end.
        QVector<qreal> truth;
        for (qreal t = 0.2; t < 120;)  {
            truth.append(t);
            t += 60 / (120 + 6 * t / 120);
        }
        const QVector<float> audio = drums(truth, 0, 120);
        const Rhythm rhythm = Rhythm::track(Rhythm::onsets(audio, Rate));
        QVERIFY(rhythm.isValid());
        QVERIFY2(matched(rhythm.beats, truth) > 0.95, qPrintable(QString::number(matched(rhythm.beats, truth))));
    }

    void rhythmIsNoneWithoutASteadyBeat()
    {
        QVector<float> noise(Rate * 60);
        quint32 seed = 1;
        for (float &sample : noise) {
            seed = seed * 1664525u + 1013904223u;
            sample = ((seed >> 8) / 16777216.0f - 0.5f) * 0.3f;
        }
        QVERIFY(!Rhythm::track(Rhythm::onsets(noise, Rate)).isValid());
        QVERIFY(!Rhythm::track(Rhythm::onsets(QVector<float>(Rate * 2, 0.0f), Rate)).isValid());
    }

    void tempoReadsTheBeatLength()
    {
        QVector<float> onsets(100 * 30, 0.0f);
        for (qreal frame = 5; frame < onsets.size(); frame += 46.875)   // 128 BPM
            onsets[qRound(frame)] = 1;
        QVERIFY2(qAbs(Rhythm::tempo(onsets) - 46.875) < 0.3, qPrintable(QString::number(Rhythm::tempo(onsets))));
    }

    void pulseHitsHardestOnTheOne()
    {
        Rhythm rhythm;
        for (int k = 0; k < 16; ++k)
            rhythm.beats.append(100 + k * 500);
        rhythm.bpm = 120;
        rhythm.downbeat = 1;       // bars start at 600 ms, 2600 ms, ...
        QCOMPARE(Spectrum::pulseAt(rhythm, 600), 1.0);
        QCOMPARE(Spectrum::pulseAt(rhythm, 2600), 1.0);
        QCOMPARE(Spectrum::pulseAt(rhythm, 1100), 0.6);
        QCOMPARE(Spectrum::pulseAt(rhythm, 100), 0.6);
        QVERIFY(Spectrum::pulseAt(rhythm, 600 + 250) < 0.1);
        // Before the first beat, and without any, nothing.
        QCOMPARE(Spectrum::pulseAt(rhythm, 50), 0.0);
        QCOMPARE(Spectrum::pulseAt(Rhythm(), 600), 0.0);
        // Beats needn't be evenly spaced: halfway is halfway (a downbeat here).
        rhythm.beats[5] = 2700;   // 2600 → 2700 → 3100
        QCOMPARE(Spectrum::pulseAt(rhythm, 2900), std::exp(-3.0));
    }

private:
    static constexpr int Rate = 8000;

    // A click on every beat time (seconds), with a low kick on every fourth
    // from kickFrom, over a soft hum.
    static QVector<float> drums(const QVector<qreal> &beats, int kickFrom, int seconds)
    {
        QVector<float> audio(Rate * seconds);
        for (int i = 0; i < audio.size(); ++i)
            audio[i] = 0.02f * std::sin(2 * M_PI * 220 * i / Rate);
        quint32 seed = 7;
        for (int k = 0; k < beats.size(); ++k) {
            const int start = int(beats[k] * Rate);
            const bool kick = k % 4 == kickFrom;
            for (int i = 0; i < Rate / 8 && start + i < audio.size(); ++i) {
                seed = seed * 1664525u + 1013904223u;
                const float noise = (seed >> 8) / 16777216.0f - 0.5f;
                float sample = 0.4f * noise * std::exp(-i * 40.0f / Rate);
                if (kick)
                    sample += 0.8f * std::sin(2 * M_PI * 60 * i / Rate) * std::exp(-i * 12.0f / Rate);
                audio[start + i] += sample;
            }
        }
        return audio;
    }

    // The share of true beats (seconds) a detected beat (ms) lands within 40 ms of.
    static qreal matched(const QVector<qreal> &detected, const QVector<qreal> &truth)
    {
        int hits = 0;
        for (const qreal t : truth) {
            for (const qreal ms : detected) {
                if (qAbs(ms - t * 1000) <= 40) {
                    ++hits;
                    break;
                }
            }
        }
        return qreal(hits) / truth.size();
    }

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

QTEST_MAIN(H3ndXTests)
#include "h3ndx_tests.moc"
