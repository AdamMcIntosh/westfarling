#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QJsonDocument>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QQuickItem>
#include "environmentprofiles.h"
#include "portalfilepicker.h"
#include "theme.h"
#include "translator.h"

class EnvironmentProfilesTests : public QObject {
    Q_OBJECT
    static void put(const QString &path, const QByteArray &bytes) {
        QFile f(path); QVERIFY(f.open(QIODevice::WriteOnly)); QCOMPARE(f.write(bytes), bytes.size());
    }
    static QVariantMap profile() {
        return {{"schema", 1}, {"name", "project-dev"}, {"program", "/bin/sh"}, {"directory", ""}, {"arguments", ""}, {"variables", "MODE=development\nEMPTY=\nunset REMOVE"}};
    }
    static void fill(EnvironmentProfiles &p) {
        const auto values = profile();
        for (auto it = values.cbegin(); it != values.cend(); ++it) if (it.key() != "schema") p.setField(it.key(), it.value().toString());
    }
    static QQuickItem *item(QQuickItem *parent, const QString &name) {
        if (parent->objectName() == name) return parent;
        for (auto *child : parent->childItems()) if (auto *found = item(child, name)) return found;
        return nullptr;
    }
private slots:
    void validation() {
        auto p = profile(); QVERIFY(EnvironmentProfiles::validate(p).isEmpty());
        p["variables"] = "A=x\nA=y"; QVERIFY(!EnvironmentProfiles::validate(p).isEmpty());
        p["variables"] = "export A=x"; QVERIFY(!EnvironmentProfiles::validate(p).isEmpty());
        p["variables"] = "unset BAD=1"; QVERIFY(!EnvironmentProfiles::validate(p).isEmpty());
        p["variables"] = "A="; QVERIFY(EnvironmentProfiles::validate(p).isEmpty());
        p["directory"] = "relative"; QVERIFY(!EnvironmentProfiles::validate(p).isEmpty());
        p = profile(); p["schema"] = true; QVERIFY(!EnvironmentProfiles::validate(p).isEmpty());
        p = profile(); p["extra"] = "ignored?"; QVERIFY(!EnvironmentProfiles::validate(p).isEmpty());
        p = profile(); p["name"] = "../escape"; QVERIFY(!EnvironmentProfiles::validate(p).isEmpty());
        p = profile(); p["variables"] = QString(70000, 'a'); QVERIFY(!EnvironmentProfiles::validate(p).isEmpty());
    }
    void literalEnvironmentAndPath() {
        auto p = profile(); QProcessEnvironment base;
        base.insert("PATH", "/bin:/usr/bin"); base.insert("REMOVE", "yes"); base.insert("INHERIT", "yes");
        p["variables"] = "MODE=$(touch /tmp/should-not-exist)\nEMPTY=\nunset REMOVE";
        p["arguments"] = "two words\n$MODE\n";
        QString program, error; QStringList args; QProcessEnvironment env;
        QVERIFY(EnvironmentProfiles::prepare(p, base, &program, &args, &env, &error));
        QCOMPARE(args, QStringList({"two words", "$MODE", ""}));
        QCOMPARE(env.value("MODE"), "$(touch /tmp/should-not-exist)");
        QVERIFY(env.contains("EMPTY")); QVERIFY(!env.contains("REMOVE")); QCOMPARE(env.value("INHERIT"), "yes"); QVERIFY(base.contains("REMOVE"));
        p["program"] = "sh"; p["variables"] = "PATH=.:relative:";
        QVERIFY(!EnvironmentProfiles::prepare(p, base, &program, &args, &env, &error));
        p["variables"] = "PATH=/bin";
        QVERIFY(EnvironmentProfiles::prepare(p, base, &program, &args, &env, &error)); QCOMPARE(program, "/bin/sh");
    }
    void storageConflictsImportExport() {
        QTemporaryDir dir; EnvironmentProfiles p(dir.path() + "/profiles"); fill(p);
        QVERIFY(p.dirty()); QVERIFY(p.save("project-dev")); QVERIFY(!p.dirty());
        QVERIFY(QFileInfo(dir.path() + "/profiles/project-dev.json").permissions() == (QFile::ReadOwner | QFile::WriteOwner | QFile::ReadUser | QFile::WriteUser));
        QVERIFY(!p.saveCopy("project-dev"));
        QVERIFY(p.saveCopy("copy")); QCOMPARE(p.profiles().size(), 2);
        QVERIFY(!p.save("project-dev"));
        QVERIFY(p.load("project-dev"));
        put(dir.path() + "/profiles/project-dev.json", "{}");
        QVERIFY(!p.save("project-dev")); QVERIFY(!p.remove("project-dev"));
        QVERIFY(p.load("copy")); QVERIFY(p.exportProfile(QUrl::fromLocalFile(dir.path())));
        const auto exports = QDir(dir.path()).entryList({"*.json"}, QDir::Files); QCOMPARE(exports.size(), 1);
        p.newProfile(); QVERIFY(p.importProfile(QUrl::fromLocalFile(dir.filePath(exports[0])))); QVERIFY(p.dirty());
        QVERIFY(!p.launch()); QVERIFY(p.save("imported"));
        QVERIFY(p.remove("imported")); QVERIFY(!p.profiles().contains("imported"));
        QVERIFY(!p.load("../copy"));
        QVERIFY(QFile::link(dir.path() + "/profiles/copy.json", dir.path() + "/profiles/link.json"));
        QVERIFY(!p.load("link"));
    }
    void explicitLaunchAndInvalidation() {
        QTemporaryDir dir; EnvironmentProfiles p(dir.path()); fill(p);
        const QString script = dir.filePath("capture.sh"), result = dir.filePath("result");
        put(script, "printf '%s|%s|%s|%s' \"$MODE\" \"${REMOVE-unset}\" \"$1\" \"$PWD\" > \"$2\"\n");
        p.setField("directory", dir.path());
        p.setField("arguments", script + "\nliteral $(no-expansion)\n" + result);
        QVERIFY(!p.launch()); QVERIFY(!QFile::exists(result));
        QVERIFY(p.preview()); QVERIFY(!QFile::exists(result));
        p.setField("variables", "MODE=updated\nunset REMOVE"); QVERIFY(!p.launch());
        QVERIFY(p.preview()); QVERIFY(p.launch()); QVERIFY(!p.launch());
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(result), 3000);
        QFile output(result); QVERIFY(output.open(QIODevice::ReadOnly));
        QTRY_COMPARE_WITH_TIMEOUT(output.size(), QByteArray("updated|unset|literal $(no-expansion)|" + dir.path().toUtf8()).size(), 3000);
        QCOMPARE(output.readAll(), "updated|unset|literal $(no-expansion)|" + dir.path().toUtf8());
    }
    void headlessCheck() {
        QTemporaryDir dir; const auto file = dir.filePath("profile.json"); put(file, QJsonDocument::fromVariant(profile()).toJson());
        QProcess process; auto env = QProcessEnvironment::systemEnvironment(); env.remove("DISPLAY"); env.remove("WAYLAND_DISPLAY"); process.setProcessEnvironment(env);
        const auto binary = QCoreApplication::applicationDirPath() + "/westfarthing";
        process.start(binary, {"environment-check", "--json", "--", file}); QVERIFY(process.waitForFinished()); QCOMPARE(process.exitCode(), 0); QVERIFY(process.readAllStandardOutput().contains("true"));
        put(file, "{}"); process.start(binary, {"environment-check", "--", file}); QVERIFY(process.waitForFinished()); QCOMPARE(process.exitCode(), 1);
    }
    void realWindow() {
        QTemporaryDir dir; EnvironmentProfiles p(dir.path() + "/store");
        Theme theme(dir.path(), nullptr, "/bin/true", dir.path() + "/events"); Translator translator(dir.path() + "/language");
        PortalFilePicker picker; QQmlApplicationEngine engine; QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) { for (const auto &e : errors) warnings << e.toString(); });
        engine.rootContext()->setContextProperty("environmentProfiles", &p);
        for (const auto *name : {"environmentImportPicker", "environmentExportPicker", "environmentFolderPicker"}) engine.rootContext()->setContextProperty(name, &picker);
        engine.rootContext()->setContextProperty("theme", &theme); engine.rootContext()->setContextProperty("translator", &translator);
        engine.load(QUrl("qrc:/EnvironmentProfiles.qml")); QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first()); QVERIFY(window); QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *name = item(window->contentItem(), "geckoName"); QVERIFY(name); name->forceActiveFocus(); for (const char c : QByteArray("test-profile")) QTest::keyClick(window, c);
        QCOMPARE(p.draft()["name"].toString(), "test-profile");
        auto *program = item(window->contentItem(), "geckoProgram"); QVERIFY(program); program->forceActiveFocus(); for (const char c : QByteArray("/bin/true")) QTest::keyClick(window, c);
        QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier); QTRY_VERIFY(p.profiles().contains("test-profile"));
        auto *variables = item(window->contentItem(), "geckoVariables"); QVERIFY(variables); variables->forceActiveFocus();
        for (const char c : QByteArray("APP_MODE=development")) QTest::keyClick(window, c);
        QCOMPARE(p.draft()["variables"].toString(), "APP_MODE=development");
        QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
        auto *dialog = window->findChild<QObject *>("geckoConfirmation"); QVERIFY(dialog); QTRY_VERIFY(dialog->property("opened").toBool());
        if (qEnvironmentVariableIsSet("GECKO_TEST_CAPTURE")) {
            QTest::qWait(250);
            QVERIFY(window->grabWindow().save(qEnvironmentVariable("GECKO_TEST_CAPTURE")));
        }
        QMetaObject::invokeMethod(dialog, "reject"); QTRY_VERIFY(!dialog->property("visible").toBool());
        QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier); QTRY_VERIFY(dialog->property("opened").toBool());
        QMetaObject::invokeMethod(dialog, "accept"); QTRY_VERIFY(!dialog->property("visible").toBool());
        QVERIFY(p.message().startsWith("Started process"));
        p.setField("variables", "A=b"); QTest::keyClick(window, Qt::Key_N, Qt::ControlModifier);
        auto *discard = window->findChild<QObject *>("geckoDiscard"); QVERIFY(discard); QTRY_VERIFY(discard->property("opened").toBool());
        QMetaObject::invokeMethod(discard, "reject"); QTRY_VERIFY(!discard->property("visible").toBool()); QVERIFY(p.dirty());
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    }
};
QTEST_MAIN(EnvironmentProfilesTests)
#include "environmentprofiles_tests.moc"
