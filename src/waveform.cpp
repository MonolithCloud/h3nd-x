#include "waveform.h"

#include <QCryptographicHash>
#include <QDataStream>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QSaveFile>
#include <QThreadPool>
#include <algorithm>
#include <cmath>

namespace {
// Decoded small and mono: plenty to see how loud it is.
constexpr int SampleRate = 8000;
// Loudness for the shape is a tenth of a second at a time.
constexpr int Stretch = SampleRate / 10;
// A track's quiet-to-loud spread is stretched over the ring's full reach,
// but never less than this (a flat track stays flat), nor more.
constexpr qreal MinimumRangeDb = 6;
constexpr qreal MaximumRangeDb = 36;
// Bumped whenever the shape is computed differently, so old caches are redone.
constexpr char Version[] = "4";
}

Waveform::Waveform(const QString &cacheDirectory, const QString &ffmpeg, QObject *parent)
    : QObject(parent), m_cacheDirectory(cacheDirectory + "/waves"), m_ffmpeg(ffmpeg) {}

Waveform::~Waveform() {
    stop();
    // Anything still being worked out reports to this object, so it finishes first.
    m_pool.waitForDone();
}

void Waveform::request(const QUrl &url) {
    if (!url.isLocalFile()) {
        stop();
        m_key.clear();
        setLevels({});
        return;
    }
    const QFileInfo info(url.toLocalFile());
    const QString key = QString::fromLatin1(QCryptographicHash::hash(
        (Version + info.absoluteFilePath() + QString::number(info.lastModified().toMSecsSinceEpoch())).toUtf8(),
        QCryptographicHash::Sha1).toHex());
    if (key == m_key)
        return;
    stop();
    m_key = key;
    setLevels({});
    setRhythm({});

    QFile cached(m_cacheDirectory + "/" + key);
    if (cached.open(QIODevice::ReadOnly)) {
        QDataStream in(&cached);
        QByteArray bytes;
        Rhythm rhythm;
        qint32 downbeat = 0;
        in >> bytes >> rhythm.beats >> downbeat >> rhythm.bpm;
        if (in.status() == QDataStream::Ok) {
            rhythm.downbeat = downbeat;
            QList<qreal> levels;
            levels.reserve(bytes.size());
            for (const char byte : bytes)
                levels.append(quint8(byte) / 255.0);
            setLevels(levels);
            setRhythm(rhythm);
            return;
        }
    }
    if (m_ffmpeg.isEmpty() || !info.exists())
        return;

    m_pending.clear();
    m_samples.clear();
    auto *process = new QProcess(this);
    m_process = process;
    connect(process, &QProcess::readyReadStandardOutput, this, &Waveform::read);
    connect(process, &QProcess::finished, this, [=, this](int code, QProcess::ExitStatus status) {
        process->deleteLater();
        if (process != m_process)
            return;
        read();
        m_process = nullptr;
        if (code != 0 || status != QProcess::NormalExit || m_samples.isEmpty())
            return;

        // Worked out away from the window, so the ring doesn't stall on a
        // long track, then handed back if it's still the current one.
        const QString path = m_cacheDirectory + "/" + key;
        m_pool.start([this, key, path, samples = std::move(m_samples)] {
            const std::pair<QList<qreal>, Rhythm> result = analyze(samples);
            const QList<qreal> levels = result.first;
            const Rhythm rhythm = result.second;
            save(path, levels, rhythm);
            QMetaObject::invokeMethod(this, [this, key, levels, rhythm] {
                if (key != m_key)
                    return;
                setLevels(levels);
                setRhythm(rhythm);
            }, Qt::QueuedConnection);
        });
    });
    connect(process, &QProcess::errorOccurred, this, [=](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart)
            process->deleteLater();
    });
    process->start(m_ffmpeg, {"-nostdin", "-v", "error", "-i", info.absoluteFilePath(),
                              "-map", "0:a:0", "-ac", "1", "-ar", QString::number(SampleRate),
                              "-f", "f32le", "-"});
}

std::pair<QList<qreal>, Rhythm> Waveform::analyze(const QVector<float> &samples) {
    // The shape: loudness a tenth of a second at a time.
    QVector<float> loudness;
    for (qsizetype i = 0; i < samples.size(); i += Stretch) {
        const qsizetype end = qMin(i + Stretch, samples.size());
        double sum = 0;
        for (qsizetype j = i; j < end; ++j)
            sum += double(samples[j]) * samples[j];
        loudness.append(float(std::sqrt(sum / (end - i))));
    }
    return {summarize(loudness, Resolution), Rhythm::track(Rhythm::onsets(samples, SampleRate))};
}

void Waveform::save(const QString &path, const QList<qreal> &levels, const Rhythm &rhythm) {
    QByteArray bytes;
    bytes.reserve(levels.size());
    for (const qreal level : levels)
        bytes.append(char(quint8(std::lround(level * 255))));
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return;
    QSaveFile file(path);
    if (file.open(QIODevice::WriteOnly)) {
        QDataStream out(&file);
        out << bytes << rhythm.beats << qint32(rhythm.downbeat) << rhythm.bpm;
        file.commit();
    }
}

void Waveform::read() {
    if (!m_process)
        return;
    m_pending.append(m_process->readAllStandardOutput());
    const qsizetype count = m_pending.size() / qsizetype(sizeof(float));
    const auto *data = reinterpret_cast<const float *>(m_pending.constData());
    m_samples.append(QVector<float>(data, data + count));
    m_pending.remove(0, count * sizeof(float));
}

void Waveform::stop() {
    if (!m_process)
        return;
    QProcess *process = m_process;
    m_process = nullptr;
    process->disconnect(this);
    process->kill();
    process->waitForFinished(1000);
    process->deleteLater();
}

qreal Waveform::levelAt(qreal fraction) const {
    if (m_levels.isEmpty())
        return 0;
    const qsizetype i = qBound<qsizetype>(0, qsizetype(fraction * m_levels.size()), m_levels.size() - 1);
    return m_levels[i];
}

void Waveform::setRhythm(const Rhythm &rhythm) {
    if (rhythm.beats == m_rhythm.beats && rhythm.downbeat == m_rhythm.downbeat)
        return;
    m_rhythm = rhythm;
    emit rhythmChanged();
}

void Waveform::setLevels(const QList<qreal> &levels) {
    if (levels == m_levels)
        return;
    m_levels = levels;
    emit levelsChanged();
}

QList<qreal> Waveform::summarize(const QVector<float> &loudness, int buckets) {
    QList<qreal> levels;
    const qsizetype n = loudness.size();
    if (n == 0 || buckets <= 0)
        return levels;

    // Halfway between the average and the loudest moment of each stretch,
    // so hits stand out from the passages around them.
    QVector<qreal> values(buckets, 0.0);
    for (int bucket = 0; bucket < buckets; ++bucket) {
        const qsizetype first = bucket * n / buckets;
        const qsizetype last = qMax(first + 1, (bucket + 1) * n / buckets);
        qreal sum = 0, peak = 0;
        for (qsizetype i = first; i < last; ++i) {
            const qreal value = loudness[qMin(i, n - 1)];
            sum += value;
            peak = qMax(peak, value);
        }
        values[bucket] = (sum / (last - first) + peak) / 2;
    }

    // Spread between this track's own quiet and loud, in decibels, so a
    // loud master still shows its shape and a quiet one isn't all dots.
    QVector<qreal> decibels;
    for (const qreal value : values) {
        if (value > 0)
            decibels.append(20 * std::log10(value));
    }
    if (decibels.isEmpty())
        return QList<qreal>(buckets, 0.0);
    std::sort(decibels.begin(), decibels.end());
    const qreal loudest = decibels.last();
    const qreal quiet = decibels[decibels.size() * 5 / 100];
    const qreal range = qBound(MinimumRangeDb, loudest - quiet, MaximumRangeDb);

    levels.reserve(buckets);
    for (const qreal value : values) {
        if (value <= 0) {
            levels.append(0.0);
            continue;
        }
        const qreal level = qBound(0.0, 1 + (20 * std::log10(value) - loudest) / range, 1.0);
        // Curved, so the loudest parts clearly outreach the merely loud ones.
        levels.append(std::pow(level, 1.6));
    }
    return levels;
}
