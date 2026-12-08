#include "layoutgeometry.h"
#include "theme.h"
#include "translator.h"
#include "windowlayouts.h"
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

class LayoutTests : public QObject {
  Q_OBJECT
public:
  static QVariantMap monitor() {
    return {{"id", 0},
            {"name", "DP-1"},
            {"width", 1920},
            {"height", 1200},
            {"scale", 1.5},
            {"x", 0},
            {"y", 0},
            {"transform", 0},
            {"reserved", QVariantList{0, 0, 0, 26}},
            {"activeWorkspace", QVariantMap{{"id", 1}}}};
  }
  static QVariantMap window() {
    return {{"address", "0xabc"},
            {"pid", 100},
            {"initialClass", "Demo"},
            {"mapped", true},
            {"title", "Demo notes"},
            {"floating", false},
            {"pinned", false},
            {"fullscreen", 0},
            {"grouped", QVariantList()},
            {"monitor", 0},
            {"workspace", QVariantMap{{"id", 1}}},
            {"at", QVariantList{10, 20}},
            {"size", QVariantList{600, 700}}};
  }
  struct Fixture {
    QTemporaryDir dir;
    QVariantMap m = monitor(), w = window();
    int writes = 0;
    bool reject = false;
    WindowLayouts::Runner runner() {
      return [this](const QString &program, const QStringList &args,
                    const std::shared_ptr<std::atomic_bool> &cancel)
                 -> WorkspaceProfiles::Reply {
        if (cancel->load())
          return {false, "Cancelled"};
        if (program != "hyprctl")
          return {false, "Unexpected command"};
        if (args[0] == "clients")
          return {true,
                  QJsonDocument(QJsonArray{QJsonObject::fromVariantMap(w)})
                      .toJson()};
        if (args[0] == "monitors")
          return {true,
                  QJsonDocument(QJsonArray{QJsonObject::fromVariantMap(m)})
                      .toJson()};
        if (args[0] == "workspaces")
          return {true, "[{\"id\":1,\"monitor\":\"DP-1\"}]"};
        if (args[0] == "eval") {
          ++writes;
          w["floating"] = true;
          if (reject)
            return {false, "Simulated partial failure"};
          auto size = QRegularExpression("resize\\(\\{x=([0-9]+),y=([0-9]+)")
                          .match(args[1]);
          auto pos = QRegularExpression("move\\(\\{x=(-?[0-9]+),y=(-?[0-9]+)")
                         .match(args[1]);
          if (!size.hasMatch() || !pos.hasMatch())
            return {false, "Invalid generated code"};
          w["size"] =
              QVariantList{size.captured(1).toInt(), size.captured(2).toInt()};
          w["at"] =
              QVariantList{pos.captured(1).toInt(), pos.captured(2).toInt()};
          if (args[1].contains("action=\"off\""))
            w["floating"] = false;
          return {true, "ok"};
        }
        return {false, "Unknown command"};
      };
    }
  };
private slots:
  void geometryScaleRotationAndBounds() {
    auto m = monitor();
    QCOMPARE(LayoutGeometry::workArea(m), QRect(0, 0, 1280, 774));
    m["transform"] = 1;
    m["x"] = -800;
    QCOMPARE(LayoutGeometry::workArea(m), QRect(-800, 0, 800, 1254));
    m["reserved"] = QVariantList{10, 20, 30, 40};
    QCOMPARE(LayoutGeometry::workArea(m), QRect(-790, 20, 760, 1220));
    m["scale"] = 0;
    QVERIFY(LayoutGeometry::workArea(m).isEmpty());
    QVariantMap z{{"x", 0}, {"y", 0}, {"width", 5000}, {"height", 10000}};
    QCOMPARE(LayoutGeometry::zoneRect(QRect(0, 0, 1280, 774), z, 12),
             QRect(6, 6, 628, 762));
    z["width"] = 200;
    QVERIFY(LayoutGeometry::zoneRect(QRect(0, 0, 1280, 774), z, 12).isEmpty());
    auto w = window();
    QVERIFY(LayoutGeometry::eligible(w));
    w["pinned"] = true;
    QVERIFY(!LayoutGeometry::eligible(w));
    QVERIFY(
        LayoutGeometry::placeCode(w, "DP-1", QRect(0, 0, 200, 200)).isEmpty());
  }
  void savedLayoutsAndUndo() {
    Fixture f;
    WindowLayouts b({f.dir.path(), "test"}, f.runner());
    auto before = b.layout();
    b.setZoneRect(0, 1000, 1000, 4000, 8000);
    QVERIFY(b.dirty());
    b.undoEdit();
    QCOMPARE(b.layout(), before);
    b.setZoneRect(0, 9900, 0, 5000, 10000);
    QCOMPARE(b.layout(), before);
    b.setName("Writing");
    b.save();
    QVERIFY(!b.dirty());
    QCOMPARE(b.profiles().size(), 1);
    QVERIFY(LayoutGeometry::check(
                f.dir.filePath(b.profiles()[0].toMap()["file"].toString()))
                .isEmpty());
    b.preset(2, 2);
    QCOMPARE(b.layout()["zones"].toList().size(), 4);
    b.load(b.profiles()[0].toMap()["file"].toString());
    QCOMPARE(b.layout()["zones"].toList().size(), 2);
    QCOMPARE(f.writes, 0);
  }
  void reviewedApplyAndRestore() {
    Fixture f;
    WindowLayouts b({f.dir.path(), "test"}, f.runner());
    b.refresh();
    QTRY_VERIFY(!b.busy());
    b.preview("0xabc", "DP-1", 0);
    QTRY_VERIFY(!b.busy());
    QVERIFY2(!b.review().isEmpty(), qPrintable(b.message()));
    QCOMPARE(f.writes, 0);
    b.apply();
    QTRY_VERIFY(!b.busy());
    QVERIFY2(b.message().contains("verified"), qPrintable(b.message()));
    QVERIFY(b.canRestore());
    QVERIFY(f.w["floating"].toBool());
    b.previewRestore();
    QTRY_VERIFY(!b.busy());
    QVERIFY2(!b.review().isEmpty(), qPrintable(b.message()));
    b.apply();
    QTRY_VERIFY(!b.busy());
    QVERIFY2(b.message().contains("restored"), qPrintable(b.message()));
    QVERIFY(!f.w["floating"].toBool());
    QCOMPARE(f.w["at"].toList(), window()["at"].toList());
    WindowLayouts otherSession({f.dir.path(), "other"}, f.runner());
    QVERIFY(!otherSession.canRestore());
    otherSession.previewRestore();
    QTRY_VERIFY(!otherSession.busy());
    QVERIFY(otherSession.review().isEmpty());
  }
  void changedGeometryAndPartialFailure() {
    Fixture f;
    WindowLayouts b({f.dir.path(), "test"}, f.runner());
    b.preview("0xabc", "DP-1", 0);
    QTRY_VERIFY(!b.busy());
    f.w["at"] = QVariantList{30, 30};
    b.apply();
    QTRY_VERIFY(!b.busy());
    QCOMPARE(f.writes, 0);
    QVERIFY(b.message().contains("changed"));
    b.preview("0xabc", "DP-1", 0);
    QTRY_VERIFY(!b.busy());
    f.reject = true;
    b.apply();
    QTRY_VERIFY(!b.busy());
    QCOMPARE(f.writes, 1);
    QVERIFY(b.canRestore());
    QVERIFY(b.message().contains("interrupted"));
    f.reject = false;
    b.previewRestore();
    QTRY_VERIFY(!b.busy());
    b.apply();
    QTRY_VERIFY(!b.busy());
    QVERIFY(!f.w["floating"].toBool());
    f.m["scale"] = 2;
    b.previewRestore();
    QTRY_VERIFY(!b.busy());
    QVERIFY(b.message().contains("configuration changed"));
  }
  void realEditorDragAndReview() {
    Fixture f;
    WindowLayouts b({f.dir.path(), "test"}, f.runner());
    Theme theme(f.dir.path(), nullptr, "/bin/true", f.dir.filePath("socket"));
    Translator translator(f.dir.filePath("language"));
    QQmlApplicationEngine engine;
    QStringList warnings;
    connect(&engine, &QQmlEngine::warnings, this,
            [&](const QList<QQmlError> &errors) {
              for (const auto &e : errors)
                warnings << e.toString();
            });
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("windowLayouts", &b);
    engine.load(QUrl("qrc:/WindowLayouts.qml"));
    QVERIFY(!engine.rootObjects().isEmpty());
    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QVERIFY(QTest::qWaitForWindowExposed(win));
    QTRY_VERIFY(!b.busy());
    auto *canvas = win->findChild<QQuickItem *>("zoneCanvas");
    QVERIFY(canvas);
    QTest::qWait(100);
    const auto point = canvas
                           ->mapToScene(QPointF(canvas->width() * 0.25,
                                                canvas->height() * 0.5))
                           .toPoint();
    if (qEnvironmentVariableIsSet("HERMIT_TEST_CAPTURE"))
      QVERIFY(win->grabWindow().save("/tmp/hermit-before.png"));
    QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, point);
    QTest::mouseMove(win, point + QPoint(20, 0), 30);
    QTest::mouseMove(win, point + QPoint(70, 0), 30);
    QQuickItem *tile = nullptr;
    for (auto *item : canvas->childItems())
      if (item->objectName() == "layoutZone0")
        tile = item;
    QVERIFY(tile);
    auto *drag = tile->findChild<QObject *>("zoneMoveDrag");
    QVERIFY(drag);
    QVERIFY(drag->property("active").toBool());
    QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier,
                        point + QPoint(70, 0));
    QTRY_VERIFY(b.layout()["zones"].toList()[0].toMap()["x"].toInt() > 0);
    b.undoEdit();
    QCOMPARE(b.layout()["zones"].toList()[0].toMap()["x"].toInt(), 0);
    QTest::qWait(50);
    tile = nullptr;
    for (auto *item : canvas->childItems())
      if (item->objectName() == "layoutZone0")
        tile = item;
    QVERIFY(tile);
    const auto corner =
        tile->mapToScene(QPointF(tile->width() - 8, tile->height() - 8))
            .toPoint();
    QTest::mousePress(win, Qt::LeftButton, Qt::NoModifier, corner);
    QTest::mouseMove(win, corner - QPoint(20, 20), 30);
    QTest::mouseMove(win, corner - QPoint(70, 70), 30);
    QTest::mouseRelease(win, Qt::LeftButton, Qt::NoModifier,
                        corner - QPoint(70, 70));
    QTRY_VERIFY(b.layout()["zones"].toList()[0].toMap()["width"].toInt() <
                5000);
    QTRY_VERIFY(b.layout()["zones"].toList()[0].toMap()["height"].toInt() <
                10000);
    b.undoEdit();
    QTest::keyClick(win, Qt::Key_Return, Qt::ControlModifier);
    QTRY_VERIFY(!b.busy());
    auto *dialog = win->findChild<QObject *>("layoutConfirmation");
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->property("opened").toBool());
    QCOMPARE(f.writes, 0);
    if (qEnvironmentVariableIsSet("HERMIT_TEST_CAPTURE")) {
      QTest::qWait(200);
      QVERIFY(
          win->grabWindow().save(qEnvironmentVariable("HERMIT_TEST_CAPTURE")));
    }
    QTest::keyClick(win, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
  }
};
int main(int argc, char **argv) {
  QApplication app(argc, argv);
  if (app.arguments().contains("--live-layout-smoke")) {
    QQuickWindow window;
    window.setTitle("Westfarthing layout test fixture");
    window.setFlags(Qt::Window | Qt::WindowDoesNotAcceptFocus);
    window.resize(360, 180);
    window.show();
    QTemporaryDir dir;
    WindowLayouts b(
        {dir.path(), qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE")},
        WorkspaceProfiles::run);
    int stage = 0;
    QString address, monitor;
    auto advance = [&] {
      if (b.busy())
        return;
      switch (stage) {
      case 0: {
        for (const auto &v : b.windows())
          if (v.toMap()["pid"].toLongLong() ==
              QCoreApplication::applicationPid()) {
            address = v.toMap()["address"].toString();
            for (const auto &m : b.monitors())
              if (m.toMap()["id"] == v.toMap()["monitor"])
                monitor = m.toMap()["name"].toString();
          }
        if (address.isEmpty() || monitor.isEmpty()) {
          app.exit(1);
          return;
        }
        stage = 1;
        b.preview(address, monitor, 0);
        break;
      }
      case 1:
        if (b.review().isEmpty()) {
          qWarning().noquote() << b.message();
          app.exit(1);
          return;
        }
        stage = 2;
        b.apply();
        break;
      case 2:
        if (!b.message().contains("verified")) {
          qWarning().noquote() << b.message();
          app.exit(1);
          return;
        }
        stage = 3;
        b.previewRestore();
        break;
      case 3:
        if (b.review().isEmpty()) {
          qWarning().noquote() << b.message();
          app.exit(1);
          return;
        }
        stage = 4;
        b.apply();
        break;
      case 4:
        qInfo().noquote() << "Fixture-only layout placement and restore:"
                          << b.message();
        window.close();
        app.exit(b.message().contains("restored") ? 0 : 1);
        break;
      }
    };
    QObject::connect(&b, &WindowLayouts::changed, &app, [&] {
      if (!b.busy())
        QTimer::singleShot(0, &app, advance);
    });
    QTimer::singleShot(1200, &b, &WindowLayouts::refresh);
    QTimer::singleShot(20000, &app, [&] { app.exit(1); });
    return app.exec();
  }
  LayoutTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "windowlayouts_tests.moc"
