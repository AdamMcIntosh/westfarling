#include <QDBusConnection>
#include <QDBusContext>
#include <QDBusConnectionInterface>
#include <QDBusReply>
#include <QDBusObjectPath>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "rename.h"
#include "imageresizer.h"
#include "filetemplates.h"
#include "fileinspector.h"
#include "clipboardtools.h"
#include "colortools.h"
#include "quickpreview.h"
#include <sys/mman.h>
#include <sys/sysmacros.h>
#include <QBuffer>
#include <QCryptographicHash>
#include <QPainter>
#include "portalfilepicker.h"
#include <unistd.h>
#include <sys/stat.h>
#include <QLockFile>
#include "theme.h"
#include "translator.h"
#include "tray.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// A process fixture with stable identity and a readable, empty reference set.
bool fakeProcess(const QString &root, int pid, const QString &name = "editor") {
    const auto path = root + "/" + QString::number(pid);
    if (!QDir().mkpath(path + "/fd") || !QDir().mkpath(path + "/ns")) return false;
    if (!QFileInfo::exists(root + "/self/ns")) {
        if (!QDir().mkpath(root + "/self/ns")) return false;
        if (!QFile::link("mnt:[42]", root + "/self/ns/mnt")) return false;
    }
    if (!QFile::link("mnt:[42]", path + "/ns/mnt")) return false;
    QByteArray stat = QByteArray::number(pid) + " (" + name.toUtf8() + ") S";
    for (int field = 4; field <= 21; ++field) stat += " 0";
    stat += " 12345 0\n";
    return write(path + "/stat", stat) && write(path + "/status", "Uid:\t65534\t65534\t65534\t65534\n") && write(path + "/maps", "");
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class FakeIdle : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.ScreenSaver")
public:
    QString owner;
    int requests = 0;
public slots:
    uint Inhibit(const QString &, const QString &) {
        owner = message().service();
        ++requests;
        return 42;
    }
};

class FakeFileChooser : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.portal.FileChooser")
public:
    QVariantMap options;
    QString title;
public slots:
    QDBusObjectPath OpenFile(const QString &, const QString &requestedTitle, const QVariantMap &requestedOptions) {
        title = requestedTitle; options = requestedOptions;
        QString sender = message().service().mid(1); sender.replace('.', '_');
        const QString path = "/org/freedesktop/portal/desktop/request/" + sender + "/" + options["handle_token"].toString();
        const QStringList urls = options["directory"].toBool() ? QStringList{"file:///tmp/output"} : QStringList{"file:///tmp/one.png", "file:///tmp/two.jpg"};
        QTimer::singleShot(0, this, [path, urls] {
            auto signal = QDBusMessage::createSignal(path, "org.freedesktop.portal.Request", "Response");
            signal << uint(0) << QVariantMap{{"uris", urls}};
            QDBusConnection::sessionBus().send(signal);
        });
        return QDBusObjectPath(path);
    }
};

class FakePreview : public QObject, protected QDBusContext {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.gnome.NautilusPreviewer2")
public:
    const QString service = "org.westfarthing.TestPreview";
    QStringList uris;
    bool reject = false;
    int closes = 0;
    FakePreview() {
        QDBusConnection::sessionBus().registerService(service);
        QDBusConnection::sessionBus().registerObject("/org/gnome/NautilusPreviewer", this,
            QDBusConnection::ExportAllSlots | QDBusConnection::ExportAllSignals);
    }
    ~FakePreview() {
        QDBusConnection::sessionBus().unregisterObject("/org/gnome/NautilusPreviewer");
        QDBusConnection::sessionBus().unregisterService(service);
    }
    void properties(const QVariantMap &values) {
        auto message = QDBusMessage::createSignal("/org/gnome/NautilusPreviewer", "org.freedesktop.DBus.Properties", "PropertiesChanged");
        message << QString("org.gnome.NautilusPreviewer2") << values << QStringList{};
        QDBusConnection::sessionBus().send(message);
    }
public slots:
    void ShowFile(const QString &uri, const QString &parent, bool close, const QString &) {
        if (reject || !parent.isEmpty() || close) { sendErrorReply("org.westfarthing.TestRejected", "Rejected"); return; }
        uris << uri;
    }
    void Close() { ++closes; }
signals:
    void SelectionEvent(uint direction);
};

class WestfarthingTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QQuickStyle::setStyle("Material"); }

private:
    FakeIdle idle;
    const QString service = "org.westfarthing.TestIdle";

private slots:
    void init() {
        QVERIFY(QDBusConnection::sessionBus().registerService(service));
        QVERIFY(QDBusConnection::sessionBus().registerObject("/org/freedesktop/ScreenSaver", &idle, QDBusConnection::ExportAllSlots));
    }
    void previewQueueNavigationAndOwnership() {
        QTemporaryDir dir; FakePreview provider;
        const auto first = dir.filePath("a # $(touch nope)\n.txt"), second = dir.filePath("two.txt");
        QVERIFY(write(first,"first")); QVERIFY(write(second,"second"));
        QuickPreview preview(nullptr, provider.service);
        preview.setFiles({QUrl::fromLocalFile(first),QUrl::fromLocalFile(second),QUrl::fromLocalFile(first)});
        QTRY_VERIFY(preview.active()); QCOMPARE(preview.files().size(),2);
        QCOMPARE(provider.uris.first(),QUrl::fromLocalFile(first).toString(QUrl::FullyEncoded));
        emit provider.SelectionEvent(5); QTRY_COMPARE(preview.index(),1); QTRY_VERIFY(!preview.busy());
        emit provider.SelectionEvent(5); QTest::qWait(30); QCOMPARE(provider.uris.size(),2);
        emit provider.SelectionEvent(4); QTRY_COMPARE(preview.index(),0); QTRY_VERIFY(!preview.busy());
        QuickPreview other(nullptr,provider.service); other.setPath(second);
        QTRY_VERIFY(!other.busy()); QVERIFY(!other.active()); QVERIFY(other.message().contains("Another Lynx"));
        provider.properties({{"Visible",false}}); QTRY_VERIFY(!preview.active());
        other.show(0); QTRY_VERIFY(other.active()); other.release();
        QCOMPARE(provider.closes,0);
        QFile input(first); QVERIFY(input.open(QIODevice::ReadOnly)); QCOMPARE(input.readAll(),QByteArray("first"));
    }
    void previewValidationAndProviderRecovery() {
        QTemporaryDir dir; FakePreview provider; const auto path=dir.filePath("file.txt"); QVERIFY(write(path,"text"));
        QuickPreview preview(nullptr,provider.service);
        preview.setFiles({QUrl::fromLocalFile(path),QUrl("https://example.com/file")});
        QTRY_VERIFY(!preview.busy()); QVERIFY(preview.files().isEmpty()); QVERIFY(provider.uris.isEmpty());
        preview.setPath(dir.path()); QTRY_VERIFY(!preview.busy()); QVERIFY(preview.files().isEmpty());
        QList<QUrl> tooMany; for(int i=0;i<201;++i) tooMany << QUrl::fromLocalFile(path);
        preview.setFiles(tooMany); QVERIFY(preview.message().contains("200"));
        provider.reject=true; preview.setPath(path); QTRY_VERIFY(!preview.busy()); QVERIFY(!preview.active()); QVERIFY(preview.message().contains("failed"));
        provider.reject=false; preview.show(0); QTRY_VERIFY(preview.active());
        provider.properties({{"ParentHandle","wayland:another-window"}}); QTRY_VERIFY(!preview.active()); QVERIFY(preview.message().contains("Another application"));
        preview.show(0); QTRY_VERIFY(preview.active());
        QDBusConnection::sessionBus().unregisterService(provider.service); QTRY_VERIFY(!preview.active()); QVERIFY(preview.message().contains("stopped"));
        QuickPreview missing(nullptr,"org.westfarthing.MissingPreview"); missing.setPath(path);
        QTRY_VERIFY(!missing.busy()); QVERIFY(missing.message().contains("unavailable"));
        preview.setPath(""); QVERIFY(preview.message().contains("Drop files"));
    }
    void previewCancellationAndStrataArguments() {
        QTemporaryDir dir; FakePreview provider; const auto path=dir.filePath("# strange file.txt"); QVERIFY(write(path,"text"));
        const auto manager=dir.filePath("fake-strata"), output=dir.filePath("argv");
        QVERIFY(write(manager,("#!/bin/sh\nprintf '%s' \"$1\" > '"+output+"'\n").toUtf8()));
        QVERIFY(QFile::setPermissions(manager,QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner));
        QuickPreview preview(nullptr,provider.service,manager);
        preview.setPath(path); preview.release(); QTRY_VERIFY(!preview.busy()); QVERIFY(!preview.active()); QVERIFY(provider.uris.isEmpty());
        preview.setPath(path); QTRY_VERIFY(preview.active()); preview.browse(); QTRY_VERIFY(!preview.busy()); QTRY_VERIFY(QFile::exists(output));
        QFile args(output); QVERIFY(args.open(QIODevice::ReadOnly)); QCOMPARE(args.readAll(),path.toUtf8());
        preview.release();
        QuickPreview missing(nullptr,provider.service,"/missing-strata","/missing-folio"); missing.browse(); QTRY_VERIFY(!missing.busy()); QVERIFY(missing.message().contains("Could not launch Strata"));
        const auto folioOut=dir.filePath("folio-argv");
        const auto fakeFolio=dir.filePath("fake-folio");
        QVERIFY(write(fakeFolio,("#!/bin/sh\nprintf '%s' \"$1\" > '"+folioOut+"'\n").toUtf8()));
        QVERIFY(QFile::setPermissions(fakeFolio,QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner));
        QuickPreview folioFallback(nullptr,provider.service,"/missing-strata",fakeFolio);
        QVERIFY(folioFallback.usingFolio());
        folioFallback.browse(); QTRY_VERIFY(!folioFallback.busy()); QTRY_VERIFY(QFile::exists(folioOut));
        QVERIFY(folioFallback.message().contains("Folio opened"));
    }
    void previewWindowReturnsAfterCloseAndFailure() {
        QTemporaryDir dir; Theme theme(dir.path(),nullptr,fakeHyprctl(dir.path()),dir.path()+"/events");
        Translator translator(dir.path()+"/language"); QCoreApplication::installTranslator(&translator);
        FakePreview provider; QuickPreview preview(nullptr,provider.service);
        const auto path=dir.filePath("example.txt"); QVERIFY(write(path,"sample"));
        QQmlApplicationEngine engine; QStringList warnings;
        connect(&engine,&QQmlEngine::warnings,this,[&](const QList<QQmlError> &errors){for(const auto &error:errors) warnings<<error.toString();});
        engine.rootContext()->setContextProperty("theme",&theme);
        engine.rootContext()->setContextProperty("quickPreview",&preview);
        engine.rootContext()->setContextProperty("initialPreviewFiles",QVariant::fromValue(QList<QUrl>{}));
        engine.load(QUrl("qrc:/Preview.qml")); QVERIFY(!engine.rootObjects().isEmpty());
        auto *window=qobject_cast<QQuickWindow *>(engine.rootObjects().first()); QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window)); window->requestActivate(); QVERIFY(QTest::qWaitForWindowActive(window));
        auto *field=item(window->contentItem(),"previewPath"); QVERIFY(field); field->setProperty("text",path); field->forceActiveFocus();
        QTest::keyClick(window,Qt::Key_Return); QTRY_VERIFY(preview.active()); QTRY_VERIFY(!window->isVisible());
        provider.properties({{"Visible",false}}); QTRY_VERIFY(window->isVisible());
        provider.reject=true; preview.show(0); QTRY_VERIFY(!preview.busy()); QVERIFY(window->isVisible());
        provider.reject=false; preview.show(0); QTRY_VERIFY(preview.active());
        QDBusConnection::sessionBus().unregisterService(provider.service); QTRY_VERIFY(window->isVisible());
        window->requestActivate(); QVERIFY(QTest::qWaitForWindowActive(window)); QTest::keyClick(window,Qt::Key_F1);
        QTRY_VERIFY(window->findChild<QObject *>("previewHelp")->property("opened").toBool());
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join('\n'))); window->close(); QCOMPARE(provider.closes,0);
    }
    void utilityAvailabilityAndFailures() {
        Utilities missing({{"missing", "Missing tool", "absent", {}, {}}},
                          [](const QString &) { return QString(); });
        QSignalSpy unavailable(&missing, &Utilities::failed);
        missing.launch("missing");
        QCOMPARE(unavailable.size(), 1);
        QVERIFY(unavailable[0][0].toString().contains("absent"));
        QVERIFY(!missing.running("missing"));
        QVERIFY(!missing.catalog()[0].toObject()["available"].toBool());

        Utilities broken({{"broken", "Broken tool", "broken", {}, {}}},
                         [](const QString &) { return QString("/nonexistent/westfarthing-provider"); });
        QSignalSpy failed(&broken, &Utilities::failed);
        broken.launch("broken");
        QTRY_COMPARE(failed.size(), 1);
        QVERIFY(!broken.running("broken"));

        Utilities exits({{"exit", "Exit tool", "/bin/sh", {"-c", "exit 7"}, {}}},
                        [](const QString &s) { return s; });
        QSignalSpy exitFailure(&exits, &Utilities::failed);
        exits.launch("exit");
        QTRY_COMPARE(exitFailure.size(), 1);
        QVERIFY(exitFailure[0][0].toString().contains("7"));
        QVERIFY(!exits.running("exit"));
        Utilities cancelled({{"cancel", "Cancel tool", "/bin/sh", {"-c", "exit 2"}, {}, {0, 2}}},
                            [](const QString &s) { return s; });
        QSignalSpy cancelFailure(&cancelled, &Utilities::failed);
        cancelled.launch("cancel");
        QTRY_VERIFY(!cancelled.running("cancel"));
        QCOMPARE(cancelFailure.size(), 0);
    }
    void utilitiesPreserveArgumentsAndAwake() {
        QTemporaryDir dir;
        const QString output = dir.filePath("literal arguments");
        const QString literal = "spaces ; $(touch never) ' quotes";
        Utilities utilities({{"test", "Test tool", "/bin/sh",
            {"-c", "printf '%s' \"$1\" >> \"$2\"; sleep 0.1", "test", literal, output}, {}}},
            [](const QString &s) { return s; });
        QSignalSpy errors(&utilities, &Utilities::failed);
        Backend backend(nullptr, service);
        backend.start(0);
        QTRY_VERIFY(backend.active());
        const QString owner = idle.owner;
        utilities.launch("test");
        utilities.launch("test");
        QVERIFY(utilities.running("test"));
        QTRY_VERIFY(!utilities.running("test"));
        QFile file(output);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(QString::fromUtf8(file.readAll()), literal);
        QCOMPARE(errors.size(), 0);
        QVERIFY(backend.active());
        QVERIFY(QDBusConnection::sessionBus().interface()->isServiceRegistered(owner).value());
        utilities.launch("unknown");
        QCOMPARE(errors.size(), 1);
        QVERIFY(backend.active());
    }
    void toolboxHasAllFourActions() {
        QTemporaryDir dir;
        Translator translator(dir.filePath("language"));
        Backend backend(nullptr, service);
        Tray tray(backend, translator);
        QCOMPARE(tray.utilities().entries().size(), 4);
        for (const auto &entry : tray.utilities().entries()) {
            auto *action = tray.menu().findChild<QAction *>(entry.id);
            QVERIFY(action);
            QCOMPARE(action->isEnabled(), tray.utilities().missing(entry).isEmpty());
        }
    }
    void quittingClosesOwnedProvider() {
        auto utilities = std::make_unique<Utilities>(QList<Utility>{
            {"sleep", "Sleep", "/bin/sleep", {"30"}, {}}},
            [](const QString &s) { return s; });
        utilities->launch("sleep");
        auto *process = utilities->findChild<QProcess *>();
        QVERIFY(process);
        QTRY_COMPARE(process->state(), QProcess::Running);
        QSignalSpy finished(process, &QProcess::finished);
        utilities.reset();
        QCOMPARE(finished.size(), 1);
    }
    void providersReceiveEndOfInput() {
        Utilities utility({{"stdin", "Input tool", "/bin/sh", {"-c", "cat >/dev/null"}, {}}},
                          [](const QString &s) { return s; });
        QSignalSpy failures(&utility, &Utilities::failed);
        utility.launch("stdin");
        QTRY_VERIFY_WITH_TIMEOUT(!utility.running("stdin"), 2000);
        QCOMPARE(failures.size(), 0);
    }
    void trayStartsBeforeTrayHostAndRejectsDuplicates() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        auto env = QProcessEnvironment::systemEnvironment();
        env.insert("QT_QPA_PLATFORM", "offscreen");
        env.insert("QT_QPA_PLATFORMTHEME", "");
        env.insert("XDG_CONFIG_HOME", dir.path());
        env.insert("XDG_DATA_HOME", dir.path());
        env.insert("XDG_STATE_HOME", dir.path());
        env.remove("OMARCHY_LOOK_SCREENSHOT");
        QProcess tray;
        tray.setProcessEnvironment(env);
        const auto binary = QCoreApplication::applicationDirPath() + "/westfarthing";
        tray.start(binary, {"--tray"});
        QVERIFY(tray.waitForStarted());
        auto *bus = QDBusConnection::sessionBus().interface();
        QTRY_VERIFY_WITH_TIMEOUT(bus->isServiceRegistered("org.westfarthing.Awake").value(), 5000);
        QProcess duplicate;
        duplicate.setProcessEnvironment(env);
        duplicate.start(binary, {"--tray"});
        QVERIFY(duplicate.waitForFinished(5000));
        QCOMPARE(duplicate.exitStatus(), QProcess::NormalExit);
        QCOMPARE(duplicate.exitCode(), 0);
        QCOMPARE(tray.state(), QProcess::Running);
        tray.terminate();
        QVERIFY(tray.waitForFinished());
        QTRY_VERIFY(!bus->isServiceRegistered("org.westfarthing.Awake").value());
    }
    void templatesCreateSnapshotWithNestedFiles() {
        QTemporaryDir dir; QVERIFY(dir.isValid()); QString error;
        QJsonObject definition{{"kind", "folder"}, {"entries", QJsonArray{
            QJsonObject{{"path", "notes/{{date}}.md"}, {"kind", "file"}, {"content", "# {{name}}\n{{date}}"}},
            QJsonObject{{"path", "empty"}, {"kind", "folder"}}}}};
        auto plan = FileTemplates::plan(definition, QUrl::fromLocalFile(dir.path()), "Shire", "2026-12-06", error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QVERIFY(!QFile::exists(dir.path() + "/Shire"));
        std::atomic_bool cancel{false};
        QVERIFY2(FileTemplates::execute(plan, cancel, error), qPrintable(error));
        QFile file(dir.path() + "/Shire/notes/2026-12-06.md"); QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), QByteArray("# Shire\n2026-12-06"));
        QVERIFY(QFileInfo(dir.path() + "/Shire/empty").isDir());
        struct stat st{}; QVERIFY(::stat(QFile::encodeName(file.fileName()).constData(), &st) == 0);
        QCOMPARE(st.st_mode & 0777, mode_t(0600));
        QVERIFY(!FileTemplates::execute(plan, cancel, error));
        QVERIFY(!error.isEmpty());
        QCOMPARE(QDir(dir.path()).entryList(QDir::Hidden | QDir::AllEntries | QDir::NoDotAndDotDot), QStringList{"Shire"});
    }
    void templatesRejectUnsafePathsAndConflicts() {
        QTemporaryDir dir; QVERIFY(dir.isValid()); QString error;
        for (const auto &path : QStringList{"../escape", "/absolute", "a/../../escape", "a//b", "a/./b", "a\\b", "{{unknown}}"}) {
            const QJsonObject definition{{"kind", "folder"}, {"entries", QJsonArray{QJsonObject{{"path", path}, {"kind", "file"}, {"content", "x"}}}}};
            FileTemplates::plan(definition, QUrl::fromLocalFile(dir.path()), "new", "2026-12-06", error);
            QVERIFY2(!error.isEmpty(), qPrintable(path));
        }
        QJsonObject file{{"kind", "file"}, {"content", "test"}};
        for (const auto &name : QStringList{"", "..", "../escape", "/tmp/escape", "{{date}}"}) {
            FileTemplates::plan(file, QUrl::fromLocalFile(dir.path()), name, "2026-12-06", error);
            QVERIFY(!error.isEmpty());
        }
        for (const auto &path : QStringList{"a", "a/b"}) {
            QJsonObject definition{{"kind", "folder"}, {"entries", QJsonArray{
                QJsonObject{{"path", "a"}, {"kind", "file"}, {"content", "one"}},
                QJsonObject{{"path", path}, {"kind", "file"}, {"content", "two"}}}}};
            FileTemplates::plan(definition, QUrl::fromLocalFile(dir.path()), "new", "2026-12-06", error);
            QVERIFY(!error.isEmpty());
        }
        file["content"] = "{{command}}";
        FileTemplates::plan(file, QUrl::fromLocalFile(dir.path()), "new", "2026-12-06", error); QVERIFY(!error.isEmpty());
        file["content"] = QString(4 * 1024 * 1024 + 1, 'x');
        FileTemplates::plan(file, QUrl::fromLocalFile(dir.path()), "new", "2026-12-06", error); QVERIFY(!error.isEmpty());
        QCOMPARE(QDir(dir.path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).size(), 0);
    }
    void templatesNeverOverwriteRacingFilesOrSymlinks() {
        QTemporaryDir dir; QVERIFY(dir.isValid()); QString error;
        const QJsonObject definition{{"kind", "file"}, {"content", "new"}};
        auto plan = FileTemplates::plan(definition, QUrl::fromLocalFile(dir.path()), "target", "2026-12-06", error);
        QVERIFY(error.isEmpty()); QVERIFY(write(dir.path() + "/target", "keep"));
        std::atomic_bool cancel{false};
        QVERIFY(!FileTemplates::execute(plan, cancel, error));
        QFile target(dir.path() + "/target"); QVERIFY(target.open(QIODevice::ReadOnly)); QCOMPARE(target.readAll(), QByteArray("keep")); target.close();
        QVERIFY(QFile::remove(target.fileName()));
        QVERIFY(QFile::link(dir.path() + "/missing", target.fileName()));
        QVERIFY(!FileTemplates::execute(plan, cancel, error));
        QVERIFY(QFileInfo(target.fileName()).isSymLink());
        FileTemplates::plan(definition, QUrl::fromLocalFile(dir.path()), "target", "2026-12-06", error); QVERIFY(!error.isEmpty());
        QCOMPARE(QDir(dir.path()).entryList(QDir::System | QDir::Hidden | QDir::AllEntries | QDir::NoDotAndDotDot), QStringList{"target"});
    }
    void templatesCancelAndDetectChangedDestination() {
        QTemporaryDir dir; QVERIFY(dir.isValid()); QString error;
        QVERIFY(QDir().mkdir(dir.path() + "/out"));
        const QJsonObject definition{{"kind", "file"}, {"content", "new"}};
        auto plan = FileTemplates::plan(definition, QUrl::fromLocalFile(dir.path() + "/out"), "target", "2026-12-06", error);
        QVERIFY(error.isEmpty()); std::atomic_bool cancel{true};
        QVERIFY(!FileTemplates::execute(plan, cancel, error));
        QVERIFY(QDir(dir.path() + "/out").entryList(QDir::Hidden | QDir::AllEntries | QDir::NoDotAndDotDot).isEmpty());
        QVERIFY(QDir().rename(dir.path() + "/out", dir.path() + "/old"));
        QVERIFY(QDir().mkdir(dir.path() + "/out")); cancel = false;
        QVERIFY(!FileTemplates::execute(plan, cancel, error));
        QVERIFY(!QFile::exists(dir.path() + "/old/target")); QVERIFY(!QFile::exists(dir.path() + "/out/target"));
    }
    void templatesCatalogAndFrozenPreview() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        QVERIFY(write(dir.path() + "/custom.json", "{\"name\":\"Letter\",\"template\":{\"kind\":\"file\",\"content\":\"Hello {{name}}\"}}"));
        QVERIFY(write(dir.path() + "/broken.json", "invalid"));
        FileTemplates templates(nullptr, dir.path()); templates.reload();
        QTRY_VERIFY(!templates.busy()); QCOMPARE(templates.catalog().size(), 5); QVERIFY(!templates.message().isEmpty());
        templates.preview(4, QUrl::fromLocalFile(dir.path()), "letter.txt");
        QTRY_VERIFY(!templates.busy()); QVERIFY(templates.canCreate());
        QVERIFY(write(dir.path() + "/custom.json", "changed"));
        templates.create(); QTRY_VERIFY(!templates.busy()); QVERIFY(!templates.canCreate());
        QFile output(dir.path() + "/letter.txt"); QVERIFY(output.open(QIODevice::ReadOnly)); QCOMPARE(output.readAll(), QByteArray("Hello letter.txt"));
        templates.preview(0, QUrl::fromLocalFile(dir.path()), "another.txt"); QTRY_VERIFY(!templates.busy()); QVERIFY(templates.canCreate());
        templates.invalidate(); QVERIFY(!templates.canCreate()); QVERIFY(templates.rows().isEmpty());
    }
    void templateWindowPreviewsConfirmsAndCreates() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        Theme theme(dir.path(), nullptr, fakeHyprctl(dir.path()), dir.path() + "/events");
        Translator translator(dir.path() + "/language");
        FileTemplates templates(nullptr, dir.path() + "/catalog");
        PortalFilePicker picker(nullptr, "org.westfarthing.TestMissingPortal");
        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) { for (const auto &error : errors) warnings << error.toString(); });
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("templates", &templates);
        engine.rootContext()->setContextProperty("templatePicker", &picker);
        engine.rootContext()->setContextProperty("initialTemplateFolder", QUrl::fromLocalFile(dir.path()));
        engine.load(QUrl("qrc:/Templates.qml")); QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first()); QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window)); window->requestActivate(); QVERIFY(QTest::qWaitForWindowActive(window));
        QTRY_VERIFY(!templates.busy());
        QCOMPARE(window->property("folder").toUrl(), QUrl::fromLocalFile(dir.path()));
        QVERIFY(!templates.canCreate()); QVERIFY(templates.rows().isEmpty());
        auto *name = item(window->contentItem(), "templateName"); QVERIFY(name); name->setProperty("text", "notes.txt");
        QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
        QTRY_VERIFY(templates.canCreate()); QCOMPARE(templates.rows().size(), 1);
        if (const auto shot = qEnvironmentVariable("WESTFARTHING_TEMPLATES_SCREENSHOT"); !shot.isEmpty()) { QTest::qWait(150); QVERIFY(window->grabWindow().save(shot)); }
        QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier);
        auto *confirm = window->findChild<QObject *>("templateConfirm"); QVERIFY(confirm); QTRY_VERIFY(confirm->property("opened").toBool());
        if (const auto shot = qEnvironmentVariable("WESTFARTHING_TEMPLATES_SCREENSHOT"); !shot.isEmpty()) { QTest::qWait(150); QVERIFY(window->grabWindow().save(shot + ".confirm.png")); }
        QTest::keyClick(window, Qt::Key_Escape); QTRY_VERIFY(!confirm->property("visible").toBool());
        QVERIFY(!QFile::exists(dir.path() + "/notes.txt")); QVERIFY(templates.canCreate());
        QTest::keyClick(window, Qt::Key_S, Qt::ControlModifier); QTRY_VERIFY(confirm->property("opened").toBool());
        QMetaObject::invokeMethod(confirm, "accept"); QTRY_VERIFY(!templates.busy());
        QVERIFY(QFile::exists(dir.path() + "/notes.txt")); QVERIFY(!templates.canCreate());
        QTRY_VERIFY(!confirm->property("visible").toBool());
        QTest::keyClick(window, Qt::Key_F1); QTRY_VERIFY(window->findChild<QObject *>("templateHelp")->property("opened").toBool());
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
    }
    void colorFormatsAndValidation() {
        QCOMPARE(ColorTools::normalize(" #aBc123 "),QString("#ABC123"));
        for (const auto &bad : {"red","#fff","#12345678","#GG0000","#123456\nextra"}) QVERIFY(ColorTools::normalize(bad).isEmpty());
        const auto red=ColorTools::describe("#FF0000"); QCOMPARE(red["rgb"].toString(),QString("rgb(255, 0, 0)")); QCOMPARE(red["hsl"].toString(),QString("hsl(0, 100%, 50%)"));
        QCOMPARE(ColorTools::describe("#00FF00")["hsl"].toString(),QString("hsl(120, 100%, 50%)"));
        QCOMPARE(ColorTools::describe("#0000FF")["hsl"].toString(),QString("hsl(240, 100%, 50%)"));
        QCOMPARE(ColorTools::describe("#808080")["hsl"].toString(),QString("hsl(0, 0%, 50%)"));
        QCOMPARE(ColorTools::describe("#FFFFFF")["hsl"].toString(),QString("hsl(0, 0%, 100%)"));
        QVERIFY(ColorTools::describe("invalid").isEmpty());
    }
    void colorHistoryAndPalettesPersistAndMerge() {
        QTemporaryDir dir; const auto path=dir.path()+"/state/colors.json";
        ColorTools first(nullptr,path), second(nullptr,path);
        first.reload(); QTRY_VERIFY(!first.busy()); QVERIFY(first.history().isEmpty()); QVERIFY(!QFile::exists(path));
        first.remember("#aabbcc"); QTRY_VERIFY(!first.busy()); QCOMPARE(first.history(),QStringList{"#AABBCC"});
        second.remember("#123456"); QTRY_VERIFY(!second.busy()); QCOMPARE(second.history(),(QStringList{"#123456","#AABBCC"}));
        first.remember("#AABBCC"); QTRY_VERIFY(!first.busy()); QCOMPARE(first.history(),(QStringList{"#AABBCC","#123456"}));
        first.createPalette("Ocean"); QTRY_VERIFY(!first.busy()); QCOMPARE(first.palettes().size(),1);
        second.createPalette("Forest"); QTRY_VERIFY(!second.busy()); QCOMPARE(second.palettes().size(),2);
        first.addToPalette("Ocean"); QTRY_VERIFY(!first.busy()); QCOMPARE(first.palettes()[0].toMap()["colors"].toStringList(),QStringList{"#AABBCC"});
        first.addToPalette("Ocean"); QTRY_VERIFY(!first.busy()); QCOMPARE(first.palettes()[0].toMap()["colors"].toList().size(),1);
        first.renamePalette("Ocean","Sea"); QTRY_VERIFY(!first.busy()); QCOMPARE(first.palettes()[0].toMap()["name"].toString(),QString("Sea"));
        first.clearHistory(); QTRY_VERIFY(!first.busy()); QVERIFY(first.history().isEmpty()); QCOMPARE(first.palettes().size(),2);
        second.reload(); QTRY_VERIFY(!second.busy()); QCOMPARE(second.palettes(),first.palettes());
        second.removeFromPalette("Sea","#AABBCC"); QTRY_VERIFY(!second.busy()); QVERIFY(second.palettes()[0].toMap()["colors"].toList().isEmpty());
        second.deletePalette("Sea"); QTRY_VERIFY(!second.busy()); QCOMPARE(second.palettes().size(),1);
        first.renamePalette("Sea","Gone"); QTRY_VERIFY(!first.busy()); QVERIFY(first.message().contains("no longer"));
        QCOMPARE(ColorTools::readStore(path)["state"].toObject()["palettes"].toArray().size(),1);
    }
    void colorStoreProtectsInvalidAndLockedFiles() {
        QTemporaryDir dir; const auto path=dir.path()+"/colors.json";
        QVERIFY(write(path,"broken JSON"));
        ColorTools colors(nullptr,path); colors.remember("#123456"); QTRY_VERIFY(!colors.busy()); QVERIFY(colors.message().contains("invalid"));
        QFile original(path); QVERIFY(original.open(QIODevice::ReadOnly)); QCOMPARE(original.readAll(),QByteArray("broken JSON")); original.close();
        QVERIFY(QFile::remove(path));
        QLockFile lock(path+".lock"); QVERIFY(lock.tryLock());
        colors.createPalette("Locked"); QTRY_VERIFY(!colors.busy()); QVERIFY(colors.message().contains("Another")); QVERIFY(!QFile::exists(path)); lock.unlock();
        colors.createPalette("Valid"); QTRY_VERIFY(!colors.busy()); QCOMPARE(colors.palettes().size(),1);
        colors.createPalette("valid"); QTRY_VERIFY(!colors.busy()); QCOMPARE(colors.palettes().size(),1); QVERIFY(colors.message().contains("unique"));
        colors.createPalette(QString(65,'x')); QTRY_VERIFY(!colors.busy()); QVERIFY(colors.message().contains("unique"));
        colors.createPalette("line\nbreak"); QTRY_VERIFY(!colors.busy()); QVERIFY(colors.message().contains("unique"));
        const auto stored=ColorTools::readStore(path);
        QVERIFY(QFile::setPermissions(dir.path(),QFile::ReadOwner|QFile::ExeOwner));
        colors.remember("#010203"); QTRY_VERIFY(!colors.busy());
        const auto failedSaveMessage=colors.message(); const auto afterFailedSave=ColorTools::readStore(path);
        QVERIFY(QFile::setPermissions(dir.path(),QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner));
        QVERIFY(failedSaveMessage.contains("Could not save")); QCOMPARE(afterFailedSave,stored);
        QVERIFY(QFile::setPermissions(path,QFile::ReadOwner|QFile::WriteOwner));
        colors.remember("#F0F0F0"); QTRY_VERIFY(!colors.busy()); QCOMPARE(QFileInfo(path).permissions() & (QFile::ReadGroup|QFile::ReadOther),QFile::Permissions());
        QVERIFY(QFile::remove(path)); QVERIFY(QFile::link(dir.path()+"/missing",path));
        colors.remember("#000000"); QTRY_VERIFY(!colors.busy()); QVERIFY(!colors.message().isEmpty()); QVERIFY(QFileInfo(path).isSymLink());
        QVERIFY(QFile::remove(path)); QVERIFY(::mkfifo(QFile::encodeName(path).constData(),0600)==0);
        QVERIFY(ColorTools::readStore(path).contains("error"));
        QVERIFY(QFile::remove(path)); QVERIFY(QDir().mkdir(path));
        QVERIFY(ColorTools::readStore(path).contains("error"));
    }
    void colorHistoryAndPaletteLimits() {
        QTemporaryDir dir; const auto path=dir.path()+"/colors.json";
        QJsonArray history, palettes, colors;
        for(int i=0;i<128;++i) { const auto hex=QString("#%1").arg(i,6,16,QChar('0')).toUpper(); colors.append(hex); if(i<100) history.append(hex); }
        for(int i=0;i<32;++i) palettes.append(QJsonObject{{"name",QString("Palette %1").arg(i)},{"colors",colors}});
        QVERIFY(write(path,QJsonDocument(QJsonObject{{"version",1},{"history",history},{"palettes",palettes}}).toJson()));
        ColorTools tool(nullptr,path); tool.remember("#FFFFFF"); QTRY_VERIFY(!tool.busy()); QCOMPARE(tool.history().size(),100); QCOMPARE(tool.history().first(),QString("#FFFFFF")); QVERIFY(!tool.history().contains("#000063"));
        tool.createPalette("Extra"); QTRY_VERIFY(!tool.busy()); QVERIFY(tool.message().contains("Limit"));
        tool.addToPalette("Palette 0"); QTRY_VERIFY(!tool.busy()); QVERIFY(tool.message().contains("Limit"));
        QCOMPARE(ColorTools::readStore(path)["state"].toObject()["palettes"].toArray()[0].toObject()["colors"].toArray().size(),128);
    }
    void colorProvidersCaptureCancelAndCopy() {
        QTemporaryDir dir; const auto picker=dir.path()+"/pick", copy=dir.path()+"/copy", path=dir.path()+"/colors.json";
        QVERIFY(write(picker,"#!/bin/sh\nprintf '%s\\n' \"$@\" > '"+dir.path().toUtf8()+"/args'\nprintf '#aabbcc\\n'\n"));
        QVERIFY(write(copy,"#!/bin/sh\ncat > '"+dir.path().toUtf8()+"/copied'\n"));
        for(const auto &p:{picker,copy}) QVERIFY(QFile::setPermissions(p,QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner));
        ColorTools tool(nullptr,path,picker,copy); tool.pick(); QVERIFY(tool.picking()); tool.pick();
        QTRY_VERIFY(!tool.busy()); QCOMPARE(tool.selected(),QString("#AABBCC")); QCOMPARE(tool.history().size(),1); QVERIFY(!QFile::exists(dir.path()+"/copied"));
        QFile args(dir.path()+"/args"); QVERIFY(args.open(QIODevice::ReadOnly)); QCOMPARE(args.readAll(),QByteArray("--format=hex\n--no-fancy\n"));
        tool.copy("rgb"); QTRY_VERIFY(!tool.busy()); QFile copied(dir.path()+"/copied"); QVERIFY(copied.open(QIODevice::ReadOnly)); QCOMPARE(copied.readAll(),QByteArray("rgb(170, 187, 204)"));
        QVERIFY(write(picker,"#!/bin/sh\nexit 2\n")); tool.pick(); QTRY_VERIFY(!tool.busy()); QCOMPARE(tool.history().size(),1); QVERIFY(tool.message().contains("Cancelled"));
        QVERIFY(write(picker,"#!/bin/sh\nprintf 'not a color'\n")); tool.pick(); QTRY_VERIFY(!tool.busy()); QVERIFY(tool.message().contains("failed")); QCOMPARE(tool.selected(),QString("#AABBCC"));
        QVERIFY(write(picker,"#!/bin/sh\nhead -c 1000 /dev/zero\n")); tool.pick(); QTRY_VERIFY(!tool.busy()); QVERIFY(tool.message().contains("failed"));
        tool.pick(); tool.cancel(); QTRY_VERIFY(!tool.busy()); QVERIFY(!tool.picking());
        ColorTools missing(nullptr,path,"/missing-picker","/missing-copy"); missing.pick(); QTRY_VERIFY(!missing.busy()); QVERIFY(missing.message().contains("hyprpicker"));
        missing.select("#000000"); missing.copy("hex"); QTRY_VERIFY(!missing.busy()); QVERIFY(missing.message().contains("wl-clipboard"));
    }
    void colorWindowAddsPalettesAndConfirmsRemoval() {
        QTemporaryDir dir; Theme theme(dir.path(),nullptr,fakeHyprctl(dir.path()),dir.path()+"/events");
        Translator translator(dir.path()+"/language"); QCoreApplication::installTranslator(&translator);
        ColorTools colors(nullptr,dir.path()+"/colors.json","/missing-picker","/missing-copy");
        QQmlApplicationEngine engine; QStringList warnings;
        connect(&engine,&QQmlEngine::warnings,this,[&](const QList<QQmlError> &errors){for(const auto &error:errors) warnings<<error.toString();});
        engine.rootContext()->setContextProperty("theme",&theme); engine.rootContext()->setContextProperty("colorTools",&colors);
        engine.load(QUrl("qrc:/Colors.qml")); QVERIFY(!engine.rootObjects().isEmpty());
        auto *window=qobject_cast<QQuickWindow *>(engine.rootObjects().first()); QVERIFY(window); QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate(); QVERIFY(QTest::qWaitForWindowActive(window)); QTRY_VERIFY(!colors.busy());
        auto *hex=item(window->contentItem(),"colorHex"); QVERIFY(hex); hex->setProperty("text","#7AA2F7"); hex->forceActiveFocus(); QTest::keyClick(window,Qt::Key_Return); QTRY_VERIFY(!colors.busy()); QCOMPARE(colors.selected(),QString("#7AA2F7"));
        QTest::keyClick(window,Qt::Key_N,Qt::ControlModifier); auto *dialog=window->findChild<QObject *>("paletteNaming"); QTRY_VERIFY(dialog->property("opened").toBool());
        auto *field=item(window->contentItem(),"paletteNameField"); QVERIFY(field); field->setProperty("text","Evening sky"); QTest::keyClick(window,Qt::Key_Return); QTRY_VERIFY(!dialog->property("visible").toBool()); QTRY_VERIFY(!colors.busy()); QCOMPARE(colors.palettes().size(),1);
        colors.addToPalette("Evening sky"); QTRY_VERIFY(!colors.busy());
        if(const auto shot=qEnvironmentVariable("WESTFARTHING_COLORS_SCREENSHOT"); !shot.isEmpty()){QTest::qWait(150); QVERIFY(window->grabWindow().save(shot));}
        QVERIFY(QMetaObject::invokeMethod(window,"confirmDelete",Q_ARG(QVariant,"palette")));
        auto *removal=window->findChild<QObject *>("colorRemoval"); QTRY_VERIFY(removal->property("opened").toBool());
        QTest::keyClick(window,Qt::Key_Escape); QTRY_VERIFY(!removal->property("visible").toBool()); QCOMPARE(colors.palettes().size(),1);
        QTest::keyClick(window,Qt::Key_P,Qt::ControlModifier); QTRY_VERIFY(!colors.busy()); QTRY_VERIFY(window->isVisible()); QVERIFY(colors.message().contains("hyprpicker"));
        window->requestActivate(); QVERIFY(QTest::qWaitForWindowActive(window));
        QTest::keyClick(window,Qt::Key_F1); QTRY_VERIFY(window->findChild<QObject *>("colorsHelp")->property("opened").toBool());
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join('\n')));
    }
    void colorCliNeedsNoDisplay() {
        QTemporaryDir dir; QProcess process; auto env=QProcessEnvironment::systemEnvironment(); env.remove("DISPLAY"); env.remove("WAYLAND_DISPLAY"); env.remove("QT_QPA_PLATFORM"); env.insert("XDG_DATA_HOME",dir.path());
        process.setProcessEnvironment(env); process.start(QCoreApplication::applicationDirPath()+"/westfarthing",{"colors","--hex","#FF0000","--json"});
        QVERIFY(process.waitForFinished(10000)); QCOMPARE(process.exitCode(),0); QCOMPARE(QJsonDocument::fromJson(process.readAllStandardOutput()).object()["rgb"].toString(),QString("rgb(255, 0, 0)"));
        process.start(QCoreApplication::applicationDirPath()+"/westfarthing",{"colors","--json"}); QVERIFY(process.waitForFinished(10000)); QCOMPARE(process.exitCode(),0); QVERIFY(QJsonDocument::fromJson(process.readAllStandardOutput()).object()["state"].toObject()["history"].toArray().isEmpty());
    }
    void clipboardConversionsPreserveTextAndJsonTokens() {
        const QString source = QString::fromUtf8("🌳 café\u00a0line\nعربي");
        QCOMPARE(ClipboardTools::transform(source, "plain-text")["result"].toString(), source);
        const auto escaped = ClipboardTools::transform(source, "json-string")["result"].toString();
        QCOMPARE(QJsonDocument::fromJson(("[" + escaped + "]").toUtf8()).array()[0].toString(), source);
        const QString json = "{\"z\":900719925474099312345,\"a\":1e+100,\"z\":\"é\",\"nested\":[true,null]}";
        const auto pretty = ClipboardTools::transform(json, "json-format");
        QVERIFY(pretty["valid"].toBool());
        QCOMPARE(ClipboardTools::transform(pretty["result"].toString(), "json-compact")["result"].toString(), json);
        for (const QString &scalar : {QString("42"), QString("null"), QString("true"), QString("\"hi\"")})
            QCOMPARE(ClipboardTools::transform(scalar, "json-format")["result"].toString(), scalar);
        for (const QString &bad : {QString(), QString("{oops}"), QString("1,2"), QString("[1,]"), QString("/* x */null")})
            QVERIFY(!ClipboardTools::transform(bad, "json-format")["valid"].toBool());
    }
    void clipboardMarkupAndLimits() {
        const auto html = ClipboardTools::transform("<p><b>Hello</b> &amp; world</p><script>alert(1)</script>", "html-text");
        QVERIFY(html["valid"].toBool()); QCOMPARE(html["result"].toString(), QString("Hello & world"));
        QVERIFY(ClipboardTools::transform("<b>Hello</b>", "html-markdown")["result"].toString().contains("**Hello**"));
        QVERIFY(ClipboardTools::transform("**Hello**", "markdown-html")["result"].toString().contains("Hello"));
        QCOMPARE(ClipboardTools::transform("**Hello**", "markdown-text")["result"].toString(), QString("Hello"));
        QVERIFY(!ClipboardTools::transform("x", "unknown")["valid"].toBool());
        QVERIFY(!ClipboardTools::transform(QString(ClipboardTools::InputLimit+1,'x'), "plain-text")["valid"].toBool());
        QVERIFY(ClipboardTools::transform(QString(ClipboardTools::InputLimit,'x'), "plain-text")["valid"].toBool());
        QVERIFY(!ClipboardTools::transform(QString(ClipboardTools::InputLimit,'\0'), "json-string")["valid"].toBool());
    }
    void clipboardPreviewInvalidationAndCancellation() {
        ClipboardTools tools(nullptr, "/missing-paste", "/missing-copy");
        tools.setSource("{\"x\":1}"); tools.setMode("json-format"); tools.preview();
        QTRY_VERIFY(!tools.busy()); QVERIFY(tools.ready()); QVERIFY(!tools.result().isEmpty());
        tools.setSource("invalid"); QVERIFY(!tools.ready()); QVERIFY(tools.result().isEmpty());
        tools.preview(); QTRY_VERIFY(!tools.busy()); QVERIFY(!tools.ready()); QVERIFY(!tools.message().isEmpty());
        tools.setMode("plain-text"); tools.preview(); tools.cancel(); QTRY_VERIFY(!tools.busy()); QVERIFY(!tools.ready());
        tools.preview(); QTRY_VERIFY(tools.ready());
        tools.copyResult(); QTRY_VERIFY(!tools.busy()); QVERIFY(!tools.copied()); QVERIFY(tools.ready());
        tools.readClipboard(); QTRY_VERIFY(!tools.busy()); QCOMPARE(tools.source(),QString("invalid"));
        tools.clear(); QVERIFY(tools.source().isEmpty()); QVERIFY(tools.result().isEmpty());
    }
    void clipboardProvidersAreExplicitAndBounded() {
        QTemporaryDir dir; const auto paste=dir.path()+"/paste", copy=dir.path()+"/copy";
        QVERIFY(write(paste, "#!/bin/sh\nprintf '<b>Clipboard</b>'\n"));
        QVERIFY(write(copy, "#!/bin/sh\ncat > '"+dir.path().toUtf8()+"/copied'\n"));
        for (const auto &path : {paste,copy}) QVERIFY(QFile::setPermissions(path,QFile::ReadOwner|QFile::WriteOwner|QFile::ExeOwner));
        ClipboardTools tools(nullptr,paste,copy); QVERIFY(tools.source().isEmpty()); QVERIFY(!QFile::exists(dir.path()+"/copied"));
        tools.setMode("html-text"); tools.readClipboard(); QTRY_VERIFY(!tools.busy()); QCOMPARE(tools.source(),QString("<b>Clipboard</b>"));
        tools.preview(); QTRY_VERIFY(tools.ready()); QCOMPARE(tools.result(),QString("Clipboard"));
        QVERIFY(!QFile::exists(dir.path()+"/copied")); tools.copyResult(); QTRY_VERIFY(!tools.busy()); QVERIFY(tools.copied());
        QFile copied(dir.path()+"/copied"); QVERIFY(copied.open(QIODevice::ReadOnly)); QCOMPARE(copied.readAll(),QByteArray("Clipboard"));
        QVERIFY(write(paste,"#!/bin/sh\nhead -c 300000 /dev/zero\n"));
        tools.readClipboard(); QTRY_VERIFY(!tools.busy()); QCOMPARE(tools.source(),QString("<b>Clipboard</b>")); QVERIFY(tools.message().contains("256"));
        QVERIFY(write(paste,"#!/bin/sh\nprintf '\\377'\n"));
        tools.readClipboard(); QTRY_VERIFY(!tools.busy()); QVERIFY(tools.message().contains("UTF-8"));
        QVERIFY(write(paste,"#!/bin/sh\nexec sleep 30\n"));
        tools.readClipboard(); tools.cancel(); QTRY_VERIFY(!tools.busy()); QCOMPARE(tools.source(),QString("<b>Clipboard</b>"));
    }
    void clipboardWindowPreviewsAndGuardsDraft() {
        QTemporaryDir dir; Theme theme(dir.path(),nullptr,fakeHyprctl(dir.path()),dir.path()+"/events");
        Translator translator(dir.path()+"/language"); QCoreApplication::installTranslator(&translator);
        ClipboardTools tools(nullptr,"/missing-paste","/missing-copy");
        QQmlApplicationEngine engine; QStringList warnings;
        connect(&engine,&QQmlEngine::warnings,this,[&](const QList<QQmlError> &errors){for(const auto &error:errors) warnings<<error.toString();});
        engine.rootContext()->setContextProperty("theme",&theme);
        engine.rootContext()->setContextProperty("clipboardTools",&tools);
        engine.load(QUrl("qrc:/Clipboard.qml")); QVERIFY(!engine.rootObjects().isEmpty());
        auto *window=qobject_cast<QQuickWindow *>(engine.rootObjects().first()); QVERIFY(window); QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate(); QVERIFY(QTest::qWaitForWindowActive(window));
        auto *source=item(window->contentItem(),"clipboardSource"); QVERIFY(source); source->forceActiveFocus();
        source->setProperty("text", "{\"name\":\"Raccoon\",\"local\":true}");
        QTest::keyClick(window,Qt::Key_End); QTest::keyClick(window,Qt::Key_Space);
        tools.setMode("json-format"); QTest::keyClick(window,Qt::Key_Return,Qt::ControlModifier);
        QTRY_VERIFY(tools.ready()); QVERIFY(tools.result().contains("\n"));
        if(const auto shot=qEnvironmentVariable("WESTFARTHING_CLIPBOARD_SCREENSHOT"); !shot.isEmpty()){QTest::qWait(150); QVERIFY(window->grabWindow().save(shot));}
        tools.setSource(QString::fromUtf8("a\u00a0b\n🌳\u2029z")); QTRY_COMPARE(tools.source(),QString::fromUtf8("a\u00a0b\n🌳\u2029z"));
        QVERIFY(!tools.ready());
        QTest::keyClick(window,Qt::Key_W,Qt::ControlModifier);
        QTRY_VERIFY(window->findChild<QObject *>("clipboardDiscard")->property("opened").toBool());
        if(const auto shot=qEnvironmentVariable("WESTFARTHING_CLIPBOARD_DISCARD_SCREENSHOT"); !shot.isEmpty()){QTest::qWait(150); QVERIFY(window->grabWindow().save(shot));}
        QTest::keyClick(window,Qt::Key_Escape); QTRY_VERIFY(!window->findChild<QObject *>("clipboardDiscard")->property("visible").toBool());
        QVERIFY(window->isVisible()); QVERIFY(!tools.source().isEmpty());
        QTest::keyClick(window,Qt::Key_F1); QTRY_VERIFY(window->findChild<QObject *>("clipboardHelp")->property("opened").toBool());
        QTest::keyClick(window,Qt::Key_Escape);
        QTRY_VERIFY(!window->findChild<QObject *>("clipboardHelp")->property("visible").toBool());
        QTest::keyClick(window,Qt::Key_W,Qt::ControlModifier);
        auto *dialog=window->findChild<QObject *>("clipboardDiscard"); QTRY_VERIFY(dialog->property("opened").toBool());
        QVERIFY(QMetaObject::invokeMethod(dialog,"discarded")); QTRY_VERIFY(!window->isVisible()); QVERIFY(tools.source().isEmpty());
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join('\n')));
    }
    void clipboardCliUsesStdinWithoutDisplay() {
        QProcess process; auto env=QProcessEnvironment::systemEnvironment(); env.remove("DISPLAY"); env.remove("WAYLAND_DISPLAY"); env.remove("QT_QPA_PLATFORM");
        process.setProcessEnvironment(env); process.start(QCoreApplication::applicationDirPath()+"/westfarthing",{"transform","--mode","json-format","--json"});
        QVERIFY(process.waitForStarted()); process.write("{\"x\":1}"); process.closeWriteChannel();
        QVERIFY(process.waitForFinished(10000)); QCOMPARE(process.exitCode(),0);
        const auto result=QJsonDocument::fromJson(process.readAllStandardOutput()).object(); QVERIFY(result["valid"].toBool()); QVERIFY(result["result"].toString().contains("\n"));
    }
    void inspectorMatchesIdentityAndMaps() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const auto target = dir.path() + "/held file.txt";
        QVERIFY(write(target, "content"));
        const auto alias = dir.path() + "/alias";
        QVERIFY(::link(QFile::encodeName(target).constData(), QFile::encodeName(alias).constData()) == 0);
        const auto proc = dir.path() + "/proc";
        QVERIFY(fakeProcess(proc, 123, "editor (test)"));
        QVERIFY(QFile::link(alias, proc + "/123/fd/9"));
        QVERIFY(QFile::link(target, proc + "/123/exe"));
        struct stat st{}; QVERIFY(::stat(QFile::encodeName(target).constData(), &st) == 0);
        const QByteArray map = "1000-2000 r--p 00000000 " + QByteArray::number(major(st.st_dev),16) + ":" + QByteArray::number(minor(st.st_dev),16)
            + " " + QByteArray::number(st.st_ino) + " " + QFile::encodeName(target) + " (deleted)\n";
        QVERIFY(write(proc + "/123/maps", map + map));
        std::atomic_bool cancel{false};
        const auto result = FileInspector::scan(QUrl::fromLocalFile(target), cancel, proc);
        QVERIFY(result["error"].toString().isEmpty());
        QCOMPARE(result["unavailable"].toInt(), 0);
        const auto rows = result["processes"].toArray(); QCOMPARE(rows.size(), 1);
        const auto row = rows[0].toObject(); QCOMPARE(row["name"].toString(), QString("editor (test)"));
        QCOMPARE(row["pid"].toInt(), 123); QCOMPARE(row["uid"].toInt(), 65534);
        QCOMPARE(row["startTime"].toString(), QString("12345"));
        QCOMPARE(row["uses"].toArray().size(), 3);
    }
    void inspectorFolderBoundariesAndNamespaces() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const auto folder = dir.path() + "/work"; QVERIFY(QDir().mkdir(folder));
        QVERIFY(QDir().mkdir(dir.path() + "/work-other"));
        QVERIFY(write(folder + "/notes", "x")); QVERIFY(write(dir.path() + "/work-other/notes", "x"));
        const auto proc = dir.path() + "/proc";
        for (int pid : {1,2,3}) QVERIFY(fakeProcess(proc, pid));
        QVERIFY(QFile::link(folder + "/notes", proc + "/1/fd/5"));
        QVERIFY(QFile::link(folder, proc + "/1/cwd"));
        QVERIFY(QFile::link(dir.path() + "/work-other/notes", proc + "/2/fd/5"));
        QVERIFY(QFile::link(folder + "/notes", proc + "/3/fd/5"));
        QVERIFY(QFile::remove(proc + "/3/ns/mnt")); QVERIFY(QFile::link("mnt:[99]", proc + "/3/ns/mnt"));
        std::atomic_bool cancel{false};
        const auto result = FileInspector::scan(QUrl::fromLocalFile(folder), cancel, proc);
        QCOMPARE(result["processes"].toArray().size(), 1);
        QCOMPARE(result["processes"].toArray()[0].toObject()["uses"].toArray().size(), 2);
        QCOMPARE(result["unavailable"].toInt(), 1);
    }
    void inspectorPartialCancellationAndInvalidTargets() {
        QTemporaryDir dir; QVERIFY(dir.isValid()); const auto target = dir.path() + "/file"; QVERIFY(write(target, "x"));
        const auto proc = dir.path() + "/proc"; QVERIFY(fakeProcess(proc, 1));
        QVERIFY(QFile::link(target, proc + "/1/fd/5"));
        QVERIFY(write(proc + "/1/maps", "malformed process information"));
        std::atomic_bool cancel{false};
        auto result = FileInspector::scan(QUrl::fromLocalFile(target), cancel, proc);
        QCOMPARE(result["processes"].toArray().size(), 1); QCOMPARE(result["unavailable"].toInt(), 1);
        QVERIFY(result["processes"].toArray()[0].toObject()["partial"].toBool());
        cancel = true; result = FileInspector::scan(QUrl::fromLocalFile(target), cancel, proc);
        QVERIFY(result["cancelled"].toBool()); QVERIFY(result["processes"].toArray().isEmpty());
        cancel = false;
        result = FileInspector::scan(QUrl("https://example.com/file"), cancel, proc); QVERIFY(!result["error"].toString().isEmpty());
        result = FileInspector::scan(QUrl::fromLocalFile(target + ".absent"), cancel, proc); QVERIFY(!result["error"].toString().isEmpty());
        result = FileInspector::scan(QUrl::fromLocalFile(target), cancel, proc + "/missing"); QVERIFY(!result["error"].toString().isEmpty());
        QVERIFY(QFile::remove(proc + "/1/stat"));
        result = FileInspector::scan(QUrl::fromLocalFile(target), cancel, proc); QVERIFY(result["processes"].toArray().isEmpty()); QVERIFY(result["unavailable"].toInt() > 0);
    }
    void inspectorLimitsReferencesAndReadsLiveMaps() {
        QTemporaryDir dir; QVERIFY(dir.isValid()); const auto target = dir.path() + "/file"; QVERIFY(write(target, QByteArray(4096,'x')));
        const auto proc = dir.path() + "/proc"; QVERIFY(fakeProcess(proc, 1));
        for (int i=0; i<70; ++i) QVERIFY(QFile::link(target, proc + "/1/fd/" + QString::number(i)));
        std::atomic_bool cancel{false};
        auto result = FileInspector::scan(QUrl::fromLocalFile(target), cancel, proc);
        QVERIFY(result["limited"].toBool()); QCOMPARE(result["processes"].toArray()[0].toObject()["uses"].toArray().size(),64);
        QFile file(target); QVERIFY(file.open(QIODevice::ReadOnly));
        void *mapping = ::mmap(nullptr,4096,PROT_READ,MAP_PRIVATE,file.handle(),0); QVERIFY(mapping != MAP_FAILED);
        result = FileInspector::scan(QUrl::fromLocalFile(target), cancel);
        bool foundFd = false, foundMap = false;
        for (const auto &value : result["processes"].toArray()) if (value.toObject()["pid"].toInt() == int(::getpid()))
            for (const auto &use : value.toObject()["uses"].toArray()) {
                foundFd |= use.toObject()["kind"] == "fd";
                foundMap |= use.toObject()["kind"] == "map";
            }
        QVERIFY(foundFd); QVERIFY(foundMap);
        file.close(); result = FileInspector::scan(QUrl::fromLocalFile(target), cancel);
        foundFd = false; foundMap = false;
        for (const auto &value : result["processes"].toArray()) if (value.toObject()["pid"].toInt() == int(::getpid()))
            for (const auto &use : value.toObject()["uses"].toArray()) {
                foundFd |= use.toObject()["kind"] == "fd";
                foundMap |= use.toObject()["kind"] == "map";
            }
        QCOMPARE(::munmap(mapping,4096),0); QVERIFY(!foundFd); QVERIFY(foundMap);
    }
    void inspectorReportsPermissionDenied() {
        QTemporaryDir dir; QVERIFY(dir.isValid()); const auto target=dir.path()+"/file"; QVERIFY(write(target,"x"));
        const auto proc=dir.path()+"/proc"; QVERIFY(fakeProcess(proc,1));
        QVERIFY(QFile::link(target,proc+"/1/fd/5"));
        QVERIFY(QFile::setPermissions(proc+"/1/maps",{}));
        std::atomic_bool cancel{false}; const auto result=FileInspector::scan(QUrl::fromLocalFile(target),cancel,proc);
        QVERIFY(QFile::setPermissions(proc+"/1/maps",QFile::ReadOwner|QFile::WriteOwner));
        QCOMPARE(result["processes"].toArray().size(),1); QCOMPARE(result["unavailable"].toInt(),1);
        QVERIFY(result["processes"].toArray()[0].toObject()["partial"].toBool());
    }
    void inspectorWindowRefreshesSnapshot() {
        QTemporaryDir dir; QVERIFY(dir.isValid()); const auto target=dir.path()+"/report.txt"; QVERIFY(write(target,"text"));
        const auto proc=dir.path()+"/proc"; QVERIFY(fakeProcess(proc,321,"Text Editor")); QVERIFY(QFile::link(target,proc+"/321/fd/7"));
        Theme theme(dir.path(),nullptr,fakeHyprctl(dir.path()),dir.path()+"/events");
        FileInspector inspector(nullptr,proc); PortalFilePicker picker(nullptr,"org.westfarthing.TestMissingPortal");
        QQmlApplicationEngine engine; QStringList warnings;
        connect(&engine,&QQmlEngine::warnings,this,[&](const QList<QQmlError> &errors){for(const auto &error:errors) warnings<<error.toString();});
        engine.rootContext()->setContextProperty("theme",&theme);
        engine.rootContext()->setContextProperty("inspector",&inspector);
        engine.rootContext()->setContextProperty("inspectorPicker",&picker);
        engine.rootContext()->setContextProperty("initialInspectTarget",QUrl::fromLocalFile(target));
        engine.load(QUrl("qrc:/Inspector.qml")); QVERIFY(!engine.rootObjects().isEmpty());
        auto *window=qobject_cast<QQuickWindow *>(engine.rootObjects().first()); QVERIFY(window); QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate(); QVERIFY(QTest::qWaitForWindowActive(window));
        QTRY_VERIFY(!inspector.busy()); QCOMPARE(inspector.rows().size(),1);
        auto *details=item(window->contentItem(),"inspectorDetails"); QVERIFY(details); QVERIFY(details->property("text").toString().contains("report.txt"));
        if(const auto shot=qEnvironmentVariable("WESTFARTHING_INSPECTOR_SCREENSHOT"); !shot.isEmpty()){QTest::qWait(150); QVERIFY(window->grabWindow().save(shot));}
        QVERIFY(QFile::remove(proc+"/321/fd/7")); QTest::keyClick(window,Qt::Key_F5);
        QTRY_VERIFY(!inspector.busy()); QTRY_COMPARE(inspector.rows().size(),0);
        QTest::keyClick(window,Qt::Key_F1); QTRY_VERIFY(window->findChild<QObject *>("inspectorHelp")->property("opened").toBool());
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join('\n')));
    }
    void inspectorCliWorksWithoutDisplay() {
        QTemporaryDir dir; const auto target=dir.path()+"/file"; QVERIFY(write(target,"x"));
        QProcess process; auto env=QProcessEnvironment::systemEnvironment(); env.remove("DISPLAY"); env.remove("WAYLAND_DISPLAY"); env.remove("QT_QPA_PLATFORM");
        process.setProcessEnvironment(env); process.start(QCoreApplication::applicationDirPath()+"/westfarthing",{"inspect","--json","--",target});
        QVERIFY(process.waitForFinished(10000)); QCOMPARE(process.exitCode(),0);
        const auto result=QJsonDocument::fromJson(process.readAllStandardOutput()).object();
        QVERIFY(result.contains("processes")); QVERIFY(result.contains("unavailable")); QVERIFY(result["error"].toString().isEmpty());
    }
    void integrationListNeedsNoDisplay() {
        QProcess process;
        auto env = QProcessEnvironment::systemEnvironment();
        env.remove("DISPLAY");
        env.remove("WAYLAND_DISPLAY");
        env.remove("QT_QPA_PLATFORM");
        process.setProcessEnvironment(env);
        process.start(QCoreApplication::applicationDirPath() + "/westfarthing", {"list", "--json"});
        QVERIFY(process.waitForFinished(3000));
        QCOMPARE(process.exitCode(), 0);
        const auto catalog = QJsonDocument::fromJson(process.readAllStandardOutput()).array();
        QCOMPARE(catalog.size(), 4);
        QCOMPARE(catalog[0].toObject()["id"].toString(), QString("color-picker"));
        process.start(QCoreApplication::applicationDirPath() + "/westfarthing", {"list", "--invalid"});
        QVERIFY(process.waitForFinished(3000));
        QCOMPARE(process.exitCode(), 1);
    }
    void cleanup() {
        QDBusConnection::sessionBus().unregisterObject("/org/freedesktop/ScreenSaver");
        QDBusConnection::sessionBus().unregisterService(service);
    }
    void awakeStopsAndReleasesItsConnection() {
        Backend backend(nullptr, service);
        backend.start(0);
        QTRY_VERIFY(backend.active());
        QVERIFY(!backend.endsAt().isValid());
        const auto owner = idle.owner;
        QVERIFY(QDBusConnection::sessionBus().interface()->isServiceRegistered(owner).value());
        backend.stop();
        QVERIFY(!backend.active());
        QTRY_VERIFY(!QDBusConnection::sessionBus().interface()->isServiceRegistered(owner).value());
    }
    void trayControlsSessionWithoutAWindow() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        Backend backend(nullptr, service);
        Tray tray(backend, translator);
        QAction *start = nullptr, *stop = nullptr;
        for (auto *action : tray.menu().actions()) {
            if (action->data().isValid() && action->data().toInt() == 1800)
                start = action;
            if (action->text() == "Stop Owl") stop = action;
        }
        QVERIFY(start);
        QVERIFY(stop);
        QVERIFY(!tray.menu().isVisible());
        QVERIFY(!stop->isEnabled());
        start->trigger();
        QTRY_VERIFY(backend.active());
        QVERIFY(backend.endsAt().isValid());
        QVERIFY(!start->isEnabled());
        QVERIFY(stop->isEnabled());
        const QString owner = idle.owner;
        stop->trigger();
        QVERIFY(!backend.active());
        QVERIFY(start->isEnabled());
        QVERIFY(!stop->isEnabled());
        QTRY_VERIFY(!QDBusConnection::sessionBus().interface()->isServiceRegistered(owner).value());
    }
    void destructionReleasesSession() {
        QString owner;
        {
            Backend backend(nullptr, service);
            backend.start(0);
            QTRY_VERIFY(backend.active());
            owner = idle.owner;
        }
        QTRY_VERIFY(!QDBusConnection::sessionBus().interface()->isServiceRegistered(owner).value());
    }
    void timedSessionExpires() {
        Backend backend(nullptr, service);
        backend.start(1);
        QTRY_VERIFY(backend.active());
        QVERIFY(backend.endsAt().isValid());
        QTRY_VERIFY_WITH_TIMEOUT(!backend.active(), 2000);
    }
    void missingServiceFailsVisibly() {
        Backend backend(nullptr, "org.westfarthing.Missing");
        backend.start(0);
        QTRY_VERIFY(!backend.busy());
        QVERIFY(!backend.active());
        QVERIFY(!backend.error().isEmpty());
    }
    void duplicateStartAndPendingStop() {
        Backend backend(nullptr, service);
        const int before = idle.requests;
        backend.start(0);
        backend.start(0);
        QTRY_VERIFY(backend.active());
        QCOMPARE(idle.requests, before + 1);
        backend.stop();
        backend.start(0);
        backend.stop();
        QTest::qWait(100);
        QVERIFY(!backend.active());
        backend.start(-1);
        QVERIFY(!backend.error().isEmpty());
    }
    void serviceLossEndsSession() {
        Backend backend(nullptr, service);
        backend.start(0);
        QTRY_VERIFY(backend.active());
        QDBusConnection::sessionBus().unregisterService(service);
        QTRY_VERIFY(!backend.active());
        QVERIFY(!backend.error().isEmpty());
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }



    void resizePortalSelectsImagesAndDirectorySeparately() {
        const QString service = "org.westfarthing.TestFileChooser";
        auto bus = QDBusConnection::sessionBus(); FakeFileChooser portal;
        QVERIFY(bus.registerService(service));
        QVERIFY(bus.registerObject("/org/freedesktop/portal/desktop", &portal, QDBusConnection::ExportAllSlots));
        PortalFilePicker picker(nullptr, service); QSignalSpy selected(&picker, &FilePicker::selected);
        QSignalSpy failures(&picker, &FilePicker::failed);
        picker.openImages(); QTRY_COMPARE(selected.count(), 1);
        QVERIFY(portal.options["multiple"].toBool()); QVERIFY(!portal.options["directory"].toBool());
        QCOMPARE(selected[0][0].value<QList<QUrl>>().size(), 2);
        picker.openFolder(); QTRY_COMPARE(selected.count(), 2);
        QVERIFY(!portal.options["multiple"].toBool()); QVERIFY(portal.options["directory"].toBool());
        QCOMPARE(selected[1][0].value<QList<QUrl>>().first(), QUrl("file:///tmp/output"));
        QVERIFY(failures.isEmpty());
        selected.clear(); picker.openFile(); QTRY_COMPARE(selected.size(), 1);
        QVERIFY(!portal.options["multiple"].toBool()); QVERIFY(!portal.options["directory"].toBool());
        picker.openDirectory(); QTRY_COMPARE(selected.size(), 2);
        QVERIFY(portal.options["directory"].toBool()); QCOMPARE(portal.title, QString("Select a folder"));
        bus.unregisterObject("/org/freedesktop/portal/desktop"); bus.unregisterService(service);
    }

    void resizeFitCropAndTransparency() {
        QImage source(100, 50, QImage::Format_ARGB32);
        source.fill(Qt::red);
        QPainter painter(&source); painter.fillRect(25, 0, 50, 50, Qt::green); painter.end();
        ImageResizer::Options o{40, 40, false, "png", 90};
        QCOMPARE(ImageResizer::transform(source, o).size(), QSize(40, 20));
        o.fill = true;
        const auto cropped = ImageResizer::transform(source, o);
        QCOMPARE(cropped.size(), QSize(40, 40));
        QCOMPARE(cropped.pixelColor(0, 20), QColor(Qt::green));
        QCOMPARE(cropped.pixelColor(39, 20), QColor(Qt::green));
        source.fill(Qt::transparent);
        QCOMPARE(ImageResizer::transform(source, o).pixelColor(10, 10).alpha(), 0);
        o.format = "jpeg";
        QCOMPARE(ImageResizer::transform(source, o).pixelColor(10, 10), QColor(Qt::white));
        o.width = 0; QVERIFY(ImageResizer::transform(source, o).isNull());
    }

    void resizeExportsCopiesAndHonorsExif() {
        QTemporaryDir dir;
        const QString input = dir.filePath("landscape.jpg");
        QImage source(80, 40, QImage::Format_RGB32); source.fill(Qt::red);
        QByteArray jpeg; QBuffer buffer(&jpeg); QVERIFY(buffer.open(QIODevice::WriteOnly)); QVERIFY(source.save(&buffer, "JPEG"));
        // A little-endian EXIF IFD with orientation 6 (90 degrees clockwise).
        const auto exif = QByteArray::fromHex("ffe1002245786966000049492a0008000000010012010300010000000600000000000000");
        jpeg.insert(2, exif); QVERIFY(write(input, jpeg));
        ImageResizer::Options o{100, 100, false, "png", 90}; QString error; std::atomic_bool cancel{false};
        const auto plan = ImageResizer::plan({QUrl::fromLocalFile(input)}, QUrl::fromLocalFile(dir.path()), o, error, cancel);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(plan[0].toObject()["sourceWidth"].toInt(), 40);
        QCOMPARE(plan[0].toObject()["sourceHeight"].toInt(), 80);
        const auto result = ImageResizer::execute(plan, o, error, cancel);
        QVERIFY2(error.isEmpty(), qPrintable(error)); QVERIFY(result[0].toObject()["saved"].toBool());
        const QImage output(plan[0].toObject()["output"].toString()); QCOMPARE(output.size(), QSize(50, 100));
        QFile file(input); QVERIFY(file.open(QIODevice::ReadOnly)); QCOMPARE(file.readAll(), jpeg);
        QVERIFY(QDir(dir.path()).entryList({".westfarthing-resize-*"}, QDir::Dirs | QDir::Hidden).isEmpty());
        o.format = "jpeg";
        const auto jpegPlan = ImageResizer::plan({QUrl::fromLocalFile(input)}, QUrl::fromLocalFile(dir.path()), o, error, cancel);
        QVERIFY(error.isEmpty()); ImageResizer::execute(jpegPlan, o, error, cancel); QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(QImage(jpegPlan[0].toObject()["output"].toString()).size(), QSize(50,100));
    }

    void resizeRejectsConflictsInvalidAndChangedSources() {
        QTemporaryDir dir; QVERIFY(QDir(dir.path()).mkdir("other"));
        const QString a = dir.filePath("sample.png"), b = dir.filePath("other/sample.png");
        QImage source(80, 40, QImage::Format_ARGB32); source.fill(Qt::transparent);
        QVERIFY(source.save(a)); QVERIFY(source.save(b));
        ImageResizer::Options o{40,40,false,"png",90}; QString error; std::atomic_bool cancel{false};
        auto plan = ImageResizer::plan({QUrl::fromLocalFile(a),QUrl::fromLocalFile(b)},QUrl::fromLocalFile(dir.path()),o,error,cancel);
        QVERIFY(!error.isEmpty()); QVERIFY(!plan[1].toObject()["issue"].toString().isEmpty());
        plan = ImageResizer::plan({QUrl::fromLocalFile(a)},QUrl::fromLocalFile(dir.path()),o,error,cancel); QVERIFY(error.isEmpty());
        source.fill(Qt::blue); QVERIFY(source.save(a));
        ImageResizer::execute(plan,o,error,cancel); QVERIFY(error.contains("source image changed"));
        QVERIFY(!QFile::exists(plan[0].toObject()["output"].toString()));
        const QString corrupt = dir.filePath("broken.png"); QVERIFY(write(corrupt,"not an image"));
        ImageResizer::plan({QUrl::fromLocalFile(corrupt)},QUrl::fromLocalFile(dir.path()),o,error,cancel); QVERIFY(!error.isEmpty());
        o.width = 16384; o.height = 16384;
        ImageResizer::plan({QUrl::fromLocalFile(a)},QUrl::fromLocalFile(dir.path()),o,error,cancel); QVERIFY(!error.isEmpty());
    }

    void resizeCancelsAndNeverOverwritesLateConflicts() {
        QTemporaryDir dir; QImage source(40,20,QImage::Format_RGB32); source.fill(Qt::green);
        const QString a = dir.filePath("one.png"), b = dir.filePath("two.png"); QVERIFY(source.save(a)); QVERIFY(source.save(b));
        ImageResizer::Options o{20,20,false,"png",90}; QString error; std::atomic_bool cancel{false};
        const auto plan = ImageResizer::plan({QUrl::fromLocalFile(a),QUrl::fromLocalFile(b)},QUrl::fromLocalFile(dir.path()),o,error,cancel);
        QVERIFY(error.isEmpty());
        const QString first = plan[0].toObject()["output"].toString(), second = plan[1].toObject()["output"].toString();
        auto result = ImageResizer::execute(plan,o,error,cancel,[&](int count) { if (count == 1) cancel = true; });
        QVERIFY(error.startsWith("Canceled")); QVERIFY(result[0].toObject()["saved"].toBool());
        QVERIFY(QFile::exists(first)); QVERIFY(!QFile::exists(second)); QVERIFY(QFile::remove(first)); cancel = false;
        result = ImageResizer::execute(plan,o,error,cancel,[&](int count) { if (count == 1) QVERIFY(write(second,"unrelated file")); });
        QVERIFY(!error.isEmpty()); QVERIFY(result[0].toObject()["saved"].toBool()); QVERIFY(!result[1].toObject()["saved"].toBool());
        QFile existing(second); QVERIFY(existing.open(QIODevice::ReadOnly)); QCOMPARE(existing.readAll(), QByteArray("unrelated file"));
        QVERIFY(QDir(dir.path()).entryList({".westfarthing-resize-*"}, QDir::Dirs | QDir::Hidden).isEmpty());
        QVERIFY(QFile::exists(a)); QVERIFY(QFile::exists(b));
    }

    void resizeRejectsSourceReplacedByPipe() {
        QTemporaryDir dir; const QString path = dir.filePath("source.png");
        QImage image(10,10,QImage::Format_RGB32); image.fill(Qt::red); QVERIFY(image.save(path));
        ImageResizer::Options options{5,5,false,"png",90}; QString error; std::atomic_bool cancel{false};
        const auto plan = ImageResizer::plan({QUrl::fromLocalFile(path)},QUrl::fromLocalFile(dir.path()),options,error,cancel);
        QVERIFY(error.isEmpty()); QVERIFY(QFile::remove(path));
        QCOMPARE(::mkfifo(QFile::encodeName(path).constData(),0600),0);
        ImageResizer::execute(plan,options,error,cancel);
        QVERIFY(error.startsWith("Cannot read image:"));
        QVERIFY(!QFile::exists(plan[0].toObject()["output"].toString()));
    }

    void resizeRejectsAnimatedPng() {
        QTemporaryDir dir; QImage image(2,2,QImage::Format_RGB32); image.fill(Qt::red);
        QByteArray png; QBuffer buffer(&png); QVERIFY(buffer.open(QIODevice::WriteOnly)); QVERIFY(image.save(&buffer,"PNG"));
        // APNG animation control: two frames, infinite plays, plus its CRC.
        png.insert(33, QByteArray::fromHex("000000086163544c0000000200000000f38d9370"));
        const QString path = dir.filePath("animated.png"); QVERIFY(write(path,png));
        QString error; std::atomic_bool cancel{false};
        const auto plan = ImageResizer::plan({QUrl::fromLocalFile(path)},QUrl::fromLocalFile(dir.path()),{},error,cancel);
        QVERIFY(!error.isEmpty()); QCOMPARE(plan[0].toObject()["issue"].toString(),QString("Animated images are not supported."));
    }

    void resizePreviewCliNeedsNoDisplay() {
        QTemporaryDir dir; const QString path = dir.filePath("source.png");
        QImage image(60,40,QImage::Format_RGB32); image.fill(Qt::red); QVERIFY(image.save(path));
        QProcess process; auto env = QProcessEnvironment::systemEnvironment();
        env.remove("DISPLAY"); env.remove("WAYLAND_DISPLAY"); env.remove("QT_QPA_PLATFORM"); process.setProcessEnvironment(env);
        process.start(QCoreApplication::applicationDirPath()+"/westfarthing", {"resize-preview","--output",dir.path(),"--width","30","--height","30","--",path});
        QVERIFY(process.waitForFinished()); QCOMPARE(process.exitCode(),0);
        auto json=QJsonDocument::fromJson(process.readAllStandardOutput()).object(); QVERIFY(json["valid"].toBool());
        QCOMPARE(json["files"].toArray()[0].toObject()["height"].toInt(),20);
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files).size(),1);
    }

    void resizeWindowPreviewsAndConfirmsExport() {
        QTemporaryDir dir; const QString path=dir.filePath("shire.png");
        QImage image(320,180,QImage::Format_RGB32); image.fill(QColor("#72a3bd"));
        QPainter painter(&image); painter.fillRect(0,110,320,70,QColor("#508249")); painter.setBrush(QColor("#f4d76e")); painter.setPen(Qt::NoPen); painter.drawEllipse(240,20,40,40); painter.end(); QVERIFY(image.save(path));
        Translator translator(dir.filePath("language")); QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path()); ImageResizer resizer; PortalFilePicker images(nullptr,"org.westfarthing.TestMissingPortal"), folder(nullptr,"org.westfarthing.TestMissingPortal");
        QQmlApplicationEngine engine; QStringList warnings;
        connect(&engine,&QQmlEngine::warnings,this,[&](const QList<QQmlError> &errors) { for (const auto &e:errors) warnings<<e.toString(); });
        engine.rootContext()->setContextProperty("theme",&theme); engine.rootContext()->setContextProperty("resizer",&resizer);
        engine.rootContext()->setContextProperty("imagePicker",&images); engine.rootContext()->setContextProperty("outputPicker",&folder);
        engine.rootContext()->setContextProperty("initialResizeFiles",QVariant::fromValue(QList<QUrl>{QUrl::fromLocalFile(path)}));
        engine.load(QUrl("qrc:/Resize.qml")); QVERIFY2(!engine.rootObjects().isEmpty(),qPrintable(warnings.join('\n')));
        auto *window=qobject_cast<QQuickWindow *>(engine.rootObjects().first()); QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate(); QVERIFY(QTest::qWaitForWindowActive(window)); window->setProperty("folder",QUrl::fromLocalFile(dir.path()));
        auto *width=item(window->contentItem(),"resizeWidth"); QVERIFY(width); width->setProperty("value",160);
        auto *height=item(window->contentItem(),"resizeHeight"); QVERIFY(height); height->setProperty("value",160);
        QTest::keyClick(window,Qt::Key_Return,Qt::ControlModifier); QTRY_VERIFY(resizer.canExport());
        QCOMPARE(resizer.rows()[0].toMap()["height"].toInt(),90);
        if (const auto shot=qEnvironmentVariable("WESTFARTHING_RESIZE_SCREENSHOT"); !shot.isEmpty()) { QTest::qWait(150); QVERIFY(window->grabWindow().save(shot)); }
        QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier); auto *confirm=window->findChild<QObject *>("resizeConfirm"); QVERIFY(confirm); QTRY_VERIFY(confirm->property("opened").toBool());
        QTest::keyClick(window,Qt::Key_Escape); QTRY_VERIFY(!confirm->property("visible").toBool());
        QCOMPARE(QDir(dir.path()).entryList(QDir::Files).size(),1);
        QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier); QTRY_VERIFY(confirm->property("opened").toBool()); QMetaObject::invokeMethod(confirm,"accept");
        QTRY_VERIFY(!resizer.busy()); QVERIFY(resizer.rows()[0].toMap()["saved"].toBool());
        QVERIFY(QFile::exists(path)); QCOMPARE(QImage(dir.filePath("shire-160x90.png")).size(),QSize(160,90));
        QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join('\n'))); QCoreApplication::removeTranslator(&translator);
    }

    void renamePreviewAndCollisionChecks() {
        QTemporaryDir dir;
        const QString a = dir.filePath("old-one.txt"), b = dir.filePath("OLD-two.txt");
        QVERIFY(write(a, "one")); QVERIFY(write(b, "two"));
        QString error;
        const auto plan = Rename::plan({QUrl::fromLocalFile(a), QUrl::fromLocalFile(b)}, "old", "new", false, false, false, error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        QCOMPARE(plan[0].toObject()["to"].toString(), dir.filePath("new-one.txt"));
        QCOMPARE(plan[1].toObject()["to"].toString(), dir.filePath("new-two.txt"));
        QVERIFY(QFile::exists(a));
        auto collision = Rename::plan({QUrl::fromLocalFile(a), QUrl::fromLocalFile(b)}, ".*", "same", true, true, true, error);
        QVERIFY(!error.isEmpty());
        QVERIFY(!collision.last().toObject()["issue"].toString().isEmpty());
        error.clear();
        Rename::plan({QUrl::fromLocalFile(a)}, "[", "", true, true, false, error);
        QVERIFY(error.startsWith("Invalid regular expression"));
        error.clear();
        const auto invalid = Rename::plan({QUrl::fromLocalFile(a)}, "old", "../new", false, true, false, error);
        QVERIFY(!error.isEmpty());
        QCOMPARE(invalid[0].toObject()["issue"].toString(), QString("Invalid filename"));
        QVERIFY(QFile::link(a, dir.filePath("link.txt")));
        error.clear();
        Rename::plan({QUrl::fromLocalFile(dir.filePath("link.txt"))}, "link", "new", false, true, true, error);
        QVERIFY(!error.isEmpty());
        QVERIFY(::link(QFile::encodeName(a).constData(), QFile::encodeName(dir.filePath("hard.txt")).constData()) == 0);
        error.clear();
        Rename::plan({QUrl::fromLocalFile(a)}, "old", "new", false, true, true, error);
        QVERIFY(!error.isEmpty());
    }

    void renameSwapsAndUndoSurvivesRestart() {
        QTemporaryDir dir;
        const QString a = dir.filePath("ab.txt"), b = dir.filePath("ba.txt"), journal = dir.filePath("state/journal.json");
        QVERIFY(write(a, "first")); QVERIFY(write(b, "second"));
        QString error;
        const auto plan = Rename::plan({QUrl::fromLocalFile(a), QUrl::fromLocalFile(b)}, "^(.)(.)$", "\\2\\1", true, true, false, error);
        QVERIFY2(error.isEmpty(), qPrintable(error));
        std::atomic_bool cancel{false};
        QCOMPARE(Rename::execute(plan, journal, false, cancel), QString());
        QFile file(a); QVERIFY(file.open(QIODevice::ReadOnly)); QCOMPARE(file.readAll(), QByteArray("second")); file.close();
        Rename restarted(journal);
        QVERIFY(restarted.hasJournal()); QVERIFY(restarted.completed());
        QCOMPARE(restarted.rows().size(), 2);
        restarted.recover(); QTRY_VERIFY(!restarted.busy());
        QCOMPARE(restarted.message(), QString("Original names restored."));
        QVERIFY(!restarted.hasJournal());
        QVERIFY(file.open(QIODevice::ReadOnly)); QCOMPARE(file.readAll(), QByteArray("first"));
    }

    void renameRevalidatesAndNeverOverwrites() {
        QTemporaryDir dir;
        const QString a = dir.filePath("old.txt"), b = dir.filePath("new.txt"), journal = dir.filePath("state/journal.json");
        QVERIFY(write(a, "original"));
        QString error;
        auto plan = Rename::plan({QUrl::fromLocalFile(a)}, "old", "new", false, true, false, error);
        QVERIFY(error.isEmpty());
        QVERIFY(write(b, "unrelated"));
        std::atomic_bool cancel{false};
        QVERIFY(!Rename::execute(plan, journal, false, cancel).isEmpty());
        QVERIFY(!QFile::exists(journal)); QVERIFY(QFile::exists(a));
        QVERIFY(QFile::remove(b));
        QVERIFY(write(a, "external edit"));
        QVERIFY(!Rename::execute(plan, journal, false, cancel).isEmpty());
        QVERIFY(!QFile::exists(journal));
        error.clear();
        plan = Rename::plan({QUrl::fromLocalFile(a)}, "old", "new", false, true, false, error);
        QCOMPARE(Rename::execute(plan, journal, false, cancel), QString());
        QVERIFY(write(a, "new occupant"));
        QVERIFY(!Rename::execute({}, journal, true, cancel).isEmpty());
        QVERIFY(QFile::exists(b)); QVERIFY(QFile::exists(journal));
        QVERIFY(QFile::remove(a));
        QVERIFY(write(b, "edited after rename"));
        QVERIFY(!Rename::execute({}, journal, true, cancel).isEmpty());
        QVERIFY(QFile::exists(b)); QVERIFY(QFile::exists(journal));
    }

    void renameRecoversInterruptedStagingAndCancellation() {
        QTemporaryDir dir;
        const QString a = dir.filePath("old-a.txt"), b = dir.filePath("old-b.txt"), journal = dir.filePath("state/journal.json");
        QVERIFY(write(a, "a")); QVERIFY(write(b, "b"));
        QString error;
        const auto plan = Rename::plan({QUrl::fromLocalFile(a), QUrl::fromLocalFile(b)}, "old", "new", false, true, false, error);
        std::atomic_bool cancel{true};
        QVERIFY(Rename::execute(plan, journal, false, cancel).startsWith("Stopped."));
        auto saved = readCatalog(journal);
        const auto entries = saved["entries"].toArray();
        // Emulate process death after the first staging move, before completion.
        QVERIFY(QFile::rename(a, entries[0].toObject()["temp"].toString()));
        cancel = false;
        QCOMPARE(Rename::execute({}, journal, true, cancel), QString());
        QVERIFY(QFile::exists(a)); QVERIFY(QFile::exists(b)); QVERIFY(!QFile::exists(journal));
        // Also recover a death after one destination has already been committed.
        cancel = true;
        QVERIFY(!Rename::execute(plan, journal, false, cancel).isEmpty());
        saved = readCatalog(journal);
        const auto next = saved["entries"].toArray();
        QVERIFY(QFile::rename(a, next[0].toObject()["to"].toString()));
        QVERIFY(QFile::rename(b, next[1].toObject()["temp"].toString()));
        cancel = false;
        QCOMPARE(Rename::execute({}, journal, true, cancel), QString());
        QVERIFY(QFile::exists(a)); QVERIFY(QFile::exists(b));
    }

    void renameRequiresWritableJournalAndExclusiveLock() {
        QTemporaryDir dir;
        const QString path = dir.filePath("old.txt"); QVERIFY(write(path, "original"));
        QString error;
        const auto plan = Rename::plan({QUrl::fromLocalFile(path)}, "old", "new", false, true, false, error);
        std::atomic_bool cancel{false};
        const QString blocked = dir.filePath("not-a-folder"); QVERIFY(write(blocked, "blocked"));
        QVERIFY(!Rename::execute(plan, blocked + "/journal.json", false, cancel).isEmpty());
        QVERIFY(QFile::exists(path));
        const QString journal = dir.filePath("journal.json");
        {
            QLockFile lock(journal + ".lock"); QVERIFY(lock.tryLock());
            QVERIFY(!Rename::execute(plan, journal, false, cancel).isEmpty());
            QVERIFY(!QFile::exists(journal)); QVERIFY(QFile::exists(path));
        }
        QVERIFY(write(journal, "broken JSON"));
        QVERIFY(!Rename::execute({}, journal, true, cancel).isEmpty());
        QVERIFY(QFile::exists(path)); QVERIFY(QFile::exists(journal));
    }

    void filePickerReportsUnavailablePortalAndCanRetry() {
        // A deliberately nonexistent service cannot auto-activate a real portal.
        PortalFilePicker picker(nullptr, "org.westfarthing.TestMissingPortal");
        QSignalSpy errors(&picker, &FilePicker::failed);
        picker.openFiles(); QTRY_COMPARE(errors.count(), 1);
        picker.openFiles(); QTRY_COMPARE(errors.count(), 2);
    }

    void renameWindowPreviewsAndRequiresConfirmation() {
        QTemporaryDir dir;
        const QString path = dir.filePath("holiday-01.jpg");
        QVERIFY(write(path, "image placeholder"));
        Translator translator(dir.filePath("language"));
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path()); Rename renamer(dir.filePath("state/journal.json")); PortalFilePicker picker;
        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) { for (const auto &e : errors) warnings << e.toString(); });
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("renamer", &renamer);
        engine.rootContext()->setContextProperty("filePicker", &picker);
        engine.rootContext()->setContextProperty("initialRenameFiles", QVariant::fromValue(QList<QUrl>{QUrl::fromLocalFile(path)}));
        engine.load(QUrl("qrc:/Rename.qml"));
        QVERIFY2(!engine.rootObjects().isEmpty(), qPrintable(warnings.join('\n')));
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(QTest::qWaitForWindowExposed(window)); window->requestActivate(); QVERIFY(QTest::qWaitForWindowActive(window));
        auto *find = item(window->contentItem(), "renameFind");
        QVERIFY(find); find->forceActiveFocus(); for (char key : QByteArray("holiday")) QTest::keyClick(window, key);
        auto *replacement = item(window->contentItem(), "renameReplacement");
        QVERIFY(replacement); replacement->forceActiveFocus(); for (char key : QByteArray("shire")) QTest::keyClick(window, key);
        QTest::keyClick(window, Qt::Key_Return, Qt::ControlModifier);
        QTRY_VERIFY(renamer.canApply());
        QCOMPARE(renamer.rows()[0].toMap()["to"].toString(), dir.filePath("shire-01.jpg"));
        QVERIFY(QFile::exists(path));
        if (const auto shot = qEnvironmentVariable("WESTFARTHING_TEST_SCREENSHOT"); !shot.isEmpty()) {
            QTest::qWait(100); QVERIFY(window->grabWindow().save(shot));
        }
        auto *apply = item(window->contentItem(), "renameApply"); QVERIFY(apply);
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, apply->mapToScene(QPointF(apply->width()/2, apply->height()/2)).toPoint());
        auto *confirm = window->findChild<QObject *>("renameConfirm"); QVERIFY(confirm);
        QTRY_VERIFY(confirm->property("opened").toBool());
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!confirm->property("visible").toBool()); QVERIFY(QFile::exists(path));
        QMetaObject::invokeMethod(confirm, "open"); QTRY_VERIFY(confirm->property("opened").toBool());
        QMetaObject::invokeMethod(confirm, "accept");
        QTRY_VERIFY(!renamer.busy()); QVERIFY(QFile::exists(dir.filePath("shire-01.jpg")));
        QTRY_VERIFY(!confirm->property("visible").toBool());
        QTest::keyClick(window, Qt::Key_F1);
        QTRY_VERIFY(window->findChild<QObject *>("renameHelp")->property("opened").toBool());
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }

    void renamePreviewCliNeedsNoDisplay() {
        QTemporaryDir dir;
        const QString path = dir.filePath("old.txt"); QVERIFY(write(path, "untouched"));
        QProcess process;
        auto env = QProcessEnvironment::systemEnvironment(); env.remove("DISPLAY"); env.remove("WAYLAND_DISPLAY"); env.remove("QT_QPA_PLATFORM");
        process.setProcessEnvironment(env);
        process.start(QCoreApplication::applicationDirPath() + "/westfarthing", {"rename-preview", "--find", "old", "--replace", "new", "--", path});
        QVERIFY(process.waitForFinished()); QCOMPARE(process.exitCode(), 0);
        QVERIFY(QJsonDocument::fromJson(process.readAllStandardOutput()).object()["valid"].toBool());
        QVERIFY(QFile::exists(path)); QVERIFY(!QFile::exists(dir.filePath("new.txt")));
    }

    void windowLoadsAndAnswersTheKeyboard() {
        // A temp language and theme, so the test never depends on the desktop's.
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend(nullptr, service);

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        auto *status = item(window->contentItem(), "status");
        QVERIFY(status);
        QTest::keyClick(window, Qt::Key_Space);
        QTRY_VERIFY(backend.active());
        QCOMPARE(status->property("text").toString(), QString("Keeping watch"));
        QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(!backend.active());
        QCOMPARE(status->property("text").toString(), QString("Owl is off"));

        // The caption reads on the accent: black on the fallback yellow.
        auto *button = item(window->contentItem(), "awakeButton");
        QVERIFY(button);
        QCOMPARE(button->property("contentItem").value<QQuickItem *>()->property("color").value<QColor>(),
                 theme.accentForeground());

        auto *help = window->findChild<QObject *>("help");
        QTest::keyClick(window, '?');
        QTRY_VERIFY(help->property("opened").toBool());
        // A Material popup animates out: `opened` drops at once, `visible` after.
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        // A second tool window may keep the process alive; closing the awake
        // fallback must still release its own inhibitor.
        backend.start(0);
        QTRY_VERIFY(backend.active());
        window->close();
        QTRY_VERIFY(!backend.active());
        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(WestfarthingTests)
#include "westfarthing_tests.moc"
