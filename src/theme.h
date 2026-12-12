#pragma once

#include <QColor>
#include <QFileSystemWatcher>
#include <QObject>
#include <QProcess>
#include <QTimer>

class Theme : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString accent READ accent NOTIFY changed)
    Q_PROPERTY(QString accentForeground READ accentForeground NOTIFY changed)
    Q_PROPERTY(int radius READ radius NOTIFY changed)
    // The theme's own background and text colours, and shades between them,
    // so H3nd-X sits in the theme like the rest of the desktop.
    Q_PROPERTY(QColor background READ background NOTIFY changed)
    Q_PROPERTY(QColor foreground READ foreground NOTIFY changed)
    Q_PROPERTY(bool dark READ dark NOTIFY changed)
    Q_PROPERTY(QColor surface READ surface NOTIFY changed)     // panels: a touch off the background
    Q_PROPERTY(QColor sunken READ sunken NOTIFY changed)       // layers over content: darker
    Q_PROPERTY(QColor hover READ hover NOTIFY changed)         // under the pointer
    Q_PROPERTY(QColor line READ line NOTIFY changed)           // borders, separators, selection
    Q_PROPERTY(QColor faint READ faint NOTIFY changed)         // unplayed ticks, disabled icons
    Q_PROPERTY(QColor hint READ hint NOTIFY changed)           // the quietest text
    Q_PROPERTY(QColor subtle READ subtle NOTIFY changed)       // numbers, placeholders
    Q_PROPERTY(QColor muted READ muted NOTIFY changed)         // secondary text

public:
    explicit Theme(const QString &currentDirectory = {}, QObject *parent = nullptr, const QString &hyprctl = {});
    ~Theme() override;

    QString accent() const { return m_accent; }
    QString accentForeground() const;
    int radius() const { return m_radius; }
    QColor background() const { return m_background; }
    QColor foreground() const { return m_foreground; }
    bool dark() const;
    QColor surface() const { return between(0.04); }
    QColor sunken() const { return m_sunken; }
    QColor hover() const { return between(0.07); }
    QColor line() const { return between(0.12); }
    QColor faint() const { return between(0.18); }
    QColor hint() const { return between(0.30); }
    QColor subtle() const { return between(0.42); }
    QColor muted() const { return between(0.58); }

    static QString readAccent(const QString &path);
    // A "#rrggbb" value from colors.toml, or the fallback.
    static QString readColor(const QString &path, const QString &key, const QString &fallback);

signals:
    void changed();

private:
    void reload();
    void refreshRounding();
    // A shade this far from the background toward the foreground.
    QColor between(qreal amount) const;

    QString m_directory;
    QString m_accent = "#FFD60A";
    QColor m_background = QColor("#0e0e10");
    QColor m_foreground = QColor("#e6e6ea");
    QColor m_sunken = QColor("#08080a");
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QString m_hyprctl;
    int m_radius = 0;
    QProcess m_roundingProcess;
    QTimer m_roundingPoll, m_roundingTimeout;
};
