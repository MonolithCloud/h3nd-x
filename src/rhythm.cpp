#include "rhythm.h"

#include <QVector>
#include <algorithm>
#include <cmath>
#include <complex>

#include "fft.h"

namespace {
constexpr qreal SlowestBpm = 60;
constexpr qreal FastestBpm = 200;
// Ambiguous beats (is it 70 or 140?) lean toward tempos near this, an
// octave either way being a lot less likely.
constexpr qreal TypicalBpm = 120;
// How hard the tracker holds to the tempo: high keeps beats evenly spaced,
// still letting it follow a song that speeds up or slows down a little.
constexpr qreal Tightness = 100;
// How much more the onsets must repeat at the beat length than at a typical
// one for the track to count as having a beat (noise is about 1, songs 4+).
constexpr qreal Periodicity = 2;
// The low end, for kicks: up to about here.
constexpr qreal LowHz = 200;

// The strongest onset within a frame of a beat, so a hair off still counts.
float near(const QVector<float> &onsets, qsizetype frame) {
    float best = 0;
    for (qsizetype i = frame - 1; i <= frame + 1; ++i) {
        if (i >= 0 && i < onsets.size())
            best = qMax(best, onsets[i]);
    }
    return best;
}

// Above its surroundings (half a second either way) and in units of its
// spread, so quiet and loud songs read alike.
void normalize(QVector<float> &onsets) {
    constexpr int Reach = 25;
    const qsizetype n = onsets.size();
    QVector<double> sums(n + 1, 0.0);
    for (qsizetype i = 0; i < n; ++i)
        sums[i + 1] = sums[i] + onsets[i];
    QVector<float> result(n);
    double square = 0;
    for (qsizetype i = 0; i < n; ++i) {
        const qsizetype from = qMax<qsizetype>(0, i - Reach), to = qMin(n, i + Reach + 1);
        const float mean = float((sums[to] - sums[from]) / (to - from));
        result[i] = qMax(0.0f, onsets[i] - mean);
        square += double(result[i]) * result[i];
    }
    const float spread = n > 0 ? float(std::sqrt(square / n)) : 0;
    if (spread > 0) {
        for (float &value : result)
            value /= spread;
    }
    onsets = result;
}
}

Rhythm::Onsets Rhythm::onsets(const QVector<float> &samples, int sampleRate) {
    Onsets result;
    if (sampleRate <= 0 || samples.isEmpty())
        return result;
    const int hop = sampleRate / FramesPerSecond;
    // About 64 ms of audio per look, centred on the frame's moment.
    int size = 1;
    while (size < sampleRate * 0.064)
        size <<= 1;
    const qsizetype frames = samples.size() / hop + 1;
    const int lowBins = qMax(1, int(LowHz * size / sampleRate));

    QVector<float> window(size);
    float gain = 0;
    for (int i = 0; i < size; ++i) {
        window[i] = 0.5f - 0.5f * std::cos(2 * float(M_PI) * i / (size - 1));
        gain += window[i];
    }

    result.all.resize(frames);
    result.low.resize(frames);
    QVector<std::complex<float>> data(size);
    QVector<float> previous(size / 2, 0.0f), current(size / 2);
    for (qsizetype frame = 0; frame < frames; ++frame) {
        const qsizetype start = frame * hop - size / 2;
        for (int i = 0; i < size; ++i) {
            const qsizetype at = start + i;
            data[i] = at >= 0 && at < samples.size() ? samples[at] * window[i] : 0.0f;
        }
        fft(data);
        // Sudden rises in each frequency, on a compressed (log) scale, so
        // a hi-hat over a loud pad still counts.
        float all = 0, low = 0;
        for (int bin = 1; bin < size / 2; ++bin) {
            current[bin] = std::log1p(1000 * 2 * std::abs(data[bin]) / gain);
            const float rise = qMax(0.0f, current[bin] - previous[bin]);
            all += rise;
            if (bin <= lowBins)
                low += rise;
        }
        result.all[frame] = frame > 0 ? all : 0;
        result.low[frame] = frame > 0 ? low : 0;
        std::swap(previous, current);
    }
    normalize(result.all);
    normalize(result.low);
    return result;
}

qreal Rhythm::tempo(const QVector<float> &onsets, qreal *periodicity) {
    const qsizetype n = onsets.size();
    const int shortest = int(std::floor(60.0 * FramesPerSecond / FastestBpm));
    const int longest = int(std::ceil(60.0 * FramesPerSecond / SlowestBpm));
    if (n < longest * 4)
        return 0;

    // How well the onsets line up with themselves a beat later, for every
    // possible beat length, weighted toward typical tempos.
    QVector<qreal> raw(longest + 2, 0.0), score(longest + 2, 0.0);
    for (int lag = shortest - 1; lag <= longest + 1; ++lag) {
        double sum = 0;
        for (qsizetype i = 0; i + lag < n; ++i)
            sum += double(onsets[i]) * onsets[i + lag];
        raw[lag] = sum / (n - lag);
        const qreal octaves = std::log2(60.0 * FramesPerSecond / lag / TypicalBpm);
        score[lag] = raw[lag] * std::exp(-0.5 * octaves * octaves);
    }
    int best = shortest;
    for (int lag = shortest; lag <= longest; ++lag) {
        if (score[lag] > score[best])
            best = lag;
    }
    if (score[best] <= 0)
        return 0;
    // Music with a beat repeats far more at its beat length than at a typical
    // one; noise repeats about equally at all of them.
    if (periodicity) {
        QVector<qreal> all(raw.begin() + shortest, raw.begin() + longest + 1);
        std::nth_element(all.begin(), all.begin() + all.size() / 2, all.end());
        const qreal median = all[all.size() / 2];
        *periodicity = median > 0 ? raw[best] / median : 0;
    }
    // Between frames, from the shape of the peak.
    const qreal before = score[best - 1], at = score[best], after = score[best + 1];
    const qreal curve = before - 2 * at + after;
    const qreal shift = curve < 0 ? qBound(-0.5, 0.5 * (before - after) / curve, 0.5) : 0;
    return best + shift;
}

Rhythm Rhythm::track(const Onsets &onsets) {
    Rhythm rhythm;
    const QVector<float> &strength = onsets.all;
    const qsizetype n = strength.size();
    qreal periodicity = 0;
    const qreal period = tempo(strength, &periodicity);
    if (period <= 0 || periodicity < Periodicity)
        return rhythm;

    // Each frame's own case for being a beat, softened over a few frames.
    const int reach = int(std::round(period));
    QVector<qreal> local(n, 0.0);
    for (qsizetype i = 0; i < n; ++i) {
        qreal sum = 0;
        for (int d = -reach; d <= reach; ++d) {
            const qsizetype j = i + d;
            if (j >= 0 && j < n)
                sum += strength[j] * std::exp(-0.5 * std::pow(d * 32.0 / period, 2));
        }
        local[i] = sum;
    }

    // The best chain of beats ending at each frame: its own score plus the
    // best earlier chain, minus how far the gap strays from one beat.
    QVector<qreal> total(n);
    QVector<qsizetype> previous(n, -1);
    const int nearest = int(std::round(period / 2)), farthest = int(std::round(2 * period));
    for (qsizetype i = 0; i < n; ++i) {
        qreal best = -1e300;
        for (qsizetype p = i - farthest; p <= i - nearest; ++p) {
            if (p < 0)
                continue;
            const qreal stray = std::log((i - p) / period);
            const qreal score = total[p] - Tightness * stray * stray;
            if (score > best) {
                best = score;
                previous[i] = p;
            }
        }
        total[i] = local[i] + (previous[i] >= 0 ? best : 0);
    }

    // The chain ends at the last strong peak, not in a fade-out.
    QVector<qreal> peaks;
    for (qsizetype i = 1; i + 1 < n; ++i) {
        if (total[i] > total[i - 1] && total[i] >= total[i + 1])
            peaks.append(total[i]);
    }
    if (peaks.isEmpty())
        return rhythm;
    std::nth_element(peaks.begin(), peaks.begin() + peaks.size() / 2, peaks.end());
    const qreal threshold = 0.5 * peaks[peaks.size() / 2];
    qsizetype last = -1;
    for (qsizetype i = n - 2; i > 0 && last < 0; --i) {
        if (total[i] > total[i - 1] && total[i] >= total[i + 1] && total[i] >= threshold)
            last = i;
    }
    if (last < 0)
        return rhythm;

    QVector<qsizetype> frames;
    for (qsizetype i = last; i >= 0; i = previous[i])
        frames.prepend(i);

    // No beats in a quiet intro or outro, where nothing is played.
    qreal square = 0;
    for (const qsizetype frame : frames)
        square += local[frame] * local[frame];
    const qreal floor = 0.5 * std::sqrt(square / frames.size());
    while (!frames.isEmpty() && local[frames.first()] < floor)
        frames.removeFirst();
    while (!frames.isEmpty() && local[frames.last()] < floor)
        frames.removeLast();
    if (frames.size() < 8)
        return rhythm;

    // The "one": of every fourth beat, the set the kick hits hardest.
    const QVector<float> &low = onsets.low.size() == n ? onsets.low : strength;
    qreal strongest = -1;
    for (int start = 0; start < 4; ++start) {
        qreal sum = 0;
        int count = 0;
        for (qsizetype k = start; k < frames.size(); k += 4, ++count)
            sum += near(low, frames[k]);
        if (count > 0 && sum / count > strongest) {
            strongest = sum / count;
            rhythm.downbeat = start;
        }
    }

    QVector<qreal> gaps;
    for (qsizetype k = 1; k < frames.size(); ++k)
        gaps.append(frames[k] - frames[k - 1]);
    std::nth_element(gaps.begin(), gaps.begin() + gaps.size() / 2, gaps.end());
    rhythm.bpm = 60.0 * FramesPerSecond / gaps[gaps.size() / 2];
    rhythm.beats.reserve(frames.size());
    for (const qsizetype frame : frames)
        rhythm.beats.append(frame * 1000.0 / FramesPerSecond);
    return rhythm;
}
