// hay — a little music player for Omarchy.

#include <QDir>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QtQml/qqml.h>
#include <QQuickStyle>
#include <QStandardPaths>
#include <QUrl>

#include "backend.h"
#include "mpris.h"
#include "portalfilepicker.h"
#include "theme.h"
#include "translator.h"
#include "wavering.h"

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("hay");
    app.setApplicationVersion("0.2.0");

    // Matches the window to hay.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon.
    app.setDesktopFileName("hay");
    app.setWindowIcon(QIcon::fromTheme("hay"));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    PortalFilePicker picker;
    const QString state = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + "/hay";
    const QString cache = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
    Backend backend(state, cache, &picker);
    Mpris mpris(&backend);

    // Files and folders on the command line (or from "Open with") play at once.
    QList<QUrl> arguments;
    for (const QString &argument : app.arguments().mid(1))
        arguments.append(QUrl::fromUserInput(argument, QDir::currentPath(), QUrl::AssumeLocalFile));
    if (!arguments.isEmpty())
        backend.add(arguments, true);

    qmlRegisterType<WaveRing>("Hay", 1, 0, "WaveRing");

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    return app.exec();
}
