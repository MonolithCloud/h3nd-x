#include "spectrum.h"

#include "fft.h"

#include <QAudioBuffer>
#include <algorithm>
#include <cmath>
#include <algorithm>

namespace {
// Enough audio to line a window up with what's actually being heard, even
// when buffers arrive in large chunks.
constexpr int History = 1 << 15;
constexpr qreal LowestHz = 45;
constexpr qreal HighestHz = 15000;
// Quieter than Floor is flat; Ceiling and up is a full peak.
constexpr qreal FloorDb = -54;
constexpr qreal CeilingDb = -12;
}

Spectrum::Spectrum(QObject *parent)
    : QObject(parent), m_target(Bands, 0.0) {
    m_levels = QList<qreal>(Bands, 0.0);
    m_timer.setInterval(16);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &Spectrum::tick);
    m_clock.start();
}

void Spectrum::push(const QAudioBuffer &buffer) {
    // Nothing shows it: not even the mixing down.
    if (!listening())
        return;
    const QAudioFormat format = buffer.format();
    const int channels = format.channelCount();
    const int frames = buffer.frameCount();
    if (!buffer.isValid() || channels <= 0 || frames <= 0)
        return;

    // Mixed down to mono, whatever the decoder handed over.
    QVector<float> mono(frames);
    for (int frame = 0; frame < frames; ++frame) {
        float sum = 0;
        for (int channel = 0; channel < channels; ++channel) {
            const int i = frame * channels + channel;
            switch (format.sampleFormat()) {
            case QAudioFormat::Float: sum += buffer.constData<float>()[i]; break;
            case QAudioFormat::Int16: sum += buffer.constData<qint16>()[i] / 32768.0f; break;
            case QAudioFormat::Int32: sum += buffer.constData<qint32>()[i] / 2147483648.0f; break;
            case QAudioFormat::UInt8: sum += (buffer.constData<quint8>()[i] - 128) / 128.0f; break;
            default: return;
            }
        }
        mono[frame] = sum / channels;
    }
    push(mono.constData(), frames, format.sampleRate());
}

void Spectrum::push(const float *samples, int count, int sampleRate) {
    if (!listening())
        return;
    if (sampleRate > 0)
        m_sampleRate = sampleRate;
    m_latestStart = m_arrived;
    m_arrived += count;
    m_sinceLatest.start();
    const qsizetype old = m_samples.size();
    m_samples.resize(old + count);
    std::copy(samples, samples + count, m_samples.begin() + old);
    if (m_samples.size() > History)
        m_samples.remove(0, m_samples.size() - History);
    m_fresh = true;
    if (m_playing && !m_timer.isActive())
        m_timer.start();
}

void Spectrum::setPlaying(bool playing) {
    // The clock stands still while paused, and goes on from there.
    if (m_sincePosition.isValid()) {
        m_position = clock();
        m_sincePosition.start();
    }
    m_playing = playing;
    if (!playing)
        m_target.fill(0.0);
    // Keeps running while the ring relaxes; tick() stops it once it's flat.
    if (listening() && !m_timer.isActive())
        m_timer.start();
}

void Spectrum::setActive(bool active) {
    if (active == m_active)
        return;
    const bool was = listening();
    m_active = active;
    emit activeChanged();
    applyListening(was);
}

void Spectrum::setHidden(bool hidden) {
    if (hidden == m_hidden)
        return;
    const bool was = listening();
    m_hidden = hidden;
    applyListening(was);
}

void Spectrum::applyListening(bool was) {
    const bool now = listening();
    if (now == was)
        return;
    emit listeningChanged();
    if (now) {
        // What arrived before it stopped is long gone: start afresh.
        reset();
        if (m_playing)
            m_timer.start();
        return;
    }
    m_timer.stop();
    reset();
    m_pulse = 0;
    m_levels.fill(0.0);
    emit levelsChanged();
}

void Spectrum::reset() {
    m_samples.clear();
    m_arrived = m_latestStart = 0;
    m_fresh = false;
    m_target.fill(0.0);
    m_beats.reset();
}

void Spectrum::tick() {
    if (m_playing && m_fresh && m_samples.size() >= WindowSize) {
        // A buffer starts being heard about when it arrives, so the window
        // ends where playback should be by now.
        const qint64 played = m_latestStart + m_sinceLatest.elapsed() * m_sampleRate / 1000;
        const qint64 end = qBound<qint64>(m_arrived - m_samples.size() + WindowSize,
                                          played, m_arrived);
        const qsizetype start = m_samples.size() - (m_arrived - end) - WindowSize;
        m_target = analyze(m_samples.mid(start, WindowSize), m_sampleRate);
        const QVector<qreal> sharp = m_target;
        const qreal heard = m_beats.feed(sharp, m_clock.elapsed());
        // Beats as they come, for a track without a grid.
        if (!m_rhythm.isValid())
            m_pulse = qMax(m_pulse, heard);
        // A touch of each neighbour, so the ring reads as a shape, not noise.
        for (int i = 0; i < Bands; ++i)
            m_target[i] = 0.2 * sharp[qMax(0, i - 1)] + 0.6 * sharp[i] + 0.2 * sharp[qMin(Bands - 1, i + 1)];
        if (end >= m_arrived)
            m_fresh = false;
    }

    // Every beat lands at once, then eases off over about a quarter second.
    m_pulse *= 0.86;
    if (m_playing && m_rhythm.isValid()) {
        // On the grid, from where playback is by now.
        const qreal now = clock();
        m_pulse = qMax(m_pulse, pulseAt(m_rhythm, now));
    }
    if (m_pulse < 0.003)
        m_pulse = 0;

    bool settled = m_pulse == 0;
    for (int i = 0; i < Bands; ++i) {
        const qreal target = m_target[i];
        qreal &level = m_levels[i];
        // Quick to rise, slow to fall, so beats land and then breathe.
        level += (target - level) * (target > level ? 0.55 : 0.14);
        if (level < 0.002 && target == 0)
            level = 0;
        if (level != 0)
            settled = false;
    }
    emit levelsChanged();

    if (!m_playing && settled)
        m_timer.stop();
}

void Spectrum::setRhythm(const Rhythm &rhythm) {
    m_rhythm = rhythm;
}

qreal Spectrum::clock() const {
    if (!m_sincePosition.isValid())
        return -1;
    return m_position + (m_playing ? m_sincePosition.elapsed() : 0);
}

void Spectrum::syncPosition(qint64 ms) {
    // The player reports where it is in uneven steps; following each one
    // would make the pulse jitter, so the clock glides toward them instead,
    // and only jumps for a seek, a pause or a new track.
    const qreal predicted = m_sincePosition.isValid() ? clock() : ms;
    const qreal error = ms - predicted;
    m_position = std::abs(error) > 120 ? ms : predicted + error * 0.1;
    m_sincePosition.start();
}

qreal Spectrum::pulseAt(const Rhythm &rhythm, qreal ms) {
    const QVector<qreal> &beats = rhythm.beats;
    if (!rhythm.isValid() || ms < beats.first())
        return 0;
    // The beat just passed, and how far on toward the next.
    const qsizetype next = std::upper_bound(beats.begin(), beats.end(), ms) - beats.begin();
    const qsizetype index = next - 1;
    const qreal length = next < beats.size() ? beats[next] - beats[index] : 60000.0 / rhythm.bpm;
    const qreal phase = (ms - beats[index]) / length;
    // The one of each bar of four hits hardest, the other three softer.
    const qsizetype inBar = ((index - rhythm.downbeat) % 4 + 4) % 4;
    const qreal strength = inBar == 0 ? 1.0 : 0.6;
    // A hit, then a quick fall over the first part of the beat.
    return strength * std::exp(-phase * 6);
}

qreal Spectrum::beatPositionAt(const Rhythm &rhythm, qreal ms) {
    if (!rhythm.isValid())
        return 0;
    const QVector<qreal> &beats = rhythm.beats;
    const qreal typical = 60000.0 / rhythm.bpm;
    // Beats counted from the first, with the fraction toward the next one;
    // before the first and after the last, at the typical tempo.
    qreal beat;
    if (ms < beats.first()) {
        beat = (ms - beats.first()) / typical;
    } else {
        const qsizetype index = std::upper_bound(beats.begin(), beats.end(), ms) - beats.begin() - 1;
        const qreal length = index + 1 < beats.size() ? beats[index + 1] - beats[index] : typical;
        beat = index + (ms - beats[index]) / length;
    }
    return beat - rhythm.downbeat;
}

qreal BeatDetector::feed(const QVector<qreal> &bands, qint64 ms) {
    if (bands.size() < Listened)
        return 0;
    if (m_previous.size() != bands.size()) {
        m_previous = bands;
        return 0;
    }
    // How much the low end rose since the last frame, the lowest bands most.
    qreal flux = 0;
    for (int i = 0; i < Listened; ++i)
        flux += qMax(0.0, bands[i] - m_previous[i]) * (1.5 - qreal(i) / Listened);
    flux /= Listened;
    m_previous = bands;

    // Measured against about the last second.
    constexpr int Memory = 60;
    const qsizetype count = m_history.size();
    qreal mean = 0, spread = 0;
    for (const qreal past : m_history)
        mean += past;
    mean = count > 0 ? mean / count : 0;
    for (const qreal past : m_history)
        spread += (past - mean) * (past - mean);
    spread = count > 1 ? std::sqrt(spread / count) : 0;
    m_history.append(flux);
    if (m_history.size() > Memory)
        m_history.removeFirst();
    if (count < Memory / 4)
        return 0;

    const qreal threshold = mean + 1.6 * spread + 0.01;
    if (flux <= threshold || ms - m_lastBeat < Refractory)
        return 0;
    m_lastBeat = ms;
    // Just over the line is a small beat, well over it a full one.
    return qBound(0.7, 0.7 + 0.3 * (flux - threshold) / threshold, 1.0);
}

void BeatDetector::reset() {
    m_previous.clear();
    m_history.clear();
    m_lastBeat = -1000000;
}

QVector<qreal> Spectrum::analyze(const QVector<float> &window, int sampleRate) {
    const int n = window.size();
    QVector<qreal> bands(Bands, 0.0);
    if (n < 2 || (n & (n - 1)) != 0 || sampleRate <= 0)
        return bands;

    // Hann window, so a steady tone stays in its own band.
    QVector<std::complex<float>> data(n);
    float gain = 0;
    for (int i = 0; i < n; ++i) {
        const float w = 0.5f - 0.5f * std::cos(2 * float(M_PI) * i / (n - 1));
        data[i] = window[i] * w;
        gain += w;
    }
    fft(data);

    const qreal binHz = qreal(sampleRate) / n;
    const qreal top = qMin(HighestHz, sampleRate / 2.0);
    for (int band = 0; band < Bands; ++band) {
        const qreal lo = LowestHz * std::pow(top / LowestHz, qreal(band) / Bands);
        const qreal hi = LowestHz * std::pow(top / LowestHz, qreal(band + 1) / Bands);
        int first = int(std::floor(lo / binHz));
        int last = qMax(first, int(std::ceil(hi / binHz)) - 1);
        first = qBound(1, first, n / 2 - 1);
        last = qBound(first, last, n / 2 - 1);

        float peak = 0;
        for (int bin = first; bin <= last; ++bin)
            peak = qMax(peak, std::abs(data[bin]));
        // A full-scale sine reads 0 dB; highs get a gentle lift, since music
        // carries less energy up there than it sounds like.
        const qreal amplitude = 2.0 * peak / gain;
        const qreal centre = std::sqrt(lo * hi);
        const qreal db = 20 * std::log10(qMax(amplitude, 1e-9)) + 3 * std::log2(centre / 1000);
        // Curved, so the body of the mix stays short and the peaks stand out.
        bands[band] = std::pow(qBound(0.0, (db - FloorDb) / (CeilingDb - FloorDb), 1.0), 1.8);
    }
    return bands;
}
