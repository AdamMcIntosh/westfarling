#include <QtTest>
#include <QApplication>
#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QQuickItem>
#include <sys/xattr.h>
#include <unistd.h>
#include "hostsfile.h"
#include "hostseditor.h"
#include "theme.h"
#include "translator.h"

class HostsTests : public QObject {
    Q_OBJECT
    static QByteArray original() { return "# A comment\n127.0.0.1 localhost\n::1 localhost ip6-localhost\n"; }
    static QByteArray updated() { return original() + "192.0.2.20 dev.example alias.example # local testing\n"; }
    static void put(const QString &path, const QByteArray &bytes) { QFile f(path); QVERIFY(f.open(QIODevice::WriteOnly)); QCOMPARE(f.write(bytes), bytes.size()); }
    static QByteArray get(const QString &path) { QFile f(path); if (!f.open(QIODevice::ReadOnly)) return {}; return f.readAll(); }
    static QQuickItem *item(QQuickItem *parent, const QString &name) {
        if (parent->objectName() == name) return parent;
        for (auto *child : parent->childItems()) if (auto *found = item(child, name)) return found;
        return nullptr;
    }
    static QStringList command(const QString &path, const QString &backup) { return {QCoreApplication::applicationFilePath(), "--fixture-save", path, backup}; }
private slots:
    void validation() {
        const auto good = HostsFile::validate(updated()); QVERIFY(good.error.isEmpty()); QCOMPARE(good.entries, 3); QVERIFY(good.warnings.isEmpty());
        for (const QByteArray &bad : {QByteArray("127.1 host\n"), QByteArray("1.2.3.999 host\n"), QByteArray("::gg host\n"), QByteArray("127.0.0.1 bad_name\n"), QByteArray("1.2.3.4 -bad\n"), QByteArray("127.0.0.1\n"), QByteArray("a\0b", 3), QByteArray("\xff")}) QVERIFY2(!HostsFile::validate(bad).error.isEmpty(), bad.constData());
        QVERIFY(HostsFile::validate("192.0.2.2 example.org\n").warnings.size() == 1);
        QVERIFY(HostsFile::validate(original() + "127.0.0.1 localhost\n").warnings.size() == 1);
        QVERIFY(!HostsFile::validate(QByteArray(HostsFile::limit + 1, '#')).error.isEmpty());
        QVERIFY(HostsFile::diff(original(), updated()).contains("+192.0.2.20"));
    }
    void atomicSaveMetadataAndConflicts() {
        QTemporaryDir dir; const auto path = dir.filePath("hosts"); put(path, original());
        QVERIFY(QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther));
        const auto perms = QFileInfo(path).permissions();
        const QByteArray key("user.westfarthing-test"), value("retained");
        const int attributeResult = ::setxattr(QFile::encodeName(path).constData(), key.constData(), value.constData(), value.size(), 0);
        QVERIFY(attributeResult == 0);
        const auto reply = HostsFile::replace(path, dir.filePath("backups"), HostsFile::digest(original()), updated());
        QVERIFY2(reply.ok, qPrintable(reply.error)); QCOMPARE(get(path), updated()); QCOMPARE(get(reply.backup), original()); QCOMPARE(QFileInfo(path).permissions(), perms);
        char buffer[64]{}; QCOMPARE(::getxattr(QFile::encodeName(path).constData(), key.constData(), buffer, sizeof(buffer)), value.size()); QCOMPARE(QByteArray(buffer, value.size()), value);
        QVERIFY(!HostsFile::replace(path, dir.filePath("backups"), HostsFile::digest(original()), original()).ok); QCOMPARE(get(path), updated());
        const auto restored = HostsFile::replace(path, dir.filePath("backups"), HostsFile::digest(updated()), original()); QVERIFY(restored.ok); QCOMPARE(get(path), original());
        QVERIFY(QFile::link(path, dir.filePath("link")));
        QVERIFY(!HostsFile::replace(dir.filePath("link"), dir.filePath("backups"), HostsFile::digest(original()), updated()).ok);
        QVERIFY(::link(QFile::encodeName(path).constData(), QFile::encodeName(dir.filePath("hardlink")).constData()) == 0);
        QVERIFY(!HostsFile::replace(path, dir.filePath("backups"), HostsFile::digest(original()), updated()).ok);
    }
    void previewSaveRestoreAndFailure() {
        QTemporaryDir dir; const auto path = dir.filePath("hosts"); put(path, original());
        HostsEditor editor(path, dir.filePath("state")); editor.setTestCommand(command(path, dir.filePath("backups"))); editor.reload();
        QVERIFY(!editor.dirty()); editor.setText(QString::fromUtf8(updated())); QVERIFY(editor.dirty()); QVERIFY(editor.preview()); QCOMPARE(get(path), original());
        editor.apply(); QTRY_VERIFY_WITH_TIMEOUT(!editor.busy(), 5000); QCOMPARE(get(path), updated()); QVERIFY(editor.canRestore()); QVERIFY(!editor.dirty());
        QVERIFY(editor.preview(true)); editor.apply(); QTRY_VERIFY_WITH_TIMEOUT(!editor.busy(), 5000); QCOMPARE(get(path), original());
        editor.setText(QString::fromUtf8(updated())); QVERIFY(editor.preview()); editor.setTestCommand({"/bin/false"}); editor.apply(); QTRY_VERIFY(!editor.busy());
        QCOMPARE(get(path), original()); QVERIFY(editor.dirty()); QVERIFY(!QFile::exists(dir.filePath("state/pending.json")));
        put(path, "# external\n" + original()); QVERIFY(!editor.preview()); QCOMPARE(get(path), "# external\n" + original());
    }
    void interruptedRecoveryAndNewlines() {
        QTemporaryDir dir; const auto path = dir.filePath("hosts"), state = dir.filePath("state"); QDir().mkpath(state); put(path, updated());
        put(state + "/pending.json", QJsonDocument(QJsonObject{{"target", path}, {"before", QString::fromLatin1(original().toBase64())}, {"beforeHash", QString::fromLatin1(HostsFile::digest(original()))}, {"after", QString::fromLatin1(HostsFile::digest(updated()))}}).toJson());
        HostsEditor editor(path, state); editor.reload(); QVERIFY(editor.canRestore()); QVERIFY(!QFile::exists(state + "/pending.json")); QVERIFY(editor.preview(true));
        const auto crlf = QByteArray(original()).replace("\n", "\r\n"); put(path, crlf); editor.reload(); QVERIFY(!editor.dirty());
        editor.setText(QString::fromUtf8(original() + "# extra\n")); QVERIFY(editor.preview());
        editor.setTestCommand(command(path, dir.filePath("backups"))); editor.apply(); QTRY_VERIFY(!editor.busy()); QCOMPARE(get(path), crlf + "# extra\r\n");
    }
    void headlessAndRestrictedHelper() {
        QTemporaryDir dir; auto file = dir.filePath("hosts"); put(file, updated()); QProcess p;
        auto env = QProcessEnvironment::systemEnvironment(); env.remove("DISPLAY"); env.remove("WAYLAND_DISPLAY"); p.setProcessEnvironment(env);
        p.start(QCoreApplication::applicationDirPath() + "/westfarthing", {"hosts-check", "--json", "--", file}); QVERIFY(p.waitForFinished()); QCOMPARE(p.exitCode(), 0);
        put(file, "invalid\n"); p.start(QCoreApplication::applicationDirPath() + "/westfarthing", {"hosts-check", "--", file}); QVERIFY(p.waitForFinished()); QCOMPARE(p.exitCode(), 1);
        // Invalid arguments fail even under root; this never requests /etc/hosts writes.
        p.start(QCoreApplication::applicationDirPath() + "/westfarthing-hosts-save", {"--target", file}); QVERIFY(p.waitForFinished()); QCOMPARE(p.exitCode(), 2);
    }
    void realEditorReviewAndCancel() {
        QTemporaryDir dir; const auto path = dir.filePath("hosts"); put(path, original());
        HostsEditor backend(path, dir.filePath("state")); backend.setTestCommand(command(path, dir.filePath("backups")));
        Theme theme(dir.path(), nullptr, "/bin/true", dir.filePath("socket")); Translator translator(dir.filePath("language"));
        QQmlApplicationEngine engine; QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) { for (const auto &e : errors) warnings << e.toString(); });
        engine.rootContext()->setContextProperty("hostsEditor", &backend); engine.rootContext()->setContextProperty("theme", &theme); engine.rootContext()->setContextProperty("translator", &translator);
        engine.load(QUrl("qrc:/HostsEditor.qml")); QVERIFY(!engine.rootObjects().isEmpty()); auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first()); QVERIFY(window); QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *text = item(window->contentItem(), "hostsText"); QVERIFY(text); text->forceActiveFocus(); QTest::keyClick(window, Qt::Key_End, Qt::ControlModifier);
        for (const char c : QByteArray("192.0.2.20 dev.example")) QTest::keyClick(window, c);
        QTRY_VERIFY(backend.dirty()); QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
        auto *dialog = window->findChild<QObject *>("hostsConfirmation"); QVERIFY(dialog); QTRY_VERIFY(dialog->property("opened").toBool());
        if (qEnvironmentVariableIsSet("BADGER_TEST_CAPTURE")) { QTest::qWait(200); QVERIFY(window->grabWindow().save(qEnvironmentVariable("BADGER_TEST_CAPTURE"))); }
        QMetaObject::invokeMethod(dialog, "reject"); QTRY_VERIFY(!dialog->property("visible").toBool()); QCOMPARE(get(path), original());
        QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier); QTRY_VERIFY(dialog->property("opened").toBool()); QMetaObject::invokeMethod(dialog, "accept"); QTRY_VERIFY(!backend.busy()); QTRY_VERIFY(!backend.dirty()); QVERIFY(get(path).contains("dev.example"));
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    }
};
int main(int argc, char **argv) {
    if (argc == 4 && QByteArray(argv[1]) == "--fixture-save") {
        QCoreApplication app(argc, argv); QFile input; input.open(stdin, QIODevice::ReadOnly); const auto request = QJsonDocument::fromJson(input.readAll()).object();
        const auto result = HostsFile::replace(QString::fromLocal8Bit(argv[2]), QString::fromLocal8Bit(argv[3]), request["expected"].toString().toLatin1(), request["content"].toString().toUtf8());
        QFile out; out.open(stdout, QIODevice::WriteOnly); out.write(QJsonDocument(QJsonObject{{"ok", result.ok}, {"error", result.error}, {"backup", result.backup}}).toJson()); return result.ok ? 0 : 1;
    }
    QApplication app(argc, argv); HostsTests tests; return QTest::qExec(&tests, argc, argv);
}
#include "hosts_tests.moc"
