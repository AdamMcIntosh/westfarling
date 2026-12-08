#include "layoutgeometry.h"
#include "theme.h"
#include "translator.h"
#include "windowlayouts.h"
#include "windowpinning.h"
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

class PinningTests : public QObject {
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
          if (size.hasMatch() && pos.hasMatch()) {
            w["size"] = QVariantList{size.captured(1).toInt(),
                                     size.captured(2).toInt()};
            w["at"] =
                QVariantList{pos.captured(1).toInt(), pos.captured(2).toInt()};
          }
          if (args[1].contains("float({action=\"off\""))
            w["floating"] = false;
          if (args[1].contains("pin({action=\"off\""))
            w["pinned"] = false;
          if (args[1].contains("pin({action=\"on\""))
            w["pinned"] = true;
          return {true, "ok"};
        }
        return {false, "Unknown command"};
      };
    }
  };
private slots:
  void pinUnpinAndRestore() {
    Fixture f;
    WindowPinning b({f.dir.path(), "session"}, f.runner());
    b.preview("0xabc", true);
    QTRY_VERIFY(!b.busy());
    QVERIFY(!b.review().isEmpty());
    QCOMPARE(f.writes, 0);
    b.apply();
    QTRY_VERIFY(!b.busy());
    QVERIFY(f.w["pinned"].toBool());
    QVERIFY(f.w["floating"].toBool());
    QVERIFY(b.canRestore());
    if (!b.windows().isEmpty())
      QVERIFY(b.windows()[0].toMap()["pinned"].toBool());
    QVERIFY(b.message().contains("verified"));
    b.previewRestore();
    QTRY_VERIFY(!b.busy());
    QVERIFY(!b.review().isEmpty());
    b.apply();
    QTRY_VERIFY(!b.busy());
    QVERIFY(!f.w["pinned"].toBool());
    QVERIFY(!f.w["floating"].toBool());
    QVERIFY(b.message().contains("restored"));
    f.w["floating"] = true;
    f.w["pinned"] = true;
    b.preview("0xabc", false);
    QTRY_VERIFY(!b.busy());
    b.apply();
    QTRY_VERIFY(!b.busy());
    QVERIFY(!f.w["pinned"].toBool());
    QVERIFY(f.w["floating"].toBool());
    b.previewRestore();
    QTRY_VERIFY(!b.busy());
    b.apply();
    QTRY_VERIFY(!b.busy());
    QVERIFY(f.w["pinned"].toBool());
    QVERIFY(b.message().contains("restored"));
  }
  void staleWindowWorkspaceAndJournal() {
    Fixture f;
    WindowPinning b({f.dir.path(), "session"}, f.runner());
    b.preview("0xabc", true);
    QTRY_VERIFY(!b.busy());
    f.w["pid"] = 101;
    b.apply();
    QTRY_VERIFY(!b.busy());
    QCOMPARE(f.writes, 0);
    QVERIFY(b.message().contains("changed"));
    b.preview("0xabc", true);
    QTRY_VERIFY(!b.busy());
    f.m["activeWorkspace"] = QVariantMap{{"id", 2}};
    b.apply();
    QTRY_VERIFY(!b.busy());
    QCOMPARE(f.writes, 0);
    f.m["activeWorkspace"] = QVariantMap{{"id", 1}};
    b.preview("0xabc", true);
    QTRY_VERIFY(!b.busy());
    b.apply();
    QTRY_VERIFY(!b.busy());
    b.previewRestore();
    QTRY_VERIFY(!b.busy());
    QFile file(f.dir.filePath("previous.json"));
    QVERIFY(file.open(QIODevice::Append));
    file.write(" ");
    file.close();
    b.apply();
    QTRY_VERIFY(!b.busy());
    QCOMPARE(f.writes, 1);
    QVERIFY(b.message().contains("record changed"));
  }
  void partialFailureAndExpiredSession() {
    Fixture f;
    WindowPinning b({f.dir.path(), "session"}, f.runner());
    f.reject = true;
    b.preview("0xabc", true);
    QTRY_VERIFY(!b.busy());
    b.apply();
    QTRY_VERIFY(!b.busy());
    QVERIFY(b.canRestore());
    QVERIFY(b.message().contains("interrupted"));
    QVERIFY(f.w["floating"].toBool());
    f.reject = false;
    b.previewRestore();
    QTRY_VERIFY(!b.busy());
    b.apply();
    QTRY_VERIFY(!b.busy());
    QVERIFY(!f.w["floating"].toBool());
    WindowPinning other({f.dir.path(), "new-session"}, f.runner());
    QVERIFY(!other.canRestore());
    other.previewRestore();
    QTRY_VERIFY(!other.busy());
    QVERIFY(other.review().isEmpty());
    f.w["fullscreen"] = 1;
    b.preview("0xabc", true);
    QTRY_VERIFY(!b.busy());
    QVERIFY(b.review().isEmpty());
  }
  void realReviewNeverChangesUntilAccepted() {
    Fixture f;
    WindowPinning b({f.dir.path(), "session"}, f.runner());
    Theme theme(f.dir.path(), nullptr, "/bin/true", f.dir.filePath("events"));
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
    engine.rootContext()->setContextProperty("windowPinning", &b);
    engine.load(QUrl("qrc:/WindowPinning.qml"));
    QVERIFY(!engine.rootObjects().isEmpty());
    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QVERIFY(QTest::qWaitForWindowExposed(win));
    QTRY_VERIFY(!b.busy());
    QTest::keyClick(win, Qt::Key_P, Qt::ControlModifier);
    QTRY_VERIFY(!b.busy());
    auto *dialog = win->findChild<QObject *>("pinConfirmation");
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->property("opened").toBool());
    QCOMPARE(f.writes, 0);
    if (qEnvironmentVariableIsSet("PORCUPINE_TEST_CAPTURE")) {
      QTest::qWait(200);
      QVERIFY(win->grabWindow().save(
          qEnvironmentVariable("PORCUPINE_TEST_CAPTURE")));
    }
    QTest::keyClick(win, Qt::Key_Escape);
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QCOMPARE(f.writes, 0);
    QTest::keyClick(win, Qt::Key_P, Qt::ControlModifier);
    QTRY_VERIFY(dialog->property("opened").toBool());
    QVERIFY(QMetaObject::invokeMethod(dialog, "accept"));
    QTRY_VERIFY(!b.busy());
    QCOMPARE(f.writes, 1);
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
  }
};
int main(int argc, char **argv) {
  QApplication app(argc, argv);
  if (app.arguments().contains("--live-pinning-smoke")) {
    QQuickWindow window;
    window.setTitle("Porcupine test fixture");
    window.setFlags(Qt::Window | Qt::WindowDoesNotAcceptFocus);
    window.resize(360, 180);
    window.show();
    QTemporaryDir dir;
    WindowPinning b(
        {dir.path(), qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE")},
        WorkspaceProfiles::run);
    int stage = 0;
    auto advance = [&] {
      if (b.busy())
        return;
      switch (stage) {
      case 0: {
        QString address;
        for (const auto &v : b.windows())
          if (v.toMap()["pid"].toLongLong() ==
              QCoreApplication::applicationPid())
            address = v.toMap()["address"].toString();
        if (address.isEmpty()) {
          app.exit(1);
          return;
        }
        stage = 1;
        b.preview(address, true);
        break;
      }
      case 1:
      case 3:
        if (b.review().isEmpty()) {
          qWarning().noquote() << b.message();
          app.exit(1);
          return;
        }
        ++stage;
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
      case 4:
        qInfo().noquote() << "Fixture-only pin and restore:" << b.message();
        window.close();
        app.exit(b.message().contains("restored") ? 0 : 1);
        break;
      }
    };
    QObject::connect(&b, &WindowPinning::changed, &app, [&] {
      if (!b.busy())
        QTimer::singleShot(0, &app, advance);
    });
    QTimer::singleShot(1200, &b, &WindowPinning::refresh);
    QTimer::singleShot(20000, &app, [&] { app.exit(1); });
    return app.exec();
  }
  PinningTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "windowpinning_tests.moc"
