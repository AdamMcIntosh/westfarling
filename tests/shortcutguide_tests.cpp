#include "shortcutguide.h"
#include "theme.h"
#include "translator.h"
#include <QApplication>
#include <QFile>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>

class ShortcutGuideTests : public QObject {
  Q_OBJECT
private slots:
  void parsesHyprctlBindsMoveResizeZoomAndManifests() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QFile validManifest(dir.filePath("editor.json"));
    QVERIFY(validManifest.open(QIODevice::WriteOnly));
    validManifest.write(
        R"({"app":"Plain","shortcuts":[{"keys":"Ctrl+S","action":"Save config"}]})");
    validManifest.close();

    QFile brokenManifest(dir.filePath("broken.json"));
    QVERIFY(brokenManifest.open(QIODevice::WriteOnly));
    brokenManifest.write("{broken");
    brokenManifest.close();

    const QByteArray sampleBinds =
        "bind\n"
        "\tmodmask: 64\n"
        "\tsubmap: \n"
        "\tkey: mouse:272\n"
        "\tkeycode: 0\n"
        "\tmouse: 1\n"
        "\tdescription: Move window\n"
        "\tdispatcher: movewindow\n"
        "\targ: \n"
        "\n"
        "bind\n"
        "\tmodmask: 64\n"
        "\tsubmap: \n"
        "\tkey: mouse:273\n"
        "\tkeycode: 0\n"
        "\tmouse: 1\n"
        "\tdescription: Resize window\n"
        "\tdispatcher: resizewindow\n"
        "\targ: \n"
        "\n"
        "bind\n"
        "\tmodmask: 68\n"
        "\tsubmap: \n"
        "\tkey: SUPER + CTRL + Z\n"
        "\tkeycode: 0\n"
        "\tmouse: 0\n"
        "\tdescription: Zoom in\n"
        "\tdispatcher: __lua\n"
        "\targ: 12\n";

    auto fakeRunner = [&](const QString &prog,
                          const QStringList &args) -> ShortcutCommandResult {
      if (prog == "hyprctl" && args == QStringList{"binds"})
        return {0, sampleBinds, {}};
      if (prog == "hyprctl" && args.contains("cursor:zoom_factor"))
        return {0, R"({"option":"cursor:zoom_factor","float":2.0})", {}};
      return {1, {}, "unexpected"};
    };

    const auto snap = ShortcutGuide::collectSnapshot(fakeRunner, dir.path());
    QVERIFY(snap["hyprlandAvailable"].toBool());
    QCOMPARE(snap["moveDragBindings"].toArray().first().toString(),
             QString("Super + Left mouse drag"));
    QCOMPARE(snap["resizeDragBindings"].toArray().first().toString(),
             QString("Super + Right mouse drag"));
    QCOMPARE(snap["zoomFactor"].toDouble(), 2.0);
    QVERIFY(snap["zoomBindings"]
                .toArray()
                .first()
                .toString()
                .contains("Super + Ctrl + Z"));
    QCOMPARE(snap["manifestWarnings"].toArray().first().toString(),
             QString("broken.json"));

    const auto filtered =
        ShortcutGuide::collectSnapshot(fakeRunner, dir.path(), "Save config");
    QCOMPARE(filtered["entries"].toArray().size(), 1);
    QCOMPARE(filtered["entries"].toArray().first().toObject()["group"].toString(),
             QString("Plain"));
  }

  void realShortcutGuideWindowFiltersAndRendersCleanly() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray sampleBinds =
        "bind\n\tmodmask: 64\n\tkey: mouse:272\n\tkeycode: 0\n\tmouse: 1\n"
        "\tdescription: Move window\n\tdispatcher: movewindow\n\targ: \n"
        "bind\n\tmodmask: 64\n\tkey: W\n\tkeycode: 0\n\tmouse: 0\n"
        "\tdescription: Close window\n\tdispatcher: killactive\n\targ: \n";

    auto fakeRunner = [&](const QString &,
                          const QStringList &args) -> ShortcutCommandResult {
      if (args == QStringList{"binds"})
        return {0, sampleBinds, {}};
      return {0, R"({"float":1.0})", {}};
    };

    ShortcutGuide guide(nullptr, fakeRunner, dir.path());
    Theme theme(dir.path(), nullptr, "/bin/true", dir.filePath("events"));
    Translator translator(dir.filePath("language"));

    QQmlApplicationEngine engine;
    QStringList warnings;
    connect(&engine, &QQmlEngine::warnings, this,
            [&](const QList<QQmlError> &errors) {
              for (const auto &e : errors)
                warnings << e.toString();
            });
    engine.rootContext()->setContextProperty("shortcutGuide", &guide);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.load(QUrl("qrc:/ShortcutGuide.qml"));
    QVERIFY(!engine.rootObjects().isEmpty());

    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QVERIFY(QTest::qWaitForWindowExposed(win));
    QTRY_VERIFY(!guide.busy());
    QVERIFY(guide.moveSummary().contains("Super + Left mouse drag"));

    const int allCount = guide.entries().size();
    QVERIFY(allCount > 5);
    guide.setSourceFilter("desktop");
    QCOMPARE(guide.entries().size(), 2);
    guide.setQuery("Close window");
    QCOMPARE(guide.entries().size(), 1);

    win->close();
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
  }
};

QTEST_MAIN(ShortcutGuideTests)
#include "shortcutguide_tests.moc"
