#include "mouseutilities.h"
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

class MouseUtilitiesTests : public QObject {
  Q_OBJECT
private slots:
  void monitorGeometryEdgeWrapAndLuaMergePreserveWren() {
    const QByteArray monitorsJson = R"([
      {"name":"DP-1","description":"Main","x":0,"y":0,"width":3840,"height":2160,"scale":2.0,"transform":0,"focused":true},
      {"name":"HDMI-A-1","description":"Side Portrait","x":1920,"y":0,"width":1920,"height":1080,"scale":1.0,"transform":1,"focused":false}
    ])";
    QRect bounds;
    const auto mons = MouseUtilities::parseMonitors(monitorsJson, &bounds);
    QCOMPARE(mons.size(), 2);
    // DP-1 scaled 2.0 -> 1920x1080; HDMI-A-1 rotated 90 deg -> 1080x1920.
    QCOMPARE(mons[0].toMap()["width"].toInt(), 1920);
    QCOMPARE(mons[0].toMap()["height"].toInt(), 1080);
    QCOMPARE(mons[1].toMap()["width"].toInt(), 1080);
    QCOMPARE(mons[1].toMap()["height"].toInt(), 1920);
    QCOMPARE(bounds, QRect(0, 0, 3000, 1920));

    // Opposite-edge wrap from left edge lands on rightmost monitor edge.
    const QPoint wrappedRight =
        MouseUtilities::computeEdgeWrap(mons, QPoint(2, 500), "left");
    QCOMPARE(wrappedRight, QPoint(2998, 500));
    const QPoint wrappedLeft =
        MouseUtilities::computeEdgeWrap(mons, QPoint(2998, 500), "right");
    QCOMPARE(wrappedLeft, QPoint(1, 500));

    // Scoped input.lua merge preserves existing Wren block and user config.
    const QByteArray existingLua =
        "-- User comment\n"
        "-- BEGIN WESTFARTHING WREN\n"
        "hl.config({input={kb_layout=\"us\"}})\n"
        "-- END WESTFARTHING WREN\n";
    const QVariantMap settings{
        {"inactive_timeout", 10},
        {"hide_on_key_press", true},
        {"no_warps", true},
        {"warp_on_change_workspace", 0},
    };
    QString err;
    const QByteArray merged =
        MouseUtilities::mergeInputLua(existingLua, settings, err);
    QVERIFY2(err.isEmpty(), qPrintable(err));
    QVERIFY(merged.contains("-- BEGIN WESTFARTHING WREN"));
    QVERIFY(merged.contains("-- BEGIN WESTFARTHING JERBOA"));
    QVERIFY(merged.contains("inactive_timeout=10"));

    // Updating Jerboa replaces only Jerboa's block.
    QVariantMap updated = settings;
    updated["inactive_timeout"] = 25;
    const QByteArray remerged =
        MouseUtilities::mergeInputLua(merged, updated, err);
    QVERIFY(err.isEmpty());
    QCOMPARE(remerged.count("-- BEGIN WESTFARTHING JERBOA"), 1);
    QVERIFY(remerged.contains("inactive_timeout=25"));
    QVERIFY(!remerged.contains("inactive_timeout=10"));

    // All 7 roadmap subfeatures are accounted for in the capability checklist.
    QCOMPARE(MouseUtilities::capabilityMatrix().size(), 7);
  }

  void trialKeepGuardedRestoreJumpAndZoomPulse() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString inputLua = dir.filePath("input.lua");
    QFile seed(inputLua);
    QVERIFY(seed.open(QIODevice::WriteOnly));
    seed.write("-- user line\n");
    seed.close();

    QPoint fakeCursor(200, 300);
    QVariantMap activeSettings{
        {"inactive_timeout", 0},
        {"hide_on_key_press", true},
        {"no_warps", false},
        {"warp_on_change_workspace", 1},
    };
    double fakeZoom = 1.5;

    auto fakeRunner = [&](const QString &prog, const QStringList &args,
                          const std::shared_ptr<std::atomic_bool> &)
        -> WorkspaceProfiles::Reply {
      if (prog != "hyprctl")
        return {false, {}, "unexpected"};
      if (args == QStringList{"-j", "monitors"}) {
        return {true,
                R"([{"name":"DP-1","x":0,"y":0,"width":1920,"height":1080,"scale":1.0,"transform":0,"focused":true},)"
                R"({"name":"DP-2","x":1920,"y":0,"width":1920,"height":1080,"scale":1.0,"transform":0,"focused":false}])",
                {}};
      }
      if (args == QStringList{"-j", "cursorpos"}) {
        return {true,
                QString(R"({"x":%1,"y":%2})")
                    .arg(fakeCursor.x())
                    .arg(fakeCursor.y())
                    .toUtf8(),
                {}};
      }
      if (args.size() == 3 && args[0] == "-j" && args[1] == "getoption") {
        const QString opt = args[2];
        if (opt == "cursor:zoom_factor")
          return {true,
                  QString(R"({"float":%1})").arg(fakeZoom).toUtf8(),
                  {}};
        const QString key = opt.mid(7);
        const int val = (key == "hide_on_key_press" || key == "no_warps")
                            ? (activeSettings[key].toBool() ? 1 : 0)
                            : activeSettings[key].toInt();
        return {true, QString(R"({"int":%1})").arg(val).toUtf8(), {}};
      }
      if (args.size() == 4 && args[0] == "dispatch" &&
          args[1] == "movecursor") {
        fakeCursor = QPoint(args[2].toInt(), args[3].toInt());
        return {true, "ok", {}};
      }
      if (args.size() == 3 && args[0] == "keyword" &&
          args[1] == "cursor:zoom_factor") {
        fakeZoom = args[2].toDouble();
        return {true, "ok", {}};
      }
      if (args.size() == 2 && args[0] == "eval") {
        const QString code = args[1];
        if (code.contains("inactive_timeout=15"))
          activeSettings["inactive_timeout"] = 15;
        else if (code.contains("inactive_timeout=0"))
          activeSettings["inactive_timeout"] = 0;
        if (code.contains("no_warps=true"))
          activeSettings["no_warps"] = true;
        else if (code.contains("no_warps=false"))
          activeSettings["no_warps"] = false;
        return {true, "ok", {}};
      }
      return {false, {}, "unhandled"};
    };

    MouseUtilities mouse({dir.filePath("store"), inputLua}, fakeRunner);
    mouse.refresh();
    QTRY_VERIFY(!mouse.busy());
    QVERIFY(mouse.hyprlandReady());
    QCOMPARE(mouse.cursorMonitor(), QString("DP-1"));

    // Jump to DP-2 center.
    mouse.jumpToMonitor("DP-2");
    QTRY_VERIFY(!mouse.busy());
    QCOMPARE(mouse.cursorX(), 2880);
    QCOMPARE(mouse.cursorY(), 540);
    QCOMPARE(mouse.cursorMonitor(), QString("DP-2"));

    // Locate pointer pulses zoom above baseline 1.5 and restores 1.5 automatically.
    mouse.locatePointer();
    QVERIFY(mouse.locating());
    QVERIFY(fakeZoom > 2.0);
    QTRY_VERIFY_WITH_TIMEOUT(!mouse.locating(), 2500);
    QCOMPARE(fakeZoom, 1.5);

    // 30-second trial -> Keep -> guarded Restore.
    mouse.setSetting("inactive_timeout", 15);
    mouse.setSetting("no_warps", true);
    QVERIFY(mouse.dirty());
    mouse.startTrial();
    QTRY_VERIFY(mouse.trial());
    QCOMPARE(activeSettings["inactive_timeout"].toInt(), 15);

    mouse.keepSettings();
    QTRY_VERIFY(!mouse.busy());
    QVERIFY(!mouse.trial());
    QVERIFY(mouse.canRestore());

    // External edit detection blocks clobbering user changes, then clean restore works.
    QFile checkSaved(inputLua);
    QVERIFY(checkSaved.open(QIODevice::ReadOnly));
    const QByteArray jerboaBytes = checkSaved.readAll();
    checkSaved.close();
    QVERIFY(jerboaBytes.contains("-- BEGIN WESTFARTHING JERBOA"));

    QFile tamper(inputLua);
    QVERIFY(tamper.open(QIODevice::Append));
    tamper.write("-- manual edit\n");
    tamper.close();

    mouse.restorePrevious();
    QTRY_VERIFY(!mouse.busy());
    QVERIFY(mouse.message().contains("modified externally"));
    QVERIFY(mouse.canRestore());

    // Restore original Jerboa-written content and verify guarded restore succeeds.
    QFile untamper(inputLua);
    QVERIFY(untamper.open(QIODevice::WriteOnly));
    untamper.write(jerboaBytes);
    untamper.close();

    mouse.restorePrevious();
    QTRY_VERIFY(!mouse.busy());
    QVERIFY(!mouse.canRestore());
    QCOMPARE(activeSettings["inactive_timeout"].toInt(), 0);
  }

  void realWindowMapClickRelocatesPointerCleanly() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QPoint fakeCursor(100, 100);

    auto fakeRunner = [&](const QString &, const QStringList &args,
                          const std::shared_ptr<std::atomic_bool> &)
        -> WorkspaceProfiles::Reply {
      if (args == QStringList{"-j", "monitors"}) {
        return {true,
                R"([{"name":"DP-1","x":0,"y":0,"width":1920,"height":1080,"scale":1.0,"transform":0,"focused":true},)"
                R"({"name":"DP-2","x":1920,"y":0,"width":1920,"height":1080,"scale":1.0,"transform":0,"focused":false}])",
                {}};
      }
      if (args == QStringList{"-j", "cursorpos"}) {
        return {true,
                QString(R"({"x":%1,"y":%2})")
                    .arg(fakeCursor.x())
                    .arg(fakeCursor.y())
                    .toUtf8(),
                {}};
      }
      if (args.size() == 3 && args[0] == "-j" && args[1] == "getoption") {
        return {true, R"({"int":0})", {}};
      }
      if (args.size() == 4 && args[0] == "dispatch" &&
          args[1] == "movecursor") {
        fakeCursor = QPoint(args[2].toInt(), args[3].toInt());
        return {true, "ok", {}};
      }
      return {true, "ok", {}};
    };

    MouseUtilities mouse({dir.filePath("store"), dir.filePath("input.lua")},
                         fakeRunner);
    Theme theme(dir.path(), nullptr, "/bin/true", dir.filePath("events"));
    Translator translator(dir.filePath("language"));

    QQmlApplicationEngine engine;
    QStringList warnings;
    connect(&engine, &QQmlEngine::warnings, this,
            [&](const QList<QQmlError> &errors) {
              for (const auto &e : errors)
                warnings << e.toString();
            });
    engine.rootContext()->setContextProperty("mouseUtilities", &mouse);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.load(QUrl("qrc:/MouseUtilities.qml"));
    QVERIFY(!engine.rootObjects().isEmpty());

    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QVERIFY(QTest::qWaitForWindowExposed(win));
    QTRY_VERIFY(mouse.hyprlandReady());

    // Click right side of the monitor map to jump onto DP-2.
    auto *area = win->findChild<QQuickItem *>("mapJumpArea");
    QVERIFY(area);
    QTRY_VERIFY(area->isEnabled() && area->width() > 200.0);
    QTest::qWait(50);
    const QPoint clickPos =
        area->mapToScene({area->width() * 0.78, area->height() * 0.5}).toPoint();
    QTest::mousePress(win, Qt::LeftButton, {}, clickPos);
    QTest::mouseRelease(win, Qt::LeftButton, {}, clickPos);
    QTRY_COMPARE(mouse.cursorMonitor(), QString("DP-2"));
    QVERIFY(mouse.cursorX() >= 1920);

    if (qEnvironmentVariableIsSet("JERBOA_TEST_CAPTURE")) {
      QTest::qWait(100);
      QVERIFY(win->grabWindow().save(
          qEnvironmentVariable("JERBOA_TEST_CAPTURE")));
    }

    win->close();
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
  }
};

QTEST_MAIN(MouseUtilitiesTests)
#include "mouseutilities_tests.moc"
