#include "commandpalette.h"
#include "theme.h"
#include "translator.h"
#include <QApplication>
#include <QClipboard>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>

class CommandPaletteTests : public QObject {
  Q_OBJECT
private slots:
  void expressionAndColorEvaluation() {
    double val = 0;
    QString text;
    QVERIFY(CommandPalette::evaluateExpression("= (1920 * 1080) / 1000", &val,
                                               &text));
    QCOMPARE(val, 2073.6);
    QCOMPARE(text, QString("2073.6"));

    QVERIFY(CommandPalette::evaluateExpression("128 + 256 / 4", &val, &text));
    QCOMPARE(val, 192.0);

    // Division by zero and bare single numbers without '=' are rejected.
    QVERIFY(!CommandPalette::evaluateExpression("= 10 / 0", &val, &text));
    QVERIFY(!CommandPalette::evaluateExpression("42", &val, &text));
    QVERIFY(CommandPalette::evaluateExpression("= 42", &val, &text));
    QCOMPARE(val, 42.0);
  }

  void searchFavoritesRecentsAndExecution() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString store = dir.filePath("palette.json");

    SuiteEnvironment env;
    env.findExecutable = [](const QString &prog) {
      return prog == "missing-tool" ? QString() : ("/usr/bin/" + prog);
    };
    env.pathExists = [](const QString &) { return true; };
    env.envVar = [](const QString &k) {
      return k == "OMARCHY_OCR_LANGS" ? QString("eng") : QString("ok");
    };
    env.ocrLanguages = []() { return QStringList{"eng"}; };
    env.sessionBusConnected = true;
    env.desktopPortalAvailable = true;

    QString launchedProg;
    QStringList launchedArgs;
    CommandPalette palette(
        nullptr, store, env,
        [&](const QString &prog, const QStringList &args) {
          launchedProg = prog;
          launchedArgs = args;
          return true;
        });
    palette.refresh();
    QVERIFY(palette.results().size() >= 25);

    // Search for Dragonfly and pin it as favorite.
    palette.setQuery("Dragonfly");
    QCOMPARE(palette.results().size(), 1);
    palette.toggleFavoriteSelected();
    QVERIFY(palette.results().first().toMap()["favorite"].toBool());

    // In-process toolWindowRequested signal takes priority when connected.
    QString openedToolId;
    connect(&palette, &CommandPalette::toolWindowRequested, this,
            [&](const QString &id) { openedToolId = id; });
    QVERIFY(palette.activateSelected());
    QCOMPARE(openedToolId, QString("presentation-tools"));
    QVERIFY(launchedProg.isEmpty());

    // Favorites and recents persist across reload.
    CommandPalette reloaded(nullptr, store, env);
    reloaded.refresh();
    QCOMPARE(reloaded.results().first().toMap()["toolId"].toString(),
             QString("presentation-tools"));

    // Color lookup and calculation copy to clipboard on activation.
    palette.setQuery("#38bdf8");
    QCOMPARE(palette.results().first().toMap()["id"].toString(),
             QString("instant:color"));
    QVERIFY(palette.activateSelected());
    QCOMPARE(QGuiApplication::clipboard()->text(), QString("#38BDF8"));
  }

  void realPaletteWindowKeyboardNavigationAndActivation() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    SuiteEnvironment env;
    env.findExecutable = [](const QString &prog) { return "/usr/bin/" + prog; };
    env.pathExists = [](const QString &) { return true; };
    env.envVar = [](const QString &) { return QString("eng"); };
    env.ocrLanguages = []() { return QStringList{"eng"}; };
    env.sessionBusConnected = true;
    env.desktopPortalAvailable = true;

    CommandPalette palette(
        nullptr, dir.filePath("palette.json"), env,
        [](const QString &, const QStringList &) { return true; });
    Theme theme(dir.path(), nullptr, "/bin/true", dir.filePath("events"));
    Translator translator(dir.filePath("language"));

    QQmlApplicationEngine engine;
    QStringList warnings;
    connect(&engine, &QQmlEngine::warnings, this,
            [&](const QList<QQmlError> &errors) {
              for (const auto &e : errors)
                warnings << e.toString();
            });
    engine.rootContext()->setContextProperty("commandPalette", &palette);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.load(QUrl("qrc:/CommandPalette.qml"));
    QVERIFY(!engine.rootObjects().isEmpty());

    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QVERIFY(QTest::qWaitForWindowExposed(win));

    QTest::keyClick(win, Qt::Key_Down);
    QCOMPARE(palette.selectedIndex(), 1);
    QTest::keyClick(win, Qt::Key_Up);
    QCOMPARE(palette.selectedIndex(), 0);

    palette.setQuery("= 64 * 8");
    QCOMPARE(palette.results().first().toMap()["id"].toString(),
             QString("instant:calc"));
    QTest::keyClick(win, Qt::Key_Return);
    QCOMPARE(QGuiApplication::clipboard()->text(), QString("512"));

    win->close();
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
  }
};

QTEST_MAIN(CommandPaletteTests)
#include "commandpalette_tests.moc"
