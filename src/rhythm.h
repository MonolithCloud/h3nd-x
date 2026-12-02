#pragma once

#include <QVector>
#include <QtGlobal>

// A track's beats: when each one falls, and which of them start a bar of
// four. Tracked through the whole song, so a tempo that wanders a little
// (live drums, generated music) is followed rather than drifted away from.
struct Rhythm {
    QVector<qreal> beats;   // milliseconds into the track, in order
    int downbeat = 0;       // which of beats 0..3 is the first "one"
    qreal bpm = 0;          // the typical tempo, for showing; 0 for none

    bool isValid() const { return beats.size() >= 8; }

    // How strongly each frame of audio starts something new, a hundred
    // frames a second: the full range, and the low end alone (kicks).
    struct Onsets {
        QVector<float> all;
        QVector<float> low;
    };
    static constexpr int FramesPerSecond = 100;
    static Onsets onsets(const QVector<float> &samples, int sampleRate);

    // The beats in those onsets; none when the track has no steady beat.
    static Rhythm track(const Onsets &onsets);

    // The typical beat length in frames, from how the onsets repeat, and
    // how clearly they repeat at it; exposed for tests.
    static qreal tempo(const QVector<float> &onsets, qreal *periodicity = nullptr);
};
