#include "theme.h"
#include "translator.h"
#include "windowswitcher.h"
#include <QApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

namespace {
QVariantMap window(const QString &address, const QString &app, int ws = 1) {
  return {{"address", address},
          {"initialClass", app},
          {"title", "Notes " + address},
          {"pid", 424242},
          {"mapped", true},
          {"hidden", false},
          {"grouped", QVariantList{}},
          {"workspace", QVariantMap{{"id", ws}, {"name", QString::number(ws)}}},
          {"monitor", ws == 1 ? 0 : 1},
          {"focusHistoryID", 1}};
}
struct Fixture {
  QVariantList clients{window("0xabc", "Demo"), window("0xdef", "Demo", 2),
                       window("0x123", "Other")};
  QVariantMap active = clients[0].toMap();
  QStringList commands;
  bool fail = false, verify = true;
  WindowSwitcher::Runner runner() {
    return [this](const QString &program, const QStringList &args,
                  const auto &) -> WorkspaceProfiles::Reply {
      if (program != "hyprctl" || fail)
        return {false, "unavailable"};
      if (args == QStringList{"clients", "-j"})
        return {true,
                QJsonDocument(QJsonArray::fromVariantList(clients)).toJson()};
      if (args == QStringList{"activewindow", "-j"})
        return {true,
                QJsonDocument(QJsonObject::fromVariantMap(active)).toJson()};
      if (args.size() == 2 && args[0] == "eval") {
        commands << args[1];
        for (const auto &v : clients)
          if (verify &&
              args[1].contains("address:" + v.toMap()["address"].toString() +
                               "\""))
            active = v.toMap();
        return {true, "ok"};
      }
      return {false, "unexpected"};
    };
  }
};
} // namespace
class SwitcherTests : public QObject {
  Q_OBJECT
private slots:
  void scopesAndIdentity() {
    Fixture f;
    QCOMPARE(WindowSwitcher::candidates(f.clients, "Demo", f.active, 0).size(),
             2);
    QCOMPARE(WindowSwitcher::candidates(f.clients, "Demo", f.active, 1).size(),
             1);
    QCOMPARE(WindowSwitcher::candidates(f.clients, "Demo", f.active, 2).size(),
             1);
    QCOMPARE(WindowSwitcher::candidates(f.clients, "demo", f.active, 0).size(),
             0);
    auto w = f.active;
    w["grouped"] = QVariantList{"0xdef"};
    QVERIFY(!WindowSwitcher::eligible(w));
    w = f.active;
    w["hidden"] = true;
    QVERIFY(!WindowSwitcher::eligible(w));
    w = f.active;
    w["address"] = "0xabc\")evil";
    QVERIFY(!WindowSwitcher::eligible(w));
    w = f.active;
    w["pid"] = QCoreApplication::applicationPid();
    QVERIFY(!WindowSwitcher::eligible(w));
  }
  void cyclesBothDirectionsWithoutMoving() {
    Fixture f;
    f.clients << window("0xffff", "Demo");
    QVERIFY(!WindowSwitcher::cycle(f.runner(), 1, 0).contains("error"));
    QCOMPARE(f.active["address"].toString(), "0xdef");
    QVERIFY(!WindowSwitcher::cycle(f.runner(), -1, 0).contains("error"));
    QCOMPARE(f.active["address"].toString(), "0xabc");
    QVERIFY(!WindowSwitcher::cycle(f.runner(), -1, 0).contains("error"));
    QCOMPARE(f.active["address"].toString(), "0xffff");
    QCOMPARE(f.commands.size(), 3);
    for (const auto &code : f.commands)
      QVERIFY(code.startsWith("hl.dispatch(hl.dsp.focus({window=\"address:"));
    f.active = f.clients[1].toMap();
    QVERIFY(WindowSwitcher::cycle(f.runner(), 1, 1).contains("error"));
    QCOMPARE(f.commands.size(), 3);
  }
  void staleWindowAndVerificationFailure() {
    Fixture f;
    const auto expected = f.clients[1].toMap();
    auto changed = expected;
    changed["pid"] = 99;
    f.clients[1] = changed;
    auto cancel = std::make_shared<std::atomic_bool>(false);
    QVERIFY(WindowSwitcher::activate(f.runner(), expected, cancel)
                .contains("error"));
    QVERIFY(f.commands.isEmpty());
    f.clients[1] = expected;
    f.verify = false;
    QVERIFY(WindowSwitcher::activate(f.runner(), expected, cancel)["error"]
                .toString()
                .contains("verified"));
    QCOMPARE(f.commands.size(), 1);
    cancel->store(true);
    QVERIFY(WindowSwitcher::activate(f.runner(), expected, cancel)
                .contains("error"));
    QCOMPARE(f.commands.size(), 1);
  }
  void eventsAndReconnect() {
    Fixture f;
    QTemporaryDir dir;
    QLocalServer server;
    QVERIFY(server.listen(dir.filePath("events")));
    WindowSwitcher b(f.runner(), server.fullServerName());
    b.refresh();
    QTRY_VERIFY(!b.busy());
    QTRY_VERIFY(server.hasPendingConnections());
    auto *peer = server.nextPendingConnection();
    QCOMPARE(b.windows().size(), 2);
    f.clients.removeAt(1);
    peer->write("closewindow>>def\n");
    peer->flush();
    QTRY_COMPARE(b.windows().size(), 1);
    peer->disconnectFromServer();
    QTRY_VERIFY(b.message().contains("disconnected"));
    b.refresh();
    QTRY_VERIFY(!b.busy());
    QTRY_VERIFY(server.hasPendingConnections());
    delete server.nextPendingConnection();
    delete peer;
  }
  void realWindowKeyboard() {
    Fixture f;
    QTemporaryDir dir;
    WindowSwitcher b(f.runner(), {});
    Theme theme(dir.path(), nullptr, "/bin/true", dir.filePath("theme-events"));
    Translator translator(dir.filePath("language"));
    QQmlApplicationEngine engine;
    QStringList warnings;
    connect(&engine, &QQmlEngine::warnings, this,
            [&](const QList<QQmlError> &errors) {
              for (const auto &e : errors)
                warnings << e.toString();
            });
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("windowSwitcher", &b);
    engine.load(QUrl("qrc:/WindowSwitcher.qml"));
    QVERIFY(!engine.rootObjects().isEmpty());
    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QVERIFY(QTest::qWaitForWindowExposed(win));
    QTRY_VERIFY(!b.busy());
    QCOMPARE(b.windows().size(), 2);
    auto *list = win->findChild<QObject *>("switcherWindows");
    QVERIFY(list);
    QTest::keyClick(win, Qt::Key_N, Qt::ControlModifier);
    QCOMPARE(list->property("currentIndex").toInt(), 1);
    QTest::keyClick(win, Qt::Key_P, Qt::ControlModifier);
    QCOMPARE(list->property("currentIndex").toInt(), 0);
    QTest::keyClick(win, Qt::Key_N, Qt::ControlModifier);
    if (qEnvironmentVariableIsSet("SWIFT_TEST_CAPTURE")) {
      QTest::qWait(200);
      QVERIFY(
          win->grabWindow().save(qEnvironmentVariable("SWIFT_TEST_CAPTURE")));
    }
    QSignalSpy focused(&b, &WindowSwitcher::focused);
    QTest::keyClick(win, Qt::Key_Return);
    QTRY_COMPARE(focused.count(), 1);
    QCOMPARE(f.active["address"].toString(), "0xdef");
    QTRY_VERIFY(!win->isVisible());
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
  }
};
int main(int argc, char **argv) {
  QApplication app(argc, argv);
  if (app.arguments().contains("--live-fixtures")) {
    QQuickWindow first, second;
    first.setTitle("Swift test fixture A");
    second.setTitle("Swift test fixture B");
    first.resize(240, 140);
    second.resize(240, 140);
    first.show();
    second.show();
    QTimer::singleShot(12000, &app, &QCoreApplication::quit);
    return app.exec();
  }
  if (app.arguments().contains("--live-focus-smoke")) {
    auto cancel = std::make_shared<std::atomic_bool>(false);
    const auto before =
        WindowSwitcher::inspect(WorkspaceProfiles::run, cancel)["active"]
            .toMap();
    QProcess child;
    child.start(QCoreApplication::applicationFilePath(), {"--live-fixtures"});
    if (!child.waitForStarted(3000))
      return 1;
    QTimer::singleShot(1800, &app, [&] {
      const auto state =
          WindowSwitcher::inspect(WorkspaceProfiles::run, cancel);
      QVariantList fixtures;
      for (const auto &v : state["clients"].toList())
        if (v.toMap()["pid"].toLongLong() == child.processId())
          fixtures << v;
      bool ok = fixtures.size() == 2;
      auto check = [&](const QVariantMap &r) {
        if (r.contains("error"))
          qWarning().noquote() << r["error"].toString();
        return !r.contains("error");
      };
      if (ok)
        ok = check(WindowSwitcher::activate(WorkspaceProfiles::run,
                                            fixtures[0].toMap(), cancel));
      if (ok)
        ok = check(WindowSwitcher::cycle(WorkspaceProfiles::run, 1, 0));
      if (ok)
        ok = check(WindowSwitcher::cycle(WorkspaceProfiles::run, -1, 0));
      if (WindowSwitcher::eligible(before))
        WindowSwitcher::activate(WorkspaceProfiles::run, before, cancel);
      child.terminate();
      child.waitForFinished(3000);
      qInfo() << "Fixture-only forward/backward focus:" << ok;
      app.exit(ok ? 0 : 1);
    });
    return app.exec();
  }
  SwitcherTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "windowswitcher_tests.moc"
