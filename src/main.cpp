// Westfarthing — small desktop tools, starting with Awake.

#include <QApplication>
#include <QDBusConnection>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>
#include <QJsonDocument>
#include <QTextStream>
#include <QPalette>

#include "backend.h"
#include "theme.h"
#include "translator.h"
#include "tray.h"

int main(int argc, char *argv[]) {
    // Listing capabilities must work over SSH without constructing a GUI app.
    if (argc > 1 && QString::fromLocal8Bit(argv[1]) == "list") {
        QCoreApplication app(argc, argv);
        if (argc > 3 || (argc == 3 && QString::fromLocal8Bit(argv[2]) != "--json")) {
            QTextStream(stderr) << "Usage: westfarthing list [--json]\n";
            return 1;
        }
        Utilities utilities;
        if (argc == 3) QTextStream(stdout) << QJsonDocument(utilities.catalog()).toJson();
        else for (const auto &entry : utilities.entries()) {
            const auto absent = utilities.missing(entry);
            QTextStream(stdout) << entry.id << "\t" << (absent.isEmpty() ? "available" : "missing: " + absent.join(", ")) << '\n';
        }
        return 0;
    }
    QApplication app(argc, argv);
    app.setApplicationName("westfarthing");
    app.setApplicationVersion("0.1.0");

    // Matches the window to westfarthing.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("westfarthing");
    app.setWindowIcon(QIcon::fromTheme("westfarthing", QIcon(":/westfarthing.svg")));

    QQuickStyle::setStyle("Material");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    auto updatePalette = [&] {
        QPalette palette = app.palette();
        palette.setColor(QPalette::Window, theme.background());
        palette.setColor(QPalette::Base, theme.background());
        palette.setColor(QPalette::WindowText, theme.foreground());
        palette.setColor(QPalette::Text, theme.foreground());
        palette.setColor(QPalette::Button, theme.background());
        palette.setColor(QPalette::ButtonText, theme.foreground());
        palette.setColor(QPalette::Highlight, theme.accent());
        palette.setColor(QPalette::HighlightedText, theme.accentForeground());
        app.setPalette(palette);
    };
    updatePalette();
    QObject::connect(&theme, &Theme::changed, &app, updatePalette);
    Backend backend;

    // An offscreen preview of the actual tray menu for visual verification.
    if (app.arguments().size() == 3 && app.arguments()[1] == "--tray-preview") {
        Tray tray(backend, translator);
        tray.menu().popup(QPoint(0, 0));
        QTimer::singleShot(300, &app, [&] {
            app.exit(tray.menu().grab().save(app.arguments()[2]) ? 0 : 1);
        });
        return app.exec();
    }

    // Keep the inhibitor alive without creating a window. The bar's tray host
    // renders this menu on Wayland through StatusNotifierItem/DBusMenu.
    const bool windowMode = app.arguments().contains("--window")
        || qEnvironmentVariableIsSet("OMARCHY_LOOK_SCREENSHOT")
        || !QSystemTrayIcon::isSystemTrayAvailable();
    if (!windowMode) {
        auto bus = QDBusConnection::sessionBus();
        if (!bus.registerService("org.westfarthing.Awake"))
            return 0; // Reopening the launcher must not create another inhibitor.
        app.setQuitOnLastWindowClosed(false);
        Tray tray(backend, translator);
        tray.show();
        return app.exec();
    }

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
