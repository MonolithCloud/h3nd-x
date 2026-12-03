#pragma once

#include <QColor>
#include <QList>
#include <QPointF>
#include <QVector>
#include <QQuickItem>

// A track's shape as a ring of ticks, clockwise from the top: each tick is a
// slice of the track and reaches out as far as that slice is loud. What has
// played is drawn in color, the rest in dimColor. No shape yet is all dots.
// The music playing right now bursts out around the playhead in accent (bass
// at the playhead, highs further out), trailing off behind it, and the whole
// bars punch out with energy (a beat).
class WaveRing : public QQuickItem {
    Q_OBJECT
    Q_PROPERTY(QList<qreal> levels READ levels WRITE setLevels NOTIFY levelsChanged)
    Q_PROPERTY(qreal progress READ progress WRITE setProgress NOTIFY progressChanged)
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(QColor dimColor READ dimColor WRITE setDimColor NOTIFY colorChanged)
    Q_PROPERTY(QColor accent READ accent WRITE setAccent NOTIFY colorChanged)
    // What's heard now: frequency bands low to high, and the beat, 0 to 1.
    Q_PROPERTY(QList<qreal> live READ live WRITE setLive NOTIFY liveChanged)
    Q_PROPERTY(qreal energy READ energy WRITE setEnergy NOTIFY liveChanged)
    // Where the ticks start, and how far they reach at the loudest.
    Q_PROPERTY(qreal radius READ radius WRITE setRadius NOTIFY shapeChanged)
    Q_PROPERTY(qreal reach READ reach WRITE setReach NOTIFY shapeChanged)
    // Colour: how far each tick leans toward a vivid hue (0 keeps the colours
    // as they are), how much of the hue wheel the ring spans from the accent
    // round, where the wheel is turned to now, and how much further along
    // the wheel each tick's tip is than its base.
    Q_PROPERTY(qreal prism READ prism WRITE setPrism NOTIFY colorChanged)
    Q_PROPERTY(qreal hueSpan READ hueSpan WRITE setHueSpan NOTIFY colorChanged)
    Q_PROPERTY(qreal hueOffset READ hueOffset WRITE setHueOffset NOTIFY colorChanged)
    Q_PROPERTY(qreal tipHue READ tipHue WRITE setTipHue NOTIFY colorChanged)
    // 0 colours the whole ring; more keeps it its own colour except in that
    // many small patches of hue, drifting round as the wheel turns.
    Q_PROPERTY(int patches READ patches WRITE setPatches NOTIFY colorChanged)
    // How many ticks go round; 0 picks as many as fit.
    Q_PROPERTY(int ticks READ ticks WRITE setTicks NOTIFY shapeChanged)
    // How thick each tick is; 0 picks one to suit the radius.
    Q_PROPERTY(qreal lineWidth READ lineWidth WRITE setLineWidth NOTIFY shapeChanged)
    // Laid along a line across the middle instead of round a circle: the
    // ticks run left to right and reach up and down, radius away from the
    // centre line.
    Q_PROPERTY(bool horizontal READ horizontal WRITE setHorizontal NOTIFY horizontalChanged)
    // Along a line, room left free in the middle (for the button); the ticks
    // close up either side of it.
    Q_PROPERTY(qreal gap READ gap WRITE setGap NOTIFY shapeChanged)
    // How far the ticks have moved on, in turns (round) or widths (along):
    // a turn clockwise, or a width to the right.
    Q_PROPERTY(qreal shift READ shift WRITE setShift NOTIFY shapeChanged)
    // levels drawn twice, the second time backwards (low, high, low again).
    Q_PROPERTY(bool mirror READ mirror WRITE setMirror NOTIFY levelsChanged)
    // Instead of levels, a phrase of eight bars in sixteenths (one tick each):
    // two waves rolling through it with beats, fuller with loudness (0 to 1),
    // each bar's one and its beats standing a little taller.
    Q_PROPERTY(bool phrase READ phrase WRITE setPhrase NOTIFY levelsChanged)
    Q_PROPERTY(qreal beats READ beats WRITE setBeats NOTIFY levelsChanged)
    Q_PROPERTY(qreal loudness READ loudness WRITE setLoudness NOTIFY levelsChanged)

public:
    explicit WaveRing(QQuickItem *parent = nullptr);

    QList<qreal> levels() const { return m_levels; }
    qreal progress() const { return m_progress; }
    QColor color() const { return m_color; }
    QColor dimColor() const { return m_dimColor; }
    QColor accent() const { return m_accent; }
    QList<qreal> live() const { return m_live; }
    qreal energy() const { return m_energy; }
    qreal radius() const { return m_radius; }
    qreal reach() const { return m_reach; }
    qreal lineWidth() const { return m_lineWidth; }
    int ticks() const { return m_ticks; }
    qreal prism() const { return m_prism; }
    qreal hueSpan() const { return m_hueSpan; }
    qreal hueOffset() const { return m_hueOffset; }
    qreal tipHue() const { return m_tipHue; }
    bool horizontal() const { return m_horizontal; }
    qreal gap() const { return m_gap; }
    qreal shift() const { return m_shift; }
    bool mirror() const { return m_mirror; }
    bool phrase() const { return m_phrase; }
    qreal beats() const { return m_beats; }
    qreal loudness() const { return m_loudness; }
    int patches() const { return m_patches; }

    void setLevels(const QList<qreal> &levels);
    void setProgress(qreal progress);
    void setColor(const QColor &color);
    void setDimColor(const QColor &color);
    void setAccent(const QColor &color);
    void setLive(const QList<qreal> &live);
    void setEnergy(qreal energy);
    void setRadius(qreal radius);
    void setReach(qreal reach);
    void setLineWidth(qreal width);
    void setTicks(int ticks);
    void setPrism(qreal prism);
    void setHueSpan(qreal span);
    void setHueOffset(qreal offset);
    void setTipHue(qreal hue);
    void setPatches(int patches);
    void setHorizontal(bool horizontal);
    void setGap(qreal gap);
    void setShift(qreal shift);
    void setMirror(bool mirror);
    void setPhrase(bool phrase);
    void setBeats(qreal beats);
    void setLoudness(qreal loudness);

    // How tall tick i of count stands in the phrase; exposed for tests.
    static qreal phraseLevel(int i, int count, qreal beats, qreal loudness);

    // How far along the ring (0 to 1) a point is, or -1 when it isn't on the
    // ticks; anywhere takes any point, for a drag that has wandered off.
    Q_INVOKABLE qreal alongAt(qreal x, qreal y, bool anywhere = false) const;

protected:
    // Drawn as triangles on the GPU, not painted into an image: the ring
    // changes every frame while music plays.
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

signals:
    void levelsChanged();
    void progressChanged();
    void liveChanged();
    void colorChanged();
    void shapeChanged();
    // On its own, so bindings that read it don't hear every change of shape.
    void horizontalChanged();

private:
    struct Stroke {
        QPointF from, to;
        QColor color;   // at from
        QColor tip;     // at to
    };
    int tickCount() const;
    // Along a line: the margin at each end, and the length the ticks share.
    qreal lineMargin() const;
    qreal lineLength() const;
    qreal lineX(qreal along) const;
    // A colour leaned toward the vivid hue for this far round the ring.
    QColor prismatic(const QColor &color, qreal along, qreal extraHue = 0) const;
    qreal thickness() const;
    QVector<Stroke> strokes() const;

    QList<qreal> m_levels;
    qreal m_progress = 0;
    QColor m_color = Qt::white;
    QColor m_dimColor = Qt::gray;
    QColor m_accent = Qt::cyan;
    QList<qreal> m_live;
    qreal m_energy = 0;
    qreal m_radius = 50;
    qreal m_reach = 40;
    qreal m_lineWidth = 0;
    int m_ticks = 0;
    qreal m_prism = 0;
    qreal m_hueSpan = 0;
    qreal m_hueOffset = 0;
    qreal m_tipHue = 0;
    int m_patches = 0;
    bool m_horizontal = false;
    qreal m_gap = 0;
    qreal m_shift = 0;
    bool m_mirror = false;
    bool m_phrase = false;
    qreal m_beats = 0;
    qreal m_loudness = 0;
};
