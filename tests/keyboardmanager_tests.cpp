#include "keyboardmanager.h"
#include "theme.h"
#include "translator.h"
#include <QApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

namespace {
QVariantMap defaults() {
  return {{"kb_layout", "us"},
          {"kb_variant", ""},
          {"kb_options", "omarchy:shift_caps_compose,grp:alts_toggle"},
          {"kb_model", ""},
          {"kb_rules", ""},
          {"repeat_rate", 40},
          {"repeat_delay", 250}};
}
void put(const QString &path, const QByteArray &bytes) {
  QFile f(path);
  QVERIFY(f.open(QIODevice::WriteOnly));
  QCOMPARE(f.write(bytes), bytes.size());
}
QByteArray get(const QString &path) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly))
    return {};
  return f.readAll();
}
struct Fixture {
  QTemporaryDir dir;
  QString input = dir.filePath("input.lua");
  QVariantMap active = defaults();
  int changes = 0, reloads = 0;
  bool compileWarning = false, failNextReload = false, syntaxError = false;
  Fixture() {
    put(input, "-- Personal keyboard settings\nlocal untouched = 42\n");
  }
  void parse(const QString &code) {
    for (const auto &key : KeyboardProfile::keys()) {
      const auto pattern =
          key.startsWith("repeat_") ? key + "=([0-9]+)" : key + "=\"([^\"]*)\"";
      const auto match = QRegularExpression(pattern).match(code);
      if (match.hasMatch())
        active[key] = key.startsWith("repeat_")
                          ? QVariant(match.captured(1).toInt())
                          : QVariant(match.captured(1));
    }
  }
  KeyboardManager::Runner runner() {
    return [this](const QString &program, const QStringList &args,
                  const auto &) -> WorkspaceProfiles::Reply {
      if (program == "xkbcli")
        return {true,
                {},
                compileWarning ? QByteArray("ERROR: option ignored")
                               : QByteArray()};
      if (program != "hyprctl")
        return {false, "unexpected command"};
      if (args.size() == 3 && args[0] == "-j") {
        const auto key = args[2].mid(6);
        const auto field = key.startsWith("repeat_") ? "int" : "str";
        return {true,
                QJsonDocument(
                    QJsonObject{{field, QJsonValue::fromVariant(active[key])}})
                    .toJson()};
      }
      if (args[0] == "eval") {
        ++changes;
        parse(args[1]);
        return {true, "ok"};
      }
      if (args[0] == "reload") {
        ++reloads;
        if (failNextReload) {
          failNextReload = false;
          return {false, "failed"};
        }
        active = defaults();
        parse(QString::fromUtf8(get(input)));
        return {true, "ok"};
      }
      if (args[0] == "configerrors")
        return {true,
                syntaxError ? QByteArray("invalid config") : QByteArray()};
      return {false, "unexpected arguments"};
    };
  }
};
} // namespace
class KeyboardTests : public QObject {
  Q_OBJECT
private slots:
  void validationAndBytePreservation() {
    auto settings = defaults();
    QVERIFY(KeyboardProfile::validate(settings).isEmpty());
    settings["kb_options"] = "x\");os.execute(\"bad\")";
    QVERIFY(!KeyboardProfile::validate(settings).isEmpty());
    QVERIFY(KeyboardProfile::lua(settings).isEmpty());
    settings = defaults();
    settings["repeat_rate"] = 0;
    QVERIFY(!KeyboardProfile::validate(settings).isEmpty());
    QString error;
    const QByteArray original("-- user\nlocal n = 42\n");
    auto merged = KeyboardProfile::merge(original, defaults(), error);
    QVERIFY(error.isEmpty());
    QVERIFY(merged.startsWith(original));
    QCOMPARE(KeyboardProfile::merge(merged, defaults(), error), merged);
    KeyboardProfile::merge(merged + "-- BEGIN WESTFARTHING WREN\n", defaults(),
                           error);
    QVERIFY(!error.isEmpty());
    Fixture f;
    f.compileWarning = true;
    QVERIFY(!KeyboardProfile::compile(defaults(), f.runner(),
                                      std::make_shared<std::atomic_bool>(false))
                 .isEmpty());
  }
  void trialTimeoutAndKeepRestore() {
    Fixture f;
    KeyboardManager b({f.dir.path(), f.input}, f.runner());
    b.refresh();
    QTRY_VERIFY(!b.busy());
    QVERIFY(!b.dirty());
    const auto original = get(f.input);
    b.capsMode(2);
    QVERIFY(b.settings()["kb_options"].toString().contains("grp:alts_toggle"));
    QVERIFY(!b.settings()["kb_options"].toString().contains("omarchy:"));
    b.preview();
    QTRY_VERIFY(!b.busy());
    QVERIFY(!b.review().isEmpty());
    QCOMPARE(f.changes, 0);
    b.test();
    QTRY_VERIFY(!b.busy());
    QVERIFY(b.trial());
    QCOMPARE(get(f.input), original);
    auto *timer = b.findChild<QTimer *>("keyboardTrialTimer");
    QVERIFY(timer);
    QCOMPARE(timer->interval(), 30000);
    timer->start(1);
    QTRY_VERIFY(!b.trial());
    QCOMPARE(f.active, defaults());
    QCOMPARE(get(f.input), original);
    b.preview();
    QTRY_VERIFY(!b.busy());
    b.test();
    QTRY_VERIFY(!b.busy());
    b.keep();
    QTRY_VERIFY(!b.busy());
    QVERIFY(!b.trial());
    QVERIFY(b.canRestore());
    QVERIFY(b.message().contains("verified"));
    QVERIFY(get(f.input).startsWith(original));
    QVERIFY(get(f.input).contains("caps:escape"));
    b.previewRestore();
    QTRY_VERIFY(!b.busy());
    b.test();
    QTRY_VERIFY(!b.busy());
    b.keep();
    QTRY_VERIFY(!b.busy());
    QCOMPARE(get(f.input), original);
    QCOMPARE(f.active, defaults());
  }
  void driftAndConcurrentTrial() {
    Fixture f;
    KeyboardManager b({f.dir.path(), f.input}, f.runner());
    b.refresh();
    QTRY_VERIFY(!b.busy());
    b.set("repeat_rate", 50);
    b.preview();
    QTRY_VERIFY(!b.busy());
    put(f.input, "-- external edit\n");
    b.test();
    QTRY_VERIFY(!b.busy());
    QVERIFY(!b.trial());
    QCOMPARE(f.changes, 0);
    b.preview();
    QTRY_VERIFY(!b.busy());
    b.test();
    QTRY_VERIFY(!b.busy());
    QVERIFY(b.trial());
    KeyboardManager second({f.dir.path(), f.input}, f.runner());
    second.refresh();
    QTRY_VERIFY(!second.busy());
    second.set("repeat_rate", 60);
    second.preview();
    QTRY_VERIFY(!second.busy());
    second.test();
    QTRY_VERIFY(!second.busy());
    QVERIFY(!second.trial());
    QVERIFY(second.message().contains("in progress"));
    const auto external = QByteArray("-- another edit\n");
    put(f.input, external);
    b.keep();
    QTRY_VERIFY(!b.busy());
    QTRY_VERIFY(!b.trial());
    QCOMPARE(get(f.input), external);
    QCOMPARE(f.active, defaults());
  }
  void failedReloadRollsBack() {
    Fixture f;
    const auto original = get(f.input);
    KeyboardManager b({f.dir.path(), f.input}, f.runner());
    b.refresh();
    QTRY_VERIFY(!b.busy());
    b.set("repeat_delay", 500);
    b.preview();
    QTRY_VERIFY(!b.busy());
    b.test();
    QTRY_VERIFY(!b.busy());
    f.failNextReload = true;
    b.keep();
    QTRY_VERIFY(!b.busy());
    QVERIFY(!b.trial());
    QCOMPARE(get(f.input), original);
    QCOMPARE(f.active, defaults());
    QVERIFY(b.message().contains("restored"));
  }
  void savedProfilesDoNotApply() {
    Fixture f;
    KeyboardManager b({f.dir.path(), f.input}, f.runner());
    b.refresh();
    QTRY_VERIFY(!b.busy());
    b.set("repeat_rate", 55);
    b.save("Writing");
    QVERIFY(!b.dirty());
    QCOMPARE(b.profiles().size(), 1);
    QCOMPARE(f.changes, 0);
    b.set("repeat_rate", 60);
    b.load(b.profiles()[0].toMap()["file"].toString());
    QCOMPARE(b.settings()["repeat_rate"].toInt(), 55);
    QVERIFY(!b.dirty());
    QCOMPARE(f.active, defaults());
  }
  void realEditorReviewAndRevert() {
    Fixture f;
    KeyboardManager b({f.dir.path(), f.input}, f.runner());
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
    engine.rootContext()->setContextProperty("keyboardManager", &b);
    engine.load(QUrl("qrc:/KeyboardManager.qml"));
    QVERIFY(!engine.rootObjects().isEmpty());
    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QVERIFY(QTest::qWaitForWindowExposed(win));
    QTRY_VERIFY(!b.busy());
    auto *field = win->findChild<QObject *>("keyboardLayouts");
    QVERIFY(field);
    QVERIFY(QMetaObject::invokeMethod(field, "forceActiveFocus"));
    QTest::keyClick(win, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClick(win, Qt::Key_D);
    QTest::keyClick(win, Qt::Key_K);
    QCOMPARE(b.settings()["kb_layout"].toString(), "dk");
    QTest::keyClick(win, Qt::Key_Return, Qt::ControlModifier);
    QTRY_VERIFY(!b.busy());
    auto *dialog = win->findChild<QObject *>("keyboardConfirmation");
    QVERIFY(dialog);
    QTRY_VERIFY(dialog->property("opened").toBool());
    QCOMPARE(f.changes, 0);
    if (qEnvironmentVariableIsSet("WREN_TEST_CAPTURE")) {
      QTest::qWait(200);
      QVERIFY(
          win->grabWindow().save(qEnvironmentVariable("WREN_TEST_CAPTURE")));
    }
    QVERIFY(QMetaObject::invokeMethod(dialog, "accept"));
    QTRY_VERIFY(b.trial());
    QTRY_VERIFY(!dialog->property("visible").toBool());
    QTest::keyClick(win, Qt::Key_W, Qt::ControlModifier);
    QTRY_VERIFY(!b.trial());
    QCOMPARE(f.active, defaults());
    QVERIFY(win->isVisible());
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
  }
};
int main(int argc, char **argv) {
  QApplication app(argc, argv);
  if (app.arguments().contains("--native-compile-smoke")) {
    const auto cancel = std::make_shared<std::atomic_bool>(false);
    auto good = defaults();
    auto bad = good;
    bad["kb_options"] = "nonexistent:bogus";
    const auto goodError =
        KeyboardProfile::compile(good, WorkspaceProfiles::run, cancel);
    const auto badError =
        KeyboardProfile::compile(bad, WorkspaceProfiles::run, cancel);
    qInfo() << "Native XKB validation:" << goodError.isEmpty()
            << "ignored-option rejection:" << !badError.isEmpty();
    return goodError.isEmpty() && !badError.isEmpty() ? 0 : 1;
  }
  KeyboardTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "keyboardmanager_tests.moc"
