#include <QtTest>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QTemporaryDir>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QQuickItem>
#include "desktopsettings.h"
#include "launcherconfig.h"
#include "portalfilepicker.h"
#include "theme.h"
#include "translator.h"

class DesktopSettingsTests : public QObject {
    Q_OBJECT
    static QQuickItem *item(QQuickItem *parent, const QString &name) {
        if (parent->objectName() == name) return parent;
        for (auto *child : parent->childItems()) if (auto *found = item(child, name)) return found;
        return nullptr;
    }
    static void put(const QString &path, const QByteArray &bytes) {
        QDir().mkpath(QFileInfo(path).absolutePath()); QFile f(path); QVERIFY(f.open(QIODevice::WriteOnly)); QCOMPARE(f.write(bytes), bytes.size());
    }
    static DesktopSettings::Paths paths(const QString &root) {
        return {root + "/stock", root + "/themes", root + "/current", root + "/config", root + "/state", root + "/store", root + "/apps", {root + "/system-apps"}};
    }
    static QJsonObject palette() {
        QJsonObject p{{"mode", "dark"}}; for (const auto &key : DesktopSettings::colorKeys()) p[key] = "#123456"; return p;
    }
    static QJsonObject settings() {
        return {{"font", "Test Mono"}, {"textSize",12}, {"corners","theme"}, {"barPosition","top"}, {"barBackground","none"},
            {"gapsIn",5}, {"gapsOut",10}, {"borderWidth",2}, {"noGaps",false}, {"filesShortcut",false},
            {"fileManager","folio.desktop"}, {"pdf","papers.desktop"}, {"video","mpv.desktop"}, {"image","omaview.desktop"},
            {"browser","chrome"}, {"terminal","foot"}, {"editor","code"}};
    }
    static DesktopSettings::Runner runner(const DesktopSettings::Paths &paths, QJsonObject &state, QStringList &writes, bool &failBar) {
        return [&, paths](const QString &program, const QStringList &args) -> DesktopSettings::Reply {
            auto reply = [](const QString &value) { return DesktopSettings::Reply{true, value.toUtf8(), {}}; };
            if (program == "omarchy") {
                if (args == QStringList{"font", "list"}) return reply("Test Mono\nOther Mono\n");
                if (args == QStringList{"font", "current"}) return reply(state["font"].toString());
                if (args.mid(0,2) == QStringList{"theme", "set"}) { writes << args.join(' '); put(paths.current + "/theme.name", args[2].toUtf8()); return reply(""); }
                QString key; int index = 2;
                if (args.mid(0,2) == QStringList{"font", "set"}) key = "font";
                if (args.mid(0,2) == QStringList{"bar", "position"}) key = "barPosition";
                if (args.mid(0,2) == QStringList{"bar", "background"}) key = "barBackground";
                if (args.mid(0,2) == QStringList{"hyprland", "corners"}) key = "corners";
                if (args.mid(0,3) == QStringList{"display", "text", "size"}) { key = "textSize"; index = 3; }
                if (args.value(0) == "default") key = args.value(1);
                if (key.isEmpty()) return {false, {}, "Unexpected command"};
                if (args.size() == index) return reply(key == "textSize" ? "text size: " + QString::number(state[key].toInt()) + " px" : state[key].toString());
                writes << args.join(' '); state[key] = key == "textSize" ? QJsonValue(args[index].toInt()) : QJsonValue(args[index]);
                if (key == "barBackground" && failBar) return {false, {}, "Simulated partial failure"};
                return reply("");
            }
            if (program == "xdg-mime") {
                const auto mime = args.last();
                const auto key = QMap<QString,QString>{{"inode/directory","fileManager"},{"application/pdf","pdf"},{"video/mp4","video"},{"image/png","image"}}.value(mime);
                if (args[0] == "query") return reply(state[key].toString());
                writes << args.join(' '); state[key] = args[1]; return reply("");
            }
            if (program == "hyprctl") {
                if (args.value(0) == "-j") {
                    const auto key = QMap<QString,QString>{{"general:gaps_in","gapsIn"},{"general:gaps_out","gapsOut"},{"general:border_size","borderWidth"}}.value(args.last());
                    return {true, QJsonDocument(QJsonObject{{"int",state[key]}}).toJson(), {}};
                }
                if (args.value(0) == "reload") {
                    writes << "reload";
                    QFile f(paths.config + "/hypr/looknfeel.lua"); const QString text = f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
                    for (const auto &pair : QList<QPair<QString,QString>>{{"gaps_in","gapsIn"},{"gaps_out","gapsOut"},{"border_size","borderWidth"}}) {
                        const auto match = QRegularExpression(pair.first + " = ([0-9]+)").match(text);
                        state[pair.second] = match.hasMatch() ? match.captured(1).toInt() : settings()[pair.second].toInt();
                    }
                }
                return reply("");
            }
            return {false, {}, "Unexpected program"};
        };
    }
private slots:
    void paletteValidationAndRoundtrip() {
        auto p = palette(); QVERIFY(DesktopSettings::validatePalette(p).isEmpty());
        QTemporaryDir dir; put(dir.path() + "/colors.toml", DesktopSettings::paletteToml(p));
        QString error; QCOMPARE(DesktopSettings::readPalette(dir.path() + "/colors.toml", error), p); QVERIFY(error.isEmpty());
        p["accent"] = "#123456\n"; QVERIFY(!DesktopSettings::validatePalette(p).isEmpty());
        p = palette(); p.remove("green"); QVERIFY(!DesktopSettings::validatePalette(p).isEmpty());
        put(dir.path() + "/colors.toml", "mode = \"dark\"\nmode = \"light\"\n");
        error.clear(); DesktopSettings::readPalette(dir.path() + "/colors.toml", error); QVERIFY(!error.isEmpty());
    }
    void themeCopyApplyRestoreAndConflict() {
        QTemporaryDir dir; const auto p = paths(dir.path());
        put(p.stockThemes + "/original/colors.toml", DesktopSettings::paletteToml(palette()));
        put(p.stockThemes + "/original/neovim.lua", "error('must not copy')");
        put(p.current + "/theme.name", "original\n");
        QStringList calls;
        DesktopSettings model(p, [&](const QString &program, const QStringList &args) {
            calls << program + " " + args.join(' ');
            if (args.mid(0,2) == QStringList{"theme", "set"}) put(p.current + "/theme.name", args[2].toUtf8());
            return DesktopSettings::Reply{true, {}, {}};
        });
        model.loadTheme("original"); QTRY_VERIFY(!model.busy()); QVERIFY(!model.dirty());
        model.setColor("accent", "#abcdef"); QVERIFY(model.dirty());
        model.previewApply(); QVERIFY(model.review().isEmpty());
        model.saveTheme("../bad"); QVERIFY(!model.busy());
        model.saveTheme("evening"); QTRY_VERIFY(!model.busy());
        QCOMPARE(model.themeName(), QString("bowerbird-evening")); QVERIFY(!model.dirty());
        QVERIFY(!QFileInfo::exists(p.userThemes + "/bowerbird-evening/neovim.lua"));
        QString error; QCOMPARE(DesktopSettings::readPalette(p.stockThemes + "/original/colors.toml", error), palette());
        model.saveTheme("evening"); QTRY_VERIFY(!model.busy()); QVERIFY(!model.message().isEmpty());
        model.previewApply(); QTRY_VERIFY(!model.busy()); QVERIFY(!model.review().isEmpty());
        QCOMPARE(calls.size(), 0); model.clearReview(); model.apply(); QVERIFY(!model.busy());
        model.previewApply(); QTRY_VERIFY(!model.busy()); model.apply(); QTRY_VERIFY(!model.busy());
        QCOMPARE(calls.size(), 1); QVERIFY(model.canRestore());
        model.previewRestore(); QTRY_VERIFY(!model.busy()); model.restore(); QTRY_VERIFY(!model.busy());
        QCOMPARE(calls.size(), 2); QVERIFY(!model.canRestore());
        model.previewApply(); QTRY_VERIFY(!model.busy()); put(p.current + "/theme.name", "external"); model.apply(); QTRY_VERIFY(!model.busy());
        QCOMPARE(calls.size(), 2); QVERIFY(model.message().contains("changed"));
    }
    void desktopTransactionAndPartialFailure() {
        QTemporaryDir dir; const auto p = paths(dir.path()); auto state = settings(); QStringList writes; bool failBar = false;
        put(p.stockThemes + "/original/colors.toml", DesktopSettings::paletteToml(palette())); put(p.current + "/theme.name", "original");
        put(p.config + "/hypr/looknfeel.lua", "-- user settings remain\n");
        DesktopSettings model(p, runner(p, state, writes, failBar));
        model.loadTheme("original"); QTRY_VERIFY(!model.busy()); model.refreshSettings(); QTRY_VERIFY(!model.busy());
        QVERIFY2(model.settingsReady(), qPrintable(model.message()));
        model.setSetting("gapsIn", 8); model.setSetting("barPosition", "bottom");
        model.previewApply(); QTRY_VERIFY(!model.busy()); QVERIFY2(!model.review().isEmpty(), qPrintable(model.message()));
        QVERIFY(writes.isEmpty()); model.apply(); QTRY_VERIFY(!model.busy()); QCOMPARE(state["gapsIn"].toInt(), 8); QCOMPARE(state["barPosition"].toString(), QString("bottom"));
        QVERIFY(model.canRestore());
        // Simulate a process exit after applying but before recording verification.
        QFile journal(p.store + "/restore.json"); QVERIFY(journal.open(QIODevice::ReadOnly));
        auto interrupted = QJsonDocument::fromJson(journal.readAll()).object(); journal.close();
        interrupted["pending"] = true; interrupted.remove("expected"); put(journal.fileName(), QJsonDocument(interrupted).toJson());
        model.previewRestore(); QTRY_VERIFY(!model.busy()); QVERIFY2(!model.review().isEmpty(), qPrintable(model.message()));
        model.restore(); QTRY_VERIFY(!model.busy()); QCOMPARE(state["gapsIn"].toInt(), 5); QCOMPARE(state["barPosition"].toString(), QString("top"));
        QFile f(p.config + "/hypr/looknfeel.lua"); QVERIFY(f.open(QIODevice::ReadOnly)); QCOMPARE(f.readAll(), QByteArray("-- user settings remain\n"));
        failBar = true; model.setSetting("barBackground", "opaque"); model.previewApply(); QTRY_VERIFY(!model.busy()); model.apply(); QTRY_VERIFY(!model.busy());
        QVERIFY(model.message().contains("failure")); QVERIFY(model.canRestore());
        failBar = false; model.previewRestore(); QTRY_VERIFY(!model.busy()); model.restore(); QTRY_VERIFY(!model.busy());
        QCOMPARE(state["barBackground"].toString(), QString("none")); QVERIFY(!model.canRestore());
    }
    void desktopValidationAndExternalEdit() {
        auto s = settings(); QString error;
        auto original = QByteArray("-- custom\n"); const auto edited = DesktopSettings::geometryConfig(original, s, error);
        QVERIFY(error.isEmpty()); QVERIFY(edited.startsWith(original));
        QCOMPARE(DesktopSettings::geometryConfig(edited, s, error), edited);
        s["textSize"] = 999; QVERIFY(!DesktopSettings::validateSettings(s).isEmpty());
        s = settings(); s["font"] = "bad\nfont"; QVERIFY(!DesktopSettings::validateSettings(s).isEmpty());
        s = settings(); s["surprise"] = "value"; QVERIFY(!DesktopSettings::validateSettings(s).isEmpty());
        DesktopSettings::geometryConfig("-- BEGIN WESTFARTHING BOWERBIRD\n", settings(), error); QVERIFY(!error.isEmpty());
    }
    void oversizedRestorePointCannotApply() {
        QTemporaryDir dir; const auto p = paths(dir.path()); auto state = settings(); QStringList writes; bool failBar = false;
        put(p.stockThemes + "/original/colors.toml", DesktopSettings::paletteToml(palette())); put(p.current + "/theme.name", "original");
        put(p.config + "/hypr/looknfeel.lua", QByteArray("-- ") + QByteArray(800000, 'x') + "\n");
        DesktopSettings model(p, runner(p, state, writes, failBar));
        model.loadTheme("original"); QTRY_VERIFY(!model.busy()); model.refreshSettings(); QTRY_VERIFY(!model.busy());
        model.setSetting("gapsIn", 8); model.previewApply(); QTRY_VERIFY(!model.busy()); QVERIFY(!model.review().isEmpty());
        model.apply(); QTRY_VERIFY(!model.busy()); QVERIFY(model.message().contains("too large")); QVERIFY(writes.isEmpty()); QVERIFY(!model.canRestore());
    }
    void launcherVisibilityAndSafeCreation() {
        QTemporaryDir dir; const auto p = paths(dir.path());
        const QByteArray source("[Desktop Entry]\nType=Application\nName=Example\nExec=/bin/true\n");
        put(p.appRoots[0] + "/example.desktop", source);
        QString error; auto plan = LauncherConfig::plan(p.apps, p.appRoots, {{"example.desktop",false}}, error);
        QVERIFY(error.isEmpty()); QCOMPARE(plan.size(), 1); QVERIFY(!QFileInfo::exists(p.apps + "/example.desktop"));
        QVERIFY(LauncherConfig::apply(p.apps, plan, false, error)); QVERIFY(LauncherConfig::matches(p.apps, plan, true));
        QFile original(p.appRoots[0] + "/example.desktop"); QVERIFY(original.open(QIODevice::ReadOnly)); QCOMPARE(original.readAll(), source);
        QVERIFY(LauncherConfig::apply(p.apps, plan, true, error)); QVERIFY(!QFileInfo::exists(p.apps + "/example.desktop"));
        QVERIFY(LauncherConfig::apply(p.apps, plan, false, error)); put(p.apps + "/example.desktop", source + "Comment=external\n");
        QVERIFY(!LauncherConfig::apply(p.apps, plan, true, error));
        error.clear(); LauncherConfig::plan(p.apps, p.appRoots, {{"../bad.desktop",false}}, error); QVERIFY(!error.isEmpty());
        error.clear(); QVERIFY(LauncherConfig::create(p.apps, "Example shortcut", "/bin/true", "\"a b\" \"$(touch never)\"", false, error));
        QVERIFY(!QFileInfo::exists(dir.path() + "/never"));
        const auto files = QDir(p.apps).entryList({"westfarthing-custom-*.desktop"}, QDir::Files); QCOMPARE(files.size(), 1);
        QFile custom(p.apps + "/" + files[0]); QVERIFY(custom.open(QIODevice::ReadOnly)); QVERIFY(custom.readAll().contains("Terminal=false"));
        QVERIFY(!LauncherConfig::create(p.apps, "bad\nExec=evil", "/bin/true", "", false, error));
    }

    void profileRoundtripImportAndNoOverwrite() {
        QTemporaryDir dir; const auto p = paths(dir.path()); auto state = settings(); QStringList writes; bool failBar = false;
        put(p.stockThemes + "/original/colors.toml", DesktopSettings::paletteToml(palette())); put(p.current + "/theme.name", "original");
        DesktopSettings model(p, runner(p, state, writes, failBar));
        model.loadTheme("original"); QTRY_VERIFY(!model.busy()); model.refreshSettings(); QTRY_VERIFY(!model.busy());
        model.setSetting("barPosition", "bottom"); model.saveProfile("work"); QTRY_VERIFY(!model.busy());
        QVERIFY2(model.profiles().contains("work"), qPrintable(model.message())); QVERIFY(writes.isEmpty());
        const auto source = QUrl::fromLocalFile(p.store + "/profiles/work.json");
        QVERIFY(DesktopSettings::checkProfile(source)["valid"].toBool());
        QProcess cli; auto environment = QProcessEnvironment::systemEnvironment(); environment.remove("DISPLAY"); environment.remove("WAYLAND_DISPLAY"); cli.setProcessEnvironment(environment);
        cli.start(QCoreApplication::applicationDirPath() + "/westfarthing", {"settings-check", "--json", "--", source.toLocalFile()});
        QVERIFY(cli.waitForFinished()); QCOMPARE(cli.exitCode(), 0); QVERIFY(QJsonDocument::fromJson(cli.readAllStandardOutput()).object()["valid"].toBool());
        model.setSetting("barPosition", "left"); model.saveProfile("work"); QTRY_VERIFY(!model.busy());
        QVERIFY(model.message().contains("exists"));
        model.duplicateProfile("work", "play"); QTRY_VERIFY(!model.busy()); QVERIFY(model.profiles().contains("play"));
        model.loadProfile("work"); QTRY_VERIFY(!model.busy()); QCOMPARE(model.settings()["barPosition"].toString(), QString("bottom")); QVERIFY(writes.isEmpty());
        QDir().mkpath(dir.path() + "/exports"); model.exportProfile("work", QUrl::fromLocalFile(dir.path() + "/exports")); QTRY_VERIFY(!model.busy());
        const auto files = QDir(dir.path() + "/exports").entryList({"*.json"}, QDir::Files); QCOMPARE(files.size(), 1);
        model.importProfile(QUrl::fromLocalFile(dir.path() + "/exports/" + files[0])); QTRY_VERIFY(!model.busy()); QCOMPARE(model.profiles().size(), 3);
        auto bad = DesktopSettings::checkProfile(source)["profile"].toObject(); bad["shellCommand"] = "touch /tmp/never";
        QVERIFY(!DesktopSettings::validateProfile(bad).isEmpty());
        bad.remove("shellCommand"); bad["visibility"] = QJsonObject{{"../evil.desktop",true}}; QVERIFY(!DesktopSettings::validateProfile(bad).isEmpty());
        model.removeProfile("play"); QTRY_VERIFY(!model.busy()); QVERIFY(!model.profiles().contains("play"));
    }
    void windowLoadsAndEditsWithoutApplying() {
        QTemporaryDir dir; const auto p = paths(dir.path()); auto state = settings(); QStringList writes; bool failBar = false;
        put(p.stockThemes + "/original/colors.toml", DesktopSettings::paletteToml(palette())); put(p.current + "/theme.name", "original");
        put(p.appRoots[0] + "/claude-code-url-handler.desktop", "[Desktop Entry]\nType=Application\nName=Claude Code URL Handler\nExec=/bin/true\nNoDisplay=true\n");
        put(p.appRoots[0] + "/westfarthing-cuttlefish.desktop", "[Desktop Entry]\nType=Application\nName=Cuttlefish\nExec=/bin/true\n");
        put(dir.path() + "/language", "en");
        DesktopSettings model(p, runner(p, state, writes, failBar));
        Theme theme(dir.path() + "/empty", nullptr, "/bin/false", dir.path() + "/no-socket");
        Translator translator(dir.path() + "/language"); PortalFilePicker importPicker, exportPicker;
        QQmlApplicationEngine engine; QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) { for (const auto &e : errors) warnings.append(e.toString()); });
        engine.rootContext()->setContextProperty("desktopSettings", &model);
        engine.rootContext()->setContextProperty("theme", &theme); engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("settingsImportPicker", &importPicker); engine.rootContext()->setContextProperty("settingsExportPicker", &exportPicker);
        engine.load(QUrl("qrc:/DesktopSettings.qml")); QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects()[0]); QVERIFY(window); QTRY_VERIFY(!model.busy());
        QTRY_VERIFY(item(window->contentItem(), "palette_accent")); auto *hex = item(window->contentItem(), "palette_accent");
        hex->forceActiveFocus(); QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier); for (const char key : QByteArray("#abcdef")) QTest::keyClick(window, key);
        QCOMPARE(model.palette()["accent"].toString(), QString("#abcdef")); model.discardEdits();
        QTest::keyClick(window, Qt::Key_2, Qt::ControlModifier); QTRY_VERIFY(!model.busy());
        model.setSetting("barPosition", "bottom");
        auto click = [window](QObject *object) {
            auto *item = qobject_cast<QQuickItem *>(object); QVERIFY(item);
            QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, item->mapToScene(QPointF(item->width()/2, item->height()/2)).toPoint());
        };
        click(item(window->contentItem(), "reviewSettings")); QTRY_VERIFY(!model.busy());
        auto *dialog = window->findChild<QObject *>("settingsConfirmation"); QVERIFY(dialog); QTRY_VERIFY(dialog->property("visible").toBool());
        QVERIFY(writes.isEmpty()); QVERIFY(QMetaObject::invokeMethod(dialog, "reject")); QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(model.review().isEmpty()); QVERIFY(writes.isEmpty());
        click(item(window->contentItem(), "reviewSettings")); QTRY_VERIFY(!model.busy()); QTRY_VERIFY(dialog->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(dialog, "accept")); QTRY_VERIFY(!model.busy()); QCOMPARE(state["barPosition"].toString(), QString("bottom"));
        QTRY_VERIFY(!dialog->property("visible").toBool()); click(item(window->contentItem(), "restoreSettings"));
        QTRY_VERIFY(!model.busy()); QTRY_VERIFY(dialog->property("visible").toBool()); QVERIFY(QMetaObject::invokeMethod(dialog, "accept")); QTRY_VERIFY(!model.busy());
        QCOMPARE(state["barPosition"].toString(), QString("top")); writes.clear();
        QTest::keyClick(window, Qt::Key_3, Qt::ControlModifier); QTRY_VERIFY(!model.busy());
        QTest::keyClick(window, Qt::Key_4, Qt::ControlModifier); QTRY_VERIFY(!model.busy());
        QTest::keyClick(window, Qt::Key_5, Qt::ControlModifier); QTRY_VERIFY(!model.busy());
        QVERIFY(!model.dirty());

        // Case-only HEX input, invalid/no-op setting updates, and same-value launcher toggles stay clean.
        model.setColor("accent", "  #123456  ");
        QVERIFY(!model.dirty());
        model.setSetting("barPosition", QVariant());
        model.setSetting("barPosition", "top");
        QVERIFY(!model.dirty());
        model.setLauncherVisible("westfarthing-cuttlefish.desktop", true);
        QVERIFY(!model.dirty());

        // Closing without changes never opens the discard prompt.
        auto *discardDialog = window->findChild<QObject *>("settingsDiscard");
        QVERIFY(discardDialog);
        QVERIFY(!discardDialog->property("visible").toBool());

        // Making a real edit, attempting to close, and choosing Discard clears dirty state for future reopens.
        model.setLauncherVisible("westfarthing-cuttlefish.desktop", false);
        QVERIFY(model.dirty());
        window->close();
        QTRY_VERIFY(discardDialog->property("visible").toBool());
        QVERIFY(QMetaObject::invokeMethod(discardDialog, "discarded"));
        QVERIFY(!model.dirty());
        window->show();
        QVERIFY(!window->property("allowClose").toBool());
        QVERIFY(!model.dirty());

        QVERIFY(writes.isEmpty()); QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        window->close();
    }

};
QTEST_MAIN(DesktopSettingsTests)
#include "desktopsettings_tests.moc"
