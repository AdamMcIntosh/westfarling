#include "crosscomputerinput.h"
#include "theme.h"
#include "translator.h"
#include <QApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSet>
#include <QTemporaryDir>
#include <QtTest>

namespace {
const QString kValidFpRaw = QStringLiteral(
    "A1B2C3D4E5F60718293A4B5C6D7E8F90112233445566778899AABBCCDDEEFF00");
const QString kValidFpColon = QStringLiteral(
    "a1:b2:c3:d4:e5:f6:07:18:29:3a:4b:5c:6d:7e:8f:90:"
    "11:22:33:44:55:66:77:88:99:aa:bb:cc:dd:ee:ff:00");
const QString kDiscoveredFp = QStringLiteral(
    "de:ad:be:ef:00:11:22:33:44:55:66:77:88:99:aa:bb:"
    "cc:dd:ee:ff:01:23:45:67:89:ab:cd:ef:fe:dc:ba:98");

QQuickItem *findItem(QQuickItem *from, const QString &name) {
  if (!from)
    return nullptr;
  if (from->objectName() == name)
    return from;
  for (auto *child : from->childItems()) {
    if (auto *found = findItem(child, name))
      return found;
  }
  return nullptr;
}

QString writeFakeLanMouse(const QTemporaryDir &dir) {
  const QString scriptPath = dir.filePath("lan-mouse");
  QFile script(scriptPath);
  if (!script.open(QIODevice::WriteOnly))
    return {};
  const QByteArray body =
      "#!/bin/sh\n"
      "count_file=\"$FAKE_COUNT_FILE\"\n"
      "if [ -n \"$count_file\" ]; then\n"
      "  c=0\n"
      "  [ -f \"$count_file\" ] && c=$(cat \"$count_file\")\n"
      "  echo $((c + 1)) > \"$count_file\"\n"
      "fi\n"
      "if [ \"$1\" != \"--daemon\" ] || [ \"$2\" != \"--config\" ] || [ ! -f \"$3\" ]; then\n"
      "  echo \"bad args: $*\" >&2\n"
      "  exit 2\n"
      "fi\n"
      "echo \"lan-mouse listening on DTLS UDP\"\n"
      "echo \"peer certificate sha256 fingerprint: " +
      kDiscoveredFp.toUtf8() +
      "\"\n"
      "if [ \"$FAKE_EXIT_CODE\" != \"\" ]; then\n"
      "  exit \"$FAKE_EXIT_CODE\"\n"
      "fi\n"
      "trap 'exit 0' TERM INT\n"
      "while :; do sleep 0.1; done\n";
  script.write(body);
  script.close();
  QFile::setPermissions(scriptPath, QFile::ReadOwner | QFile::WriteOwner |
                                        QFile::ExeOwner | QFile::ReadGroup |
                                        QFile::ExeGroup);
  return scriptPath;
}
} // namespace

class CrossComputerInputTests : public QObject {
  Q_OBJECT
private slots:
  void validationNormalizesFingerprintsAndGuardsEdgesAndPersistence() {
    bool ok = false;
    QCOMPARE(CrossComputerInput::normalizeFingerprint(kValidFpRaw, &ok),
             kValidFpColon);
    QVERIFY(ok);
    QCOMPARE(CrossComputerInput::normalizeFingerprint("  ", &ok), QString());
    QVERIFY(ok);
    QCOMPARE(CrossComputerInput::normalizeFingerprint("deadbeef", &ok),
             QString());
    QVERIFY(!ok);
    QCOMPARE(CrossComputerInput::normalizeFingerprint(
                 QString(64, QLatin1Char('z')), &ok),
             QString());
    QVERIFY(!ok);

    QVERIFY(CrossComputerInput::validHostOrIp("studio-laptop.local"));
    QVERIFY(CrossComputerInput::validHostOrIp("192.168.1.42"));
    QVERIFY(CrossComputerInput::validHostOrIp("fe80::1"));
    QVERIFY(!CrossComputerInput::validHostOrIp("bad host"));
    QVERIFY(!CrossComputerInput::validHostOrIp("-leading-hyphen"));
    QVERIFY(!CrossComputerInput::validHostOrIp("host\"inject"));

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString cfgPath = dir.filePath("albatross.json");
    const QString tomlPath = dir.filePath("runtime.toml");

    CrossComputerInput input(
        nullptr, cfgPath, tomlPath,
        [](const QString &p) {
          return p == "lan-mouse" ? QStringLiteral("/usr/bin/lan-mouse")
                                  : QString();
        },
        [](const QString &) { return true; },
        [](const QString &k) {
          if (k == "XDG_RUNTIME_DIR")
            return QStringLiteral("/run/user/1000");
          if (k == "WAYLAND_DISPLAY")
            return QStringLiteral("wayland-1");
          if (k == "HYPRLAND_INSTANCE_SIGNATURE")
            return QStringLiteral("sig");
          return QString();
        });

    input.setListenPort(4545);
    input.setReleasePreset(1);
    input.addPeer();
    input.setPeerField(0, "name", "Desk \"Main\"");
    input.setPeerField(0, "position", "right");
    input.setPeerField(0, "hostname", "desk-main.local");
    input.setPeerField(0, "ips", "192.168.1.10, 10.0.0.10");

    // Unpinned active peer is rejected unless temporary pairing discovery is on.
    QString err;
    QVERIFY(!input.validateConfiguration(true, &err));
    QVERIFY(err.contains("SHA-256"));

    input.setAllowUnverifiedPairing(true);
    QVERIFY(input.validateConfiguration(true, &err));

    // Pinning fingerprint normalizes hex and turns off unverified pairing.
    input.pinFingerprint(0, kValidFpRaw);
    QVERIFY(!input.allowUnverifiedPairing());

    // Duplicate active screen edge is rejected; disabled peer on same edge is allowed.
    input.addPeer();
    input.setPeerField(1, "position", "right");
    input.setPeerField(1, "hostname", "192.168.1.11");
    input.setPeerField(1, "fingerprint", kDiscoveredFp);
    QVERIFY(!input.validateConfiguration(true, &err));
    QVERIFY(err.contains("right"));

    input.setPeerField(1, "enabled", false);
    QString toml;
    QVERIFY2(input.validateConfiguration(true, &err, &toml), qPrintable(err));
    QVERIFY(toml.contains("port = 4545"));
    QVERIFY(toml.contains("KeyLeftCtrl"));
    QVERIFY(toml.contains("hostname = \"desk-main.local\""));
    QVERIFY(toml.contains("ips = [\"192.168.1.10\", \"10.0.0.10\"]"));
    QVERIFY(toml.contains("[authorized_fingerprints]"));
    QVERIFY(toml.contains("\"" + kValidFpColon + "\" = \"Desk \\\"Main\\\"\""));

    // Save writes 0600 JSON and never persists allowUnverifiedPairing = true.
    input.setAllowUnverifiedPairing(true);
    QVERIFY(input.save());
    QVERIFY(!input.dirty());
    const auto perms = QFileInfo(cfgPath).permissions();
    QVERIFY(perms.testFlag(QFileDevice::ReadOwner));
    QVERIFY(perms.testFlag(QFileDevice::WriteOwner));
    QVERIFY(!perms.testFlag(QFileDevice::ReadOther));

    input.reload();
    QVERIFY(!input.allowUnverifiedPairing());
    QCOMPARE(input.listenPort(), 4545);
    QCOMPARE(input.releasePreset(), 1);
    QCOMPARE(input.peers().size(), 2);
  }

  void supervisedProcessCapturesFingerprintsReconnectsAndHandlesExit() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString fakeBin = writeFakeLanMouse(dir);
    QVERIFY(!fakeBin.isEmpty());
    const QString countFile = dir.filePath("invocations.txt");
    qputenv("FAKE_COUNT_FILE", countFile.toUtf8());
    qunsetenv("FAKE_EXIT_CODE");

    const QString cfgPath = dir.filePath("albatross.json");
    const QString tomlPath = dir.filePath("albatross-lan-mouse.toml");

    CrossComputerInput input(
        nullptr, cfgPath, tomlPath,
        [&](const QString &p) { return p == "lan-mouse" ? fakeBin : QString(); },
        [](const QString &) { return true; },
        [](const QString &k) {
          if (k == "XDG_RUNTIME_DIR")
            return QStringLiteral("/run/user/1000");
          if (k == "WAYLAND_DISPLAY")
            return QStringLiteral("wayland-1");
          if (k == "HYPRLAND_INSTANCE_SIGNATURE")
            return QStringLiteral("sig");
          return QString();
        });

    input.addPeer();
    input.setPeerField(0, "name", "Laptop");
    input.setPeerField(0, "hostname", "192.168.1.50");
    input.setAllowUnverifiedPairing(true);

    QVERIFY(input.previewStart());
    QVERIFY(input.review().contains("WARNING"));

    QVERIFY(input.startSession());
    QTRY_VERIFY(input.running());
    QTRY_VERIFY(input.discoveredFingerprints().contains(kDiscoveredFp));

    // Pin discovered fingerprint and reconnect so runtime TOML pins it.
    input.pinFingerprint(0, kDiscoveredFp);
    QVERIFY(!input.allowUnverifiedPairing());
    QVERIFY(input.reconnectSession());
    QTRY_VERIFY(input.running());

    QTRY_VERIFY([&]() {
      QFile countIn(countFile);
      return countIn.open(QIODevice::ReadOnly) &&
             countIn.readAll().trimmed().toInt() == 2;
    }());

    QFile runtimeToml(tomlPath);
    QVERIFY(runtimeToml.open(QIODevice::ReadOnly));
    const QByteArray tomlBytes = runtimeToml.readAll();
    runtimeToml.close();
    QVERIFY(tomlBytes.contains(kDiscoveredFp.toUtf8()));

    input.stopSession();
    QTRY_VERIFY(!input.running());
    QVERIFY(input.message().contains("Disconnected"));

    // Unexpected non-zero exit resets running state and reports exit code.
    qputenv("FAKE_EXIT_CODE", "7");
    QVERIFY(input.startSession());
    QTRY_VERIFY(!input.running() && !input.starting());
    QTRY_VERIFY(input.message().contains("7"));
    qunsetenv("FAKE_EXIT_CODE");
    qunsetenv("FAKE_COUNT_FILE");
  }

  void realWindowConfiguresPeerReviewsAndSupervisesSession() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString fakeBin = writeFakeLanMouse(dir);
    QVERIFY(!fakeBin.isEmpty());

    CrossComputerInput input(
        nullptr, dir.filePath("albatross.json"), dir.filePath("runtime.toml"),
        [&](const QString &p) { return p == "lan-mouse" ? fakeBin : QString(); },
        [](const QString &) { return true; },
        [](const QString &k) {
          if (k == "XDG_RUNTIME_DIR")
            return QStringLiteral("/run/user/1000");
          if (k == "WAYLAND_DISPLAY")
            return QStringLiteral("wayland-1");
          if (k == "HYPRLAND_INSTANCE_SIGNATURE")
            return QStringLiteral("sig");
          return QString();
        });

    Theme theme(dir.path(), nullptr, "/bin/true", dir.filePath("events"));
    Translator translator(dir.filePath("language"));

    QQmlApplicationEngine engine;
    QStringList warnings;
    connect(&engine, &QQmlEngine::warnings, this,
            [&](const QList<QQmlError> &errors) {
              for (const auto &e : errors)
                warnings << e.toString();
            });
    engine.rootContext()->setContextProperty("crossComputerInput", &input);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.load(QUrl("qrc:/CrossComputerInput.qml"));
    QVERIFY(!engine.rootObjects().isEmpty());

    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QVERIFY(QTest::qWaitForWindowExposed(win));

    auto *emptyAdd = findItem(win->contentItem(), "emptyAddPeerButton");
    QVERIFY(emptyAdd && emptyAdd->isVisible());
    QMetaObject::invokeMethod(emptyAdd, "clicked");
    QCOMPARE(input.peers().size(), 1);

    input.setPeerField(0, "name", "Studio Mini");
    input.setPeerField(0, "hostname", "studio-mini.local");
    input.setPeerField(0, "fingerprint", kValidFpColon);

    auto *tomlArea = findItem(win->contentItem(), "tomlPreviewArea");
    QVERIFY(tomlArea);
    QTRY_VERIFY(tomlArea->property("text").toString().contains("studio-mini.local"));

    auto *startBtn = findItem(win->contentItem(), "startInputShareButton");
    QVERIFY(startBtn);
    QMetaObject::invokeMethod(startBtn, "clicked");

    auto *confirm = win->findChild<QObject *>("albatrossConfirmation");
    QVERIFY(confirm);
    QTRY_VERIFY(confirm->property("opened").toBool());
    QMetaObject::invokeMethod(confirm, "accept");

    QTRY_VERIFY(input.running());
    QTRY_VERIFY(input.discoveredFingerprints().contains(kDiscoveredFp));

    auto *stopBtn = findItem(win->contentItem(), "stopInputShareButton");
    QVERIFY(stopBtn && stopBtn->isVisible());
    QMetaObject::invokeMethod(stopBtn, "clicked");
    QTRY_VERIFY(!input.running());

    auto *saveBtn = findItem(win->contentItem(), "saveInputShareButton");
    QVERIFY(saveBtn);
    QMetaObject::invokeMethod(saveBtn, "clicked");
    QVERIFY(!input.dirty());

    if (qEnvironmentVariableIsSet("ALBATROSS_TEST_CAPTURE")) {
      QTest::qWait(100);
      QVERIFY(win->grabWindow().save(
          qEnvironmentVariable("ALBATROSS_TEST_CAPTURE")));
    }

    win->close();
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
  }

  void headlessInputShareCheckCliWorksWithoutDisplay() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString bin =
        QCoreApplication::applicationDirPath() + "/westfarthing";

    const QString validCfg = dir.filePath("valid.json");
    {
      QFile f(validCfg);
      QVERIFY(f.open(QIODevice::WriteOnly));
      const QJsonObject root{
          {"version", 1},
          {"listenPort", 4242},
          {"releasePreset", 0},
          {"peers",
           QJsonArray{QJsonObject{{"name", "Peer A"},
                                  {"position", "left"},
                                  {"hostname", "192.168.1.20"},
                                  {"port", 4242},
                                  {"fingerprint", kValidFpColon},
                                  {"enabled", true}}}},
      };
      f.write(QJsonDocument(root).toJson());
    }

    // With fake lan-mouse in PATH and no DISPLAY/WAYLAND_DISPLAY, CLI succeeds headlessly.
    QVERIFY(!writeFakeLanMouse(dir).isEmpty());
    QProcess proc;
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.remove("DISPLAY");
    env.remove("WAYLAND_DISPLAY");
    env.insert("PATH", dir.path() + ":" + env.value("PATH"));
    proc.setProcessEnvironment(env);
    proc.start(bin, {"input-share-check", "--json", "--config", validCfg});
    QVERIFY(proc.waitForFinished(5000));
    QCOMPARE(proc.exitCode(), 0);
    const auto doc = QJsonDocument::fromJson(proc.readAllStandardOutput());
    QVERIFY(doc.isObject());
    QVERIFY(doc.object()["valid"].toBool());
    QVERIFY(doc.object()["providerAvailable"].toBool());
    QVERIFY(doc.object()["profileValid"].toBool());
    QCOMPARE(doc.object()["activePeerCount"].toInt(), 1);
  }
};

QTEST_MAIN(CrossComputerInputTests)
#include "crosscomputerinput_tests.moc"
