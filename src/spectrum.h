#pragma once

#include <QElapsedTimer>
#include <QList>
#include <QObject>
#include <QTimer>
#include <QVector>
#include <complex>

#include "rhythm.h"

class QAudioBuffer;

// Spots beats: a sudden rise in the low and mid bands (kick, snare) that
// stands out from how the music has been moving for the last second.
class BeatDetector {
public:
    // The bands it listens to, from the bottom: up to about 400 Hz.
    static constexpr int Listened = 18;
    // Beats closer than this are one beat (that's 300 beats a minute).
    static constexpr qint64 Refractory = 200;

    // One frame of bands, at a time in milliseconds; returns how strong a
    // beat starts here, 0 for none and up to 1.
    qreal feed(const QVector<qreal> &bands, qint64 ms);
    void reset();

private:
    QVector<qreal> m_previous;
    QVector<qreal> m_history;
    qint64 m_lastBeat = -1000000;
};

// Listens to the audio as it plays and turns it into a handful of smoothed
// frequency bands, low to high, each between 0 and 1, for the wave ring.
class Spectrum : public QObject {
    Q_OBJECT
    Q_PROPERTY(QList<qreal> levels READ levels NOTIFY levelsChanged)
    // Jumps toward 1 on every beat and eases back to 0 between them: on the
    // track's beat grid when it has one (the first beat of a bar hardest),
    // otherwise on beats heard as they come.
    Q_PROPERTY(qreal beat READ beat NOTIFY levelsChanged)
    // Where playback is, in ms, smoothly between the player's own reports;
    // -1 until it has reported.
    Q_PROPERTY(qreal clock READ clock NOTIFY levelsChanged)
    // Where playback is in beats, counted from a first beat of a bar (so
    // every whole multiple of 4 is a "one"), from the track's beats; and
    // whether the track has any.
    Q_PROPERTY(qreal beatPosition READ beatPosition NOTIFY levelsChanged)
    Q_PROPERTY(bool hasRhythm READ hasRhythm NOTIFY levelsChanged)
    // Whether anything shows what it hears: off, it skips the audio and
    // stops ticking, and its levels and beat rest at 0.
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY activeChanged)

public:
    static constexpr int Bands = 48;
    static constexpr int WindowSize = 2048;

    explicit Spectrum(QObject *parent = nullptr);

    QList<qreal> levels() const { return m_levels; }
    qreal beat() const { return m_pulse; }
    qreal clock() const;
    qreal beatPosition() const { return beatPositionAt(m_rhythm, clock()); }
    bool hasRhythm() const { return m_rhythm.isValid(); }
    bool active() const { return m_active; }
    void setActive(bool active);
    // The window can't be seen (minimised, on another workspace): it rests
    // as if inactive, whatever active says.
    void setHidden(bool hidden);
    // Listening and ticking: active and not hidden.
    bool listening() const { return m_active && !m_hidden; }

    void push(const QAudioBuffer &buffer);
    // Mono samples in -1..1; exposed for tests.
    void push(const float *samples, int count, int sampleRate);
    void setPlaying(bool playing);
    // Drops what was heard, so a seek doesn't show the old spot.
    void reset();
    // The current track's beat grid (invalid for none), and where playback is.
    void setRhythm(const Rhythm &rhythm);
    void syncPosition(qint64 ms);
    // The pulse a beat grid gives at a moment in the track; exposed for tests.
    static qreal pulseAt(const Rhythm &rhythm, qreal ms);
    // A moment in beats, counted from a "one"; exposed for tests.
    static qreal beatPositionAt(const Rhythm &rhythm, qreal ms);

    // The bands of one window of mono samples, without smoothing.
    static QVector<qreal> analyze(const QVector<float> &window, int sampleRate);

signals:
    void levelsChanged();
    void activeChanged();
    // Started or stopped listening (active or hidden changed).
    void listeningChanged();

private:
    void tick();
    // Starts or stops listening as active and hidden change.
    void applyListening(bool was);

    QVector<float> m_samples;   // the most recent audio, oldest first
    qint64 m_arrived = 0;       // samples received so far
    qint64 m_latestStart = 0;   // index of the first sample of the latest buffer
    QElapsedTimer m_sinceLatest;
    int m_sampleRate = 48000;
    bool m_playing = false;
    bool m_fresh = false;

    QVector<qreal> m_target;
    BeatDetector m_beats;
    QElapsedTimer m_clock;
    qreal m_pulse = 0;
    Rhythm m_rhythm;
    qreal m_position = 0;
    QElapsedTimer m_sincePosition;
    QList<qreal> m_levels;
    QTimer m_timer;
    bool m_active = true;
    bool m_hidden = false;
};
