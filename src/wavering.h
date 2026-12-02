#pragma once

#include <QColor>
#include <QList>
#include <QPointF>
#include <QVariantList>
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
    // Colours the played part blends through, start of the track to the
    // playhead, instead of color; none keeps color.
    Q_PROPERTY(QVariantList tints READ tints WRITE setTints NOTIFY colorChanged)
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
    // How many ticks go round; 0 picks as many as fit.
    Q_PROPERTY(int ticks READ ticks WRITE setTicks NOTIFY shapeChanged)
    // How thick each tick is; 0 picks one to suit the radius.
    Q_PROPERTY(qreal lineWidth READ lineWidth WRITE setLineWidth NOTIFY shapeChanged)

public:
    explicit WaveRing(QQuickItem *parent = nullptr);

    QList<qreal> levels() const { return m_levels; }
    qreal progress() const { return m_progress; }
    QColor color() const { return m_color; }
    QColor dimColor() const { return m_dimColor; }
    QColor accent() const { return m_accent; }
    QVariantList tints() const { return m_tints; }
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

    void setLevels(const QList<qreal> &levels);
    void setProgress(qreal progress);
    void setColor(const QColor &color);
    void setDimColor(const QColor &color);
    void setAccent(const QColor &color);
    void setTints(const QVariantList &tints);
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

private:
    struct Stroke {
        QPointF from, to;
        QColor color;   // at from
        QColor tip;     // at to
    };
    int tickCount() const;
    // The played colour this far (0 to 1) from the start to the playhead.
    QColor tintAt(qreal along) const;
    // A colour leaned toward the vivid hue for this far round the ring.
    QColor prismatic(const QColor &color, qreal along, qreal extraHue = 0) const;
    qreal thickness() const;
    QVector<Stroke> strokes() const;

    QList<qreal> m_levels;
    qreal m_progress = 0;
    QColor m_color = Qt::white;
    QColor m_dimColor = Qt::gray;
    QColor m_accent = Qt::cyan;
    QVariantList m_tints;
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
};
