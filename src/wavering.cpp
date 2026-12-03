#include "wavering.h"

#include <QSGGeometryNode>
#include <QSGVertexColorMaterial>
#include <QQuickWindow>
#include <cmath>

namespace {
qreal thicknessFor(qreal radius) {
    return qBound(2.0, radius * 0.035, 3.5);
}

QColor mix(const QColor &from, const QColor &to, qreal amount) {
    amount = qBound(0.0, amount, 1.0);
    return QColor::fromRgbF(from.redF() + (to.redF() - from.redF()) * amount,
                            from.greenF() + (to.greenF() - from.greenF()) * amount,
                            from.blueF() + (to.blueF() - from.blueF()) * amount,
                            from.alphaF() + (to.alphaF() - from.alphaF()) * amount);
}

// The track's own shape fills the reach; the burst shoots out past it.
constexpr qreal BurstShare = 0.6;
// How far a full beat pushes the bars past their reach.
constexpr qreal MaxBody = 1.25;
// Ticks fade toward their outer ends: solid at the ring, this much at the tip.
constexpr qreal TipAlpha = 0.7;

QColor faded(QColor color) {
    color.setAlphaF(color.alphaF() * TipAlpha);
    return color;
}

// How much the oldest played tick has faded (by opacity, keeping its colour).
constexpr qreal AgedFade = 0.3;
}

WaveRing::WaveRing(QQuickItem *parent) : QQuickItem(parent) {
    setFlag(ItemHasContents);
}

void WaveRing::setLevels(const QList<qreal> &levels) {
    if (levels == m_levels)
        return;
    m_levels = levels;
    emit levelsChanged();
    update();
}

void WaveRing::setProgress(qreal progress) {
    progress = qBound(0.0, progress, 1.0);
    if (qFuzzyCompare(progress + 1, m_progress + 1))
        return;
    m_progress = progress;
    emit progressChanged();
    update();
}

void WaveRing::setColor(const QColor &color) {
    if (color == m_color)
        return;
    m_color = color;
    emit colorChanged();
    update();
}

void WaveRing::setDimColor(const QColor &color) {
    if (color == m_dimColor)
        return;
    m_dimColor = color;
    emit colorChanged();
    update();
}

void WaveRing::setAccent(const QColor &color) {
    if (color == m_accent)
        return;
    m_accent = color;
    emit colorChanged();
    update();
}

void WaveRing::setLive(const QList<qreal> &live) {
    m_live = live;
    emit liveChanged();
    update();
}

void WaveRing::setEnergy(qreal energy) {
    energy = qBound(0.0, energy, 1.0);
    if (qFuzzyCompare(energy + 1, m_energy + 1))
        return;
    m_energy = energy;
    emit liveChanged();
    update();
}

void WaveRing::setRadius(qreal radius) {
    if (qFuzzyCompare(radius, m_radius))
        return;
    m_radius = radius;
    emit shapeChanged();
    update();
}

void WaveRing::setReach(qreal reach) {
    if (qFuzzyCompare(reach, m_reach))
        return;
    m_reach = reach;
    emit shapeChanged();
    update();
}

qreal WaveRing::thickness() const {
    return m_lineWidth > 0 ? m_lineWidth : thicknessFor(m_radius);
}

void WaveRing::setLineWidth(qreal width) {
    if (qFuzzyCompare(width + 1, m_lineWidth + 1))
        return;
    m_lineWidth = width;
    emit shapeChanged();
    update();
}

namespace {
template <typename T>
bool assign(T &member, T value) {
    if (qFuzzyCompare(qreal(member) + 1, qreal(value) + 1))
        return false;
    member = value;
    return true;
}
}

void WaveRing::setPrism(qreal prism) {
    if (assign(m_prism, prism)) { emit colorChanged(); update(); }
}

void WaveRing::setHueSpan(qreal span) {
    if (assign(m_hueSpan, span)) { emit colorChanged(); update(); }
}

void WaveRing::setHueOffset(qreal offset) {
    if (assign(m_hueOffset, offset)) { emit colorChanged(); update(); }
}

void WaveRing::setTipHue(qreal hue) {
    if (assign(m_tipHue, hue)) { emit colorChanged(); update(); }
}

void WaveRing::setPatches(int patches) {
    patches = qMax(0, patches);
    if (patches == m_patches)
        return;
    m_patches = patches;
    emit colorChanged();
    update();
}

QColor WaveRing::prismatic(const QColor &color, qreal along, qreal extraHue) const {
    if (m_prism <= 0)
        return color;
    // In patches, colour only swells in where a sine round the ring peaks,
    // sharpened so most of the ring stays its own colour.
    qreal strength = m_prism;
    if (m_patches > 0) {
        const qreal wave = std::sin(2 * M_PI * (m_patches * along + m_hueOffset));
        strength *= std::pow(qMax(0.0, wave), 4);
        if (strength <= 0.001)
            return color;
    }
    // The wheel starts at the accent, so the colours grow out of the theme.
    const qreal base = qMax(0.0, m_accent.hsvHueF());
    const qreal hue = std::fmod(base + m_hueOffset + m_hueSpan * along + extraHue + 16, 1.0);
    QColor vivid = QColor::fromHsvF(hue, 0.72, 1.0);
    vivid.setAlphaF(color.alphaF());
    return mix(color, vivid, strength);
}

void WaveRing::setHorizontal(bool horizontal) {
    if (horizontal == m_horizontal)
        return;
    m_horizontal = horizontal;
    emit horizontalChanged();
    update();
}

void WaveRing::setGap(qreal gap) {
    if (assign(m_gap, qMax(0.0, gap))) { emit shapeChanged(); update(); }
}

void WaveRing::setShift(qreal shift) {
    if (assign(m_shift, shift)) { emit shapeChanged(); update(); }
}

qreal WaveRing::lineMargin() const {
    return thickness();
}

qreal WaveRing::lineLength() const {
    return qMax(0.0, width() - 2 * lineMargin() - m_gap);
}

qreal WaveRing::lineX(qreal along) const {
    return lineMargin() + along * lineLength() + (m_gap > 0 && along >= 0.5 ? m_gap : 0);
}

qreal WaveRing::alongAt(qreal x, qreal y, bool anywhere) const {
    qreal along = 0;
    if (m_horizontal) {
        if (!anywhere && std::abs(y - height() / 2) > m_radius + m_reach + 16)
            return -1;
        const qreal length = lineLength();
        if (length <= 0)
            return -1;
        qreal at = x - lineMargin();
        if (!anywhere && (at < -8 || at > length + m_gap + 8))
            return -1;
        if (m_gap > 0 && at >= length / 2) {
            if (at < length / 2 + m_gap) {
                // In the middle, where the button is.
                if (!anywhere)
                    return -1;
                at = at < length / 2 + m_gap / 2 ? length / 2 : length / 2 + m_gap;
            }
            at -= m_gap;
        }
        along = qBound(0.0, at / length, 1.0);
    } else {
        const qreal dx = x - width() / 2, dy = y - height() / 2;
        const qreal distance = std::hypot(dx, dy);
        if (!anywhere && (distance < m_radius - 10 || distance > m_radius + m_reach + 16))
            return -1;
        // Clockwise from the top.
        const qreal angle = std::atan2(dx, -dy);
        along = (angle < 0 ? angle + 2 * M_PI : angle) / (2 * M_PI);
    }
    // Wrapped only when the shift moves it past an end, so the far end of
    // a line stays the end of the track rather than its start.
    along -= m_shift;
    return along < 0 || along > 1 ? along - std::floor(along) : along;
}

void WaveRing::setMirror(bool mirror) {
    if (mirror == m_mirror)
        return;
    m_mirror = mirror;
    emit levelsChanged();
    update();
}

void WaveRing::setPhrase(bool phrase) {
    if (phrase == m_phrase)
        return;
    m_phrase = phrase;
    emit levelsChanged();
    update();
}

void WaveRing::setBeats(qreal beats) {
    if (assign(m_beats, beats)) { emit levelsChanged(); update(); }
}

void WaveRing::setLoudness(qreal loudness) {
    if (assign(m_loudness, loudness)) { emit levelsChanged(); update(); }
}

qreal WaveRing::phraseLevel(int i, int count, qreal beats, qreal loudness) {
    if (count <= 0)
        return 0;
    // Steps run counterclockwise, so turning clockwise brings each one
    // round in order.
    const int step = (count - i) % count;
    const qreal rhythm = step % 16 == 0 ? 1 : step % 4 == 0 ? 0.55 : step % 2 == 0 ? 0.3 : 0.18;
    const qreal swell = 0.45 + 0.55 * loudness;
    const qreal angle = 2 * M_PI * i / count;
    const qreal wave = (0.5 + 0.5 * std::sin(3 * angle - beats * 0.6))
                     * (0.55 + 0.45 * std::sin(5 * angle + beats * 0.35));
    // The wave carries the shape; the rhythm only accents it.
    return qMin(1.0, 0.1 + 0.9 * wave * swell * (0.5 + 0.5 * rhythm));
}

void WaveRing::setTicks(int ticks) {
    if (ticks == m_ticks)
        return;
    m_ticks = ticks;
    emit shapeChanged();
    update();
}

int WaveRing::tickCount() const {
    if (m_ticks > 0)
        return m_ticks;
    // Evenly spaced dots, a little more than two widths apart.
    const qreal spacing = thickness() * 2.3;
    const qreal length = m_horizontal ? lineLength() : 2 * M_PI * m_radius;
    return qBound(48, int(length / spacing), 360);
}

QVector<WaveRing::Stroke> WaveRing::strokes() const {
    const QPointF centre(width() / 2, height() / 2);
    const qreal thickness = this->thickness();
    const int count = tickCount();
    if (count <= 0)
        return {};
    // Mirrored, the levels count twice: there and back.
    const qsizetype stored = m_levels.size();
    const qsizetype n = m_mirror ? 2 * stored : stored;
    const auto levelAt = [&](qsizetype j) { return m_levels[j < stored ? j : n - 1 - j]; };
    const qsizetype bands = m_live.size();

    // The bars punch out on every beat and settle back between them; the
    // ring itself stays put.
    const qreal radius = m_radius;
    const qreal breath = 0.8 + 0.5 * m_energy;
    // The playhead, in ticks, and how many ticks either side the burst spans.
    const qreal head = m_progress * count;
    const qreal span = qMax(6.0, count / 7.0);

    QVector<Stroke> strokes;
    strokes.reserve(count * (m_horizontal ? 4 : 2));
    for (int i = 0; i < count; ++i) {
        // The loudest moment in this tick's slice of the track.
        qreal level = 0;
        if (m_phrase) {
            level = phraseLevel(i, count, m_beats, m_loudness);
        } else if (n > 0) {
            const qsizetype first = i * n / count;
            const qsizetype last = qMax(first + 1, (i + 1) * n / count);
            for (qsizetype j = first; j < last && j < n; ++j)
                level = qMax(level, levelAt(j));
        }

        // Ticks from the playhead along the track, not round the ring: the
        // burst stops at the start and the end instead of spilling across.
        const qreal offset = i + 0.5 - head;
        const qreal distance = std::abs(offset);
        const qreal falloff = distance < span ? std::cos(distance / span * M_PI / 2) : 0;
        qreal heard = 0;
        if (falloff > 0 && bands > 0) {
            // Bass at the playhead, highs toward the edges of the burst.
            const qreal band = distance / span * (bands - 1);
            const qsizetype lower = qMin(qsizetype(band), bands - 1);
            const qsizetype upper = qMin(lower + 1, bands - 1);
            heard = m_live[lower] + (m_live[upper] - m_live[lower]) * (band - lower);
        }

        // How much of this tick has played, so the playhead glides through a
        // tick instead of jumping from one to the next.
        const qreal fill = qBound(0.0, head - i, 1.0);
        QColor color = m_dimColor;
        if (fill > 0) {
            // A comet's tail: accent at the playhead, fading back to color.
            const qreal tail = qMax(0.0, 1 + qMin(offset, 0.0) / (span * 1.8));
            // Accent at the playhead, then color, then fainter the longer ago
            // it played, down to 70% at the start of the track.
            const qreal ago = qMax(0.0, head - (i + 0.5)) / qMax(head, 1.0);
            QColor aged = m_color;
            aged.setAlphaF(aged.alphaF() * (1 - AgedFade * std::pow(ago, 1.2)));
            color = mix(m_dimColor, mix(aged, m_accent, std::pow(tail, 1.5)), fill);
        }

        const qreal along = (i + 0.5) / count;
        // Where the tick stands and which way it reaches: out from the
        // centre round a circle, or up and down from a point on the line.
        QPointF origin = centre;
        QPointF directions[2];
        int reaches = 1;
        if (m_horizontal) {
            const qreal moved = along + m_shift;
            origin = QPointF(lineX(moved - std::floor(moved)), centre.y());
            directions[0] = QPointF(0, -1);
            directions[1] = QPointF(0, 1);
            reaches = 2;
        } else {
            const qreal angle = -M_PI / 2 + 2 * M_PI * (along + m_shift);
            directions[0] = QPointF(std::cos(angle), std::sin(angle));
        }
        // A hair of length, so a silent tick is still a round dot.
        const qreal body = 0.01 + m_reach * qMin(MaxBody, level * breath);
        // Leaning toward the ring's hues, the tip a little further round the
        // wheel than the base, so each tick is a small gradient.
        const QColor base = prismatic(color, along), tip = faded(prismatic(color, along, m_tipHue));
        // What's heard right now shoots out past the track's shape.
        const qreal burst = m_reach * BurstShare * std::sqrt(heard) * falloff;
        QColor spark = m_accent;
        spark.setAlphaF(qMin(1.0, 0.35 + falloff));
        const qreal gap = thickness * 1.6;
        for (int r = 0; r < reaches; ++r) {
            const QPointF &direction = directions[r];
            strokes.append({origin + direction * radius, origin + direction * (radius + body), base, tip});
            if (burst > 0.5)
                strokes.append({origin + direction * (radius + body + gap),
                                origin + direction * (radius + body + gap + burst), spark, faded(spark)});
        }
    }
    return strokes;
}

namespace {
// Points around a stroke with round ends, half a stroke wide, starting at
// the far end; Segments per end.
constexpr int Segments = 5;
constexpr int Outline = 2 * (Segments + 1);

void outline(const QPointF &from, const QPointF &to, qreal halfWidth, QPointF *points) {
    QPointF along = to - from;
    const qreal length = std::hypot(along.x(), along.y());
    along = length > 1e-6 ? along / length : QPointF(1, 0);
    const QPointF across(-along.y(), along.x());
    for (int j = 0; j <= Segments; ++j) {
        const qreal angle = -M_PI / 2 + M_PI * j / Segments;
        points[j] = to + (along * std::cos(angle) + across * std::sin(angle)) * halfWidth;
        points[Segments + 1 + j] = from - (along * std::cos(angle) + across * std::sin(angle)) * halfWidth;
    }
}
}

QSGNode *WaveRing::updatePaintNode(QSGNode *old, UpdatePaintNodeData *) {
    auto *node = static_cast<QSGGeometryNode *>(old);
    if (!node) {
        node = new QSGGeometryNode;
        auto *geometry = new QSGGeometry(QSGGeometry::defaultAttributes_ColoredPoint2D(), 0, 0,
                                         QSGGeometry::UnsignedIntType);
        geometry->setDrawingMode(QSGGeometry::DrawTriangles);
        node->setGeometry(geometry);
        node->setFlag(QSGNode::OwnsGeometry);
        node->setMaterial(new QSGVertexColorMaterial);
        node->setFlag(QSGNode::OwnsMaterial);
    }

    const QVector<Stroke> all = strokes();
    // Each stroke is a solid core fanned from its middle, ringed by a fringe
    // one device pixel wide that fades out: antialiasing without a shader.
    const qreal pixel = 1 / (window() ? window()->effectiveDevicePixelRatio() : 1.0);
    const qreal half = thickness() / 2;
    constexpr int Vertices = 1 + 2 * Outline;
    constexpr int Indices = 3 * Outline + 6 * Outline;

    QSGGeometry *geometry = node->geometry();
    geometry->allocate(all.size() * Vertices, all.size() * Indices);
    auto *vertex = geometry->vertexDataAsColoredPoint2D();
    quint32 *index = geometry->indexDataAsUInt();
    QPointF inner[Outline], outer[Outline];
    quint32 base = 0;
    // Premultiplied, as the material wants.
    struct Rgba {
        uchar r, g, b, a;
    };
    const auto premultiply = [](const QColor &c) {
        const qreal alpha = c.alphaF();
        return Rgba{uchar(std::lround(c.redF() * alpha * 255)), uchar(std::lround(c.greenF() * alpha * 255)),
                    uchar(std::lround(c.blueF() * alpha * 255)), uchar(std::lround(alpha * 255))};
    };
    for (const Stroke &stroke : all) {
        // Solid where the stroke starts, fading toward its tip.
        const Rgba root = premultiply(stroke.color), tip = premultiply(stroke.tip);
        const Rgba middle{uchar((root.r + tip.r) / 2), uchar((root.g + tip.g) / 2),
                          uchar((root.b + tip.b) / 2), uchar((root.a + tip.a) / 2)};

        outline(stroke.from, stroke.to, qMax(0.1, half - pixel / 2), inner);
        outline(stroke.from, stroke.to, half + pixel / 2, outer);
        const QPointF centre = (stroke.from + stroke.to) / 2;
        vertex[0].set(centre.x(), centre.y(), middle.r, middle.g, middle.b, middle.a);
        for (int j = 0; j < Outline; ++j) {
            // The first half of the outline goes round the tip.
            const Rgba &c = j <= Segments ? tip : root;
            vertex[1 + j].set(inner[j].x(), inner[j].y(), c.r, c.g, c.b, c.a);
            vertex[1 + Outline + j].set(outer[j].x(), outer[j].y(), 0, 0, 0, 0);
        }
        for (int j = 0; j < Outline; ++j) {
            const quint32 in = base + 1 + j, inNext = base + 1 + (j + 1) % Outline;
            const quint32 out = in + Outline, outNext = inNext + Outline;
            *index++ = base; *index++ = in; *index++ = inNext;
            *index++ = in; *index++ = out; *index++ = outNext;
            *index++ = in; *index++ = outNext; *index++ = inNext;
        }
        vertex += Vertices;
        base += Vertices;
    }
    node->markDirty(QSGNode::DirtyGeometry);
    return node;
}
