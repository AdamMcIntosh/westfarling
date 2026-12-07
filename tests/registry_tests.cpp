#include <QtTest>
#include <QFile>
#include <QDir>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStringEncoder>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QItemSelectionModel>
#include "registryfile.h"
#include "registrypreview.h"
#include "portalfilepicker.h"
#include "theme.h"
#include "translator.h"

class RegistryTests : public QObject {
    Q_OBJECT
    static QByteArray sample(){return "Windows Registry Editor Version 5.00\r\n\r\n[HKEY_CURRENT_USER\\Software\\Example]\r\n@=\"Default\"\r\n\"Path\"=\"C:\\\\Tools\\\\Example\"\r\n\"Count\"=dword:0000002a\r\n\"List\"=hex(7):61,00,00,00,\\\r\n  62,00,00,00,00,00\r\n\"Number\"=hex(b):ff,ff,ff,ff,ff,ff,ff,ff\r\n\"Old\"=-\r\n\r\n[-HKEY_CURRENT_USER\\Software\\Example\\Obsolete]\r\n";}
    static void put(const QString &path,const QByteArray &bytes){QFile f(path);QVERIFY(f.open(QIODevice::WriteOnly));QCOMPARE(f.write(bytes),bytes.size());}
    static QByteArray get(const QString &path){QFile f(path);return f.open(QIODevice::ReadOnly)?f.readAll():QByteArray();}
private slots:
    void syntaxTypesAndEncoding(){
        const auto doc=RegistryFile::parse(sample());QVERIFY2(doc.error.isEmpty(),qPrintable(doc.error));QCOMPARE(doc.sections.size(),2);QCOMPARE(doc.values,6);QCOMPARE(doc.deletions,2);
        const auto values=doc.sections[0].toObject()["values"].toArray();QCOMPARE(values[0].toObject()["default"].toBool(),true);QCOMPARE(values[1].toObject()["data"].toString(),"C:\\Tools\\Example");QCOMPARE(values[2].toObject()["data"].toString(),"42");QCOMPARE(values[3].toObject()["preview"].toString(),"a\nb");QCOMPARE(values[4].toObject()["preview"].toString(),"18446744073709551615");QVERIFY(values[5].toObject()["delete"].toBool());QVERIFY(doc.warnings.isEmpty());
        for(const auto encoding:{QStringEncoder::Utf16LE,QStringEncoder::Utf16BE}){QStringEncoder encoder(encoding);QByteArray utf16=encoder(QString::fromUtf8(sample()));const auto bom=QByteArray::fromHex(encoding==QStringEncoder::Utf16LE?"fffe":"feff");const auto converted=RegistryFile::parse(bom+utf16);QVERIFY2(converted.error.isEmpty(),qPrintable(converted.error));QCOMPARE(converted.sections,doc.sections);}
        QVERIFY(RegistryFile::parse("REGEDIT4\n[HKEY_USERS\\Test]\n\"a\"=hex:00,ff\n").error.isEmpty());
        QVERIFY(!RegistryFile::parse(QString("REGEDIT4\n; æ\n").toUtf8()).error.isEmpty());
        QVERIFY(!RegistryFile::parse(QByteArray("Windows Registry Editor Version 5.00\n; ")+QByteArray::fromHex("e282")).error.isEmpty());
    }
    void malformedAndBounds(){
        const QByteArray header="Windows Registry Editor Version 5.00\n";
        for(const auto &tail:{QByteArray("[HKCU\\Test]\n"),QByteArray("[HKEY_USERS\\]\n"),QByteArray("\"a\"=\"b\"\n"),QByteArray("[-HKEY_USERS\\Test]\n\"a\"=-\n"),QByteArray("[HKEY_USERS\\Test]\n\"a\"=dword:fffffffff\n"),QByteArray("[HKEY_USERS\\Test]\n\"a\"=hex:0g\n"),QByteArray("[HKEY_USERS\\Test]\n\"a\"=hex:00,\\\n"),QByteArray("[HKEY_USERS\\Test]\n\"a\"=\"bad\\n\"\n")})QVERIFY2(!RegistryFile::parse(header+tail).error.isEmpty(),tail.constData());
        QVERIFY(!RegistryFile::parse(QByteArray(RegistryFile::maxBytes+1,'x')).error.isEmpty());
        auto warning=RegistryFile::parse(header+"[HKEY_USERS\\Test]\n\"a\"=hex(7):61,00\n\"b\"=hex(4):01\n");QVERIFY(warning.error.isEmpty());QCOMPARE(warning.warnings.size(),2);
        auto unknown=RegistryFile::parse(header+"[HKEY_USERS\\Test]\n\"a\"=hex(123):01,02\n");QVERIFY(unknown.error.isEmpty());QCOMPARE(unknown.sections[0].toObject()["values"].toArray()[0].toObject()["type"].toString(),"REG_TYPE_0x123");
        std::atomic_bool cancelled(true);QVERIFY(!RegistryFile::parse(sample(),&cancelled).error.isEmpty());
    }
    void loadedSnapshotAndNoOverwrite(){
        QTemporaryDir dir;const auto path=dir.filePath("source.reg");put(path,sample());RegistryPreview preview;preview.load(QUrl::fromLocalFile(path));QTRY_VERIFY(!preview.busy());QVERIFY(preview.valid());QCOMPARE(preview.treeModel()->rowCount(),1);
        auto index=preview.treeModel()->index(0,0);index=preview.treeModel()->index(0,0,index);index=preview.treeModel()->index(0,0,index);preview.selectKey(index);QCOMPARE(preview.values().size(),7);QVERIFY(preview.selectedPath().endsWith("Example"));
        put(path,"changed externally");preview.exportSnapshot(QUrl::fromLocalFile(dir.path()),false);QTRY_VERIFY(!preview.busy());auto files=QDir(dir.path()).entryList({"registry-*.reg"},QDir::Files);QCOMPARE(files.size(),1);QCOMPARE(get(dir.filePath(files[0])),sample());QCOMPARE(get(path),"changed externally");
        preview.exportSnapshot(QUrl::fromLocalFile(dir.path()),true);QTRY_VERIFY(!preview.busy());auto reports=QDir(dir.path()).entryList({"registry-*.json"},QDir::Files);QCOMPARE(reports.size(),1);QVERIFY(QJsonDocument::fromJson(get(dir.filePath(reports[0]))).object()["valid"].toBool());
        preview.load(QUrl::fromLocalFile(path));QTRY_VERIFY(!preview.busy());QVERIFY(!preview.valid());QCOMPARE(preview.treeModel()->rowCount(),0);
    }
    void cli(){
        QTemporaryDir dir;const auto path=dir.filePath("source.reg");put(path,sample());QProcess p;auto env=QProcessEnvironment::systemEnvironment();env.remove("DISPLAY");env.remove("WAYLAND_DISPLAY");p.setProcessEnvironment(env);
        p.start(QCoreApplication::applicationDirPath()+"/westfarthing",{"registry-check","--json","--",path});QVERIFY(p.waitForFinished());QCOMPARE(p.exitCode(),0);QCOMPARE(QJsonDocument::fromJson(p.readAllStandardOutput()).object()["deletions"].toInt(),2);
    }
    void realTree(){
        QTemporaryDir dir;const auto path=dir.filePath("source.reg");put(path,sample());RegistryPreview preview;Theme theme(dir.path(),nullptr,"/bin/true",dir.filePath("socket"));Translator translator(dir.filePath("language"));PortalFilePicker picker;QQmlApplicationEngine engine;QStringList warnings;
        connect(&engine,&QQmlEngine::warnings,this,[&](const QList<QQmlError>&errors){for(const auto&e:errors)warnings<<e.toString();});
        engine.rootContext()->setContextProperty("registryPreview",&preview);engine.rootContext()->setContextProperty("registryPicker",&picker);engine.rootContext()->setContextProperty("registryExportPicker",&picker);engine.rootContext()->setContextProperty("initialRegistryFile",QUrl::fromLocalFile(path));engine.rootContext()->setContextProperty("theme",&theme);engine.rootContext()->setContextProperty("translator",&translator);
        engine.load(QUrl("qrc:/RegistryPreview.qml"));QVERIFY(!engine.rootObjects().isEmpty());auto *window=qobject_cast<QQuickWindow*>(engine.rootObjects().first());QVERIFY(window);QVERIFY(QTest::qWaitForWindowExposed(window));QTRY_VERIFY(!preview.busy());QVERIFY(preview.valid());
        auto *tree=window->findChild<QObject*>("registryTree");QVERIFY(tree);auto *selection=qvariant_cast<QItemSelectionModel*>(tree->property("selectionModel"));QVERIFY(selection);
        auto index=preview.treeModel()->index(0,0);index=preview.treeModel()->index(0,0,index);index=preview.treeModel()->index(0,0,index);selection->setCurrentIndex(index,QItemSelectionModel::ClearAndSelect);QTRY_COMPARE(preview.values().size(),7);
        if(qEnvironmentVariableIsSet("WOODPECKER_TEST_CAPTURE")){QTest::qWait(250);QVERIFY(window->grabWindow().save(qEnvironmentVariable("WOODPECKER_TEST_CAPTURE")));}
        QTest::keyClick(window,Qt::Key_2,Qt::ControlModifier);QTest::qWait(50);QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join('\n')));
    }
};
QTEST_MAIN(RegistryTests)
#include "registry_tests.moc"
