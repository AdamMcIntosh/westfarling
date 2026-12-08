#include "backend.h"
#include "suiteregistry.h"
#include "translator.h"
#include "tray.h"
#include <QApplication>
#include <QIcon>
#include <QJsonDocument>
#include <QProcess>
#include <QSet>
#include <QTemporaryDir>
#include <QtTest>

class SuiteRegistryTests : public QObject {
  Q_OBJECT
private slots:
  void sessionReadinessSeparatesExecutablesFromSessionState() {
    QMap<QString, QString> envVars{
        {"XDG_RUNTIME_DIR", "/run/user/1000"},
        {"WAYLAND_DISPLAY", "wayland-1"},
        {"HYPRLAND_INSTANCE_SIGNATURE", "sig123"},
        {"OMARCHY_OCR_LANGS", "eng+dan"},
    };
    QSet<QString> existingPaths{
        "/run/user/1000/wayland-1",
        "/run/user/1000/pipewire-0",
        "/run/user/1000/systemd/private",
    };

    SuiteEnvironment env;
    env.findExecutable = [](const QString &prog) {
      return "/usr/bin/" + prog;
    };
    env.pathExists = [&](const QString &p) {
      return existingPaths.contains(p);
    };
    env.envVar = [&](const QString &k) { return envVars.value(k); };
    env.ocrLanguages = []() { return QStringList{"eng"}; };
    env.sessionBusConnected = true;
    env.desktopPortalAvailable = false;

    const auto report = SuiteRegistry::report(env);
    const auto session = report["session"].toObject();
    QVERIFY(session["wayland"].toBool());
    QVERIFY(!session["hyprland"].toBool());
    QVERIFY(!session["desktopPortal"].toBool());
    QVERIFY(session["pipewire"].toBool());
    QVERIFY(!session["ocrReady"].toBool());
    QCOMPARE(session["ocrMissingLanguages"].toArray().first().toString(),
             QString("dan"));

    QMap<QString, QJsonObject> byId;
    for (const auto &v : report["tools"].toArray()) {
      const auto obj = v.toObject();
      byId.insert(obj["id"].toString(), obj);
    }
    QCOMPARE(byId.size(), 30);

    // Executables exist, yet session checks catch missing Hyprland socket,
    // missing portal, and missing Danish OCR traineddata.
    QVERIFY(byId["window-switcher"]["executablesAvailable"].toBool());
    QVERIFY(!byId["window-switcher"]["ready"].toBool());
    QVERIFY(byId["window-switcher"]["sessionIssues"]
                .toArray()
                .contains(QString("hyprland-session")));

    QVERIFY(byId["presentation-tools"]["executablesAvailable"].toBool());
    QVERIFY(!byId["presentation-tools"]["ready"].toBool());
    QVERIFY(byId["presentation-tools"]["sessionIssues"]
                .toArray()
                .contains(QString("desktop-portal")));

    QVERIFY(byId["text-extractor"]["executablesAvailable"].toBool());
    QVERIFY(!byId["text-extractor"]["ready"].toBool());
    QVERIFY(byId["text-extractor"]["sessionIssues"]
                .toArray()
                .contains(QString("ocr-language-data")));

    // Satisfying Hyprland socket, portal, and OCR language makes them ready.
    existingPaths.insert("/run/user/1000/hypr/sig123/.socket.sock");
    env.desktopPortalAvailable = true;
    env.ocrLanguages = []() { return QStringList{"eng", "dan"}; };
    const auto readyCatalog = SuiteRegistry::catalog(env);
    for (const auto &v : readyCatalog) {
      const auto obj = v.toObject();
      QVERIFY2(obj["ready"].toBool(),
               qPrintable(obj["id"].toString() + " was not ready"));
    }
  }

  void trayGroupsToolsIntoCategoriesPreservingActionsAndOwl() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    Translator translator(dir.filePath("language"));
    Backend backend(nullptr, "org.westfarthing.MissingIdle");
    Tray tray(backend, translator);

    const QStringList expectedMenus{
        "menu-clipboard-text", "menu-files",    "menu-windows",
        "menu-input",          "menu-displays", "menu-system-settings"};
    for (const auto &menuName : expectedMenus) {
      auto *sub = tray.menu().findChild<QMenu *>(menuName);
      QVERIFY2(sub, qPrintable("missing submenu: " + menuName));
      QVERIFY(!sub->actions().isEmpty());
    }

    const QStringList sampleIds{
        "color-picker",       "text-extractor",     "clipboard-tools",
        "accent-picker",      "quick-preview",      "bulk-rename",
        "app-launcher",       "window-layouts",     "shortcut-guide",
        "mouse-utilities",    "cross-computer-input",
        "keyboard-manager",   "presentation-tools", "crop-preview",
        "screen-ruler",       "monitor-profiles",   "desktop-settings",
        "environment-profiles", "hosts-editor"};
    for (const auto &id : sampleIds) {
      QVERIFY2(tray.menu().findChild<QAction *>(id),
               qPrintable("missing tray action: " + id));
    }
  }

  void headlessToolsCliOutputsValidJsonAndPreservesLegacyList() {
    const QString bin =
        QCoreApplication::applicationDirPath() + "/westfarthing";

    QProcess toolsProc;
    toolsProc.start(bin, {"tools", "--json"});
    QVERIFY(toolsProc.waitForFinished(5000));
    QCOMPARE(toolsProc.exitCode(), 0);
    const auto doc = QJsonDocument::fromJson(toolsProc.readAllStandardOutput());
    QVERIFY(doc.isObject());
    QVERIFY(doc.object().contains("session"));
    QCOMPARE(doc.object()["tools"].toArray().size(), 30);

    QProcess legacyProc;
    legacyProc.start(bin, {"list", "--json"});
    QVERIFY(legacyProc.waitForFinished(5000));
    QCOMPARE(legacyProc.exitCode(), 0);
    const auto legacyDoc =
        QJsonDocument::fromJson(legacyProc.readAllStandardOutput());
    QCOMPARE(legacyDoc.array().size(), 4);
  }

  void everyToolDesktopEntryShipsRenderableSvgIcon() {
    QVERIFY(!QIcon(":/westfarthing.svg").pixmap(64, 64).isNull());
    int checked = 0;
    for (const auto &def : SuiteRegistry::definitions()) {
      if (def.desktopId.isEmpty())
        continue;
      const QString res = ":/icons/" + def.desktopId + ".svg";
      QVERIFY2(QFile::exists(res), qPrintable("missing qrc icon: " + res));
      const QPixmap px = QIcon(res).pixmap(64, 64);
      QVERIFY2(!px.isNull(), qPrintable("failed to render SVG: " + res));
      ++checked;
    }
    QCOMPARE(checked, 29);
  }
};

QTEST_MAIN(SuiteRegistryTests)
#include "suiteregistry_tests.moc"
