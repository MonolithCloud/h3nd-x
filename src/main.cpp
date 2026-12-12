// h3nd-x — a little music player for Omarchy.

#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QtQml/qqml.h>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QStandardPaths>
#include <QUrl>

#include "backend.h"
#include "mpris.h"
#include "portalfilepicker.h"
#include "theme.h"
#include "translator.h"
#include "wavering.h"

namespace {
// Rests the analyser while the window can't be seen (minimised, or on
// another workspace, where the compositor stops asking for frames): there's
// no one to draw for, so there's no need to listen.
class ExposureWatcher : public QObject {
public:
    ExposureWatcher(QWindow *window, Spectrum *spectrum)
        : QObject(window), m_window(window), m_spectrum(spectrum) {
        window->installEventFilter(this);
    }

protected:
    bool eventFilter(QObject *, QEvent *event) override {
        switch (event->type()) {
        case QEvent::Expose:
        case QEvent::Show:
        case QEvent::Hide:
        case QEvent::WindowStateChange:
            m_spectrum->setHidden(!m_window->isExposed());
            break;
        default:
            break;
        }
        return false;
    }

private:
    QWindow *m_window;
    Spectrum *m_spectrum;
};
}

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("h3nd-x");
    app.setApplicationVersion("0.2.0");

    // Matches the window to h3nd-x.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon.
    app.setDesktopFileName("h3nd-x");
    app.setWindowIcon(QIcon::fromTheme("h3nd-x"));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    PortalFilePicker picker;
    const QString state = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + "/h3nd-x";
    const QString cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    Backend backend(state, cache, &picker);
    Mpris mpris(&backend);

    // Files and folders on the command line (or from "Open with") play at once.
    QList<QUrl> arguments;
    for (const QString &argument : app.arguments().mid(1))
        arguments.append(QUrl::fromUserInput(argument, QDir::currentPath(), QUrl::AssumeLocalFile));
    if (!arguments.isEmpty())
        backend.add(arguments, true);

    qmlRegisterType<WaveRing>("H3ndX", 1, 0, "WaveRing");

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;
    if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first()))
        new ExposureWatcher(window, backend.spectrum());

    return app.exec();
}
