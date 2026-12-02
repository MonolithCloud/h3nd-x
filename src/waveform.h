#pragma once

#include <QList>
#include <QObject>
#include <QPointer>
#include <QThreadPool>
#include <QUrl>
#include <QVector>
#include <utility>

#include "rhythm.h"

class QProcess;

// The shape of a whole track: how loud it is from start to end, in
// Resolution steps between 0 and 1, and its beat grid. Read once with
// ffmpeg, then cached.
class Waveform : public QObject {
    Q_OBJECT
    Q_PROPERTY(QList<qreal> levels READ levels NOTIFY levelsChanged)
    // Beats per minute, 0 while unknown or for a track without a steady beat.
    Q_PROPERTY(qreal bpm READ bpm NOTIFY rhythmChanged)

public:
    static constexpr int Resolution = 360;

    Waveform(const QString &cacheDirectory, const QString &ffmpeg, QObject *parent = nullptr);
    ~Waveform() override;

    QList<qreal> levels() const { return m_levels; }
    Rhythm rhythm() const { return m_rhythm; }
    qreal bpm() const { return m_rhythm.bpm; }

    // How loud the track is at a point, 0 to 1 of the way through.
    Q_INVOKABLE qreal levelAt(qreal fraction) const;

    // Shows the shape of this file, or nothing for anything that isn't one.
    void request(const QUrl &url);

    // Loudness, one value per stretch of audio, squeezed into buckets and
    // scaled so the loudest is 1; exposed for tests.
    static QList<qreal> summarize(const QVector<float> &loudness, int buckets);

signals:
    void levelsChanged();
    void rhythmChanged();

private:
    void setLevels(const QList<qreal> &levels);
    void setRhythm(const Rhythm &rhythm);
    void stop();
    void read();
    // Run on a worker thread: the shape and beats of the decoded track, and
    // writing them to the cache.
    static std::pair<QList<qreal>, Rhythm> analyze(const QVector<float> &samples);
    static void save(const QString &path, const QList<qreal> &levels, const Rhythm &rhythm);

    QString m_cacheDirectory;
    QString m_ffmpeg;
    QString m_key;
    QList<qreal> m_levels;
    Rhythm m_rhythm;

    QPointer<QProcess> m_process;
    QByteArray m_pending;
    // The decoded track, small and mono, until it's been looked at.
    QVector<float> m_samples;
    QThreadPool m_pool;
};
