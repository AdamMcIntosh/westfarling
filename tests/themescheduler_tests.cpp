#include <QtTest>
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
#include "themescheduler.h"
#include "theme.h"
#include "translator.h"

class ThemeSchedulerTests : public QObject {
    Q_OBJECT
    static void put(const QString &path, const QByteArray &bytes) { QDir().mkpath(QFileInfo(path).absolutePath()); QFile f(path); QVERIFY(f.open(QIODevice::WriteOnly)); QCOMPARE(f.write(bytes), bytes.size()); }
    static QByteArray get(const QString &path) { QFile f(path); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray(); }
    static QVariantMap config() { return {{"schema",1},{"enabled",true},{"lightTheme","day"},{"darkTheme","night"},{"lightAt","07:00"},{"darkAt","19:00"},{"pauseUntil",qint64(0)}}; }
    static ThemeScheduler::Paths paths(const QString &base) { return {base+"/state",base+"/units",base+"/stock",base+"/themes",base+"/current/theme.name",QCoreApplication::applicationDirPath()+"/westfarthing"}; }
    static void fixtures(const ThemeScheduler::Paths &p) { put(p.stockThemes+"/day/colors.toml","mode = \"light\"\n"); put(p.stockThemes+"/night/colors.toml","mode = \"dark\"\n"); put(p.currentTheme,"night\n"); }
    static QDateTime time(const QString &clock) { return QDateTime::fromString("2026-12-06T"+clock+":00+00:00",Qt::ISODate); }
    static void fill(ThemeScheduler &model) { const auto c=config(); for (auto it=c.cbegin();it!=c.cend();++it) if(it.key()!="schema") model.setField(it.key(),it.value()); }
    static QQuickItem *item(QQuickItem *parent,const QString &name) { if(parent->objectName()==name)return parent; for(auto *c:parent->childItems())if(auto *found=item(c,name))return found;return nullptr; }
private slots:
    void boundariesAndPause() {
        auto c=config(); QVERIFY(ThemeScheduler::validate(c).isEmpty());
        QCOMPARE(ThemeScheduler::selectedTheme(c,time("06:59")),"night"); QCOMPARE(ThemeScheduler::selectedTheme(c,time("07:00")),"day"); QCOMPARE(ThemeScheduler::selectedTheme(c,time("18:59")),"day"); QCOMPARE(ThemeScheduler::selectedTheme(c,time("19:00")),"night");
        c["lightAt"]="20:00";c["darkAt"]="08:00"; QCOMPARE(ThemeScheduler::selectedTheme(c,time("23:00")),"day"); QCOMPARE(ThemeScheduler::selectedTheme(c,time("07:00")),"day"); QCOMPARE(ThemeScheduler::selectedTheme(c,time("12:00")),"night");
        c["pauseUntil"]=time("12:00").toSecsSinceEpoch(); QVERIFY(ThemeScheduler::selectedTheme(c,time("11:59")).isEmpty()); QCOMPARE(ThemeScheduler::selectedTheme(c,time("12:00")),"night");
        c["enabled"]=false; QVERIFY(ThemeScheduler::selectedTheme(c,time("23:00")).isEmpty());
        c=config();c["darkAt"]="07:00";QVERIFY(!ThemeScheduler::validate(c).isEmpty()); c=config();c["lightAt"]="7:00\nOnCalendar=minutely";QVERIFY(!ThemeScheduler::validate(c).isEmpty());
        c=config();c["lightTheme"]="../other";QVERIFY(!ThemeScheduler::validate(c).isEmpty());c=config();c["pauseUntil"]=0.5;QVERIFY(!ThemeScheduler::validate(c).isEmpty());
    }
    void unitsAndTick() {
        auto c=config(); c["pauseUntil"]=time("13:00").toSecsSinceEpoch();
        const auto unit=ThemeScheduler::timerUnit(c); QVERIFY(unit.contains("OnCalendar=*-*-* 07:00:00")); QVERIFY(unit.contains("2026-12-06 13:00:00 UTC")); QVERIFY(unit.contains("OnTimezoneChange=true")); QVERIFY(unit.contains("Persistent=true")); QVERIFY(!unit.contains("OnUnitActiveSec"));
        const auto service=ThemeScheduler::serviceUnit("/tmp/a % $ name/westfarthing"); QVERIFY(service.contains("a %% $$ name")); QVERIFY(ThemeScheduler::serviceUnit("/tmp/x\nInjected").isEmpty());
        if(qEnvironmentVariableIsSet("MOTH_TEST_UNITS")) {
            const auto folder=qEnvironmentVariable("MOTH_TEST_UNITS");
            put(folder+"/westfarthing-moth.timer",ThemeScheduler::timerUnit(c));
            put(folder+"/westfarthing-moth.service",ThemeScheduler::serviceUnit(QCoreApplication::applicationDirPath()+"/westfarthing"));
        }
        QTemporaryDir dir; const auto p=paths(dir.path());fixtures(p);put(p.store+"/settings.json",QJsonDocument::fromVariant(config()).toJson());
        int calls=0; auto runner=[&](const QString &program,const QStringList &args){++calls; if(program!="omarchy" || args!=QStringList{"theme","set","day"}) return ThemeScheduler::Reply{false,"unexpected"}; put(p.currentTheme,"day\n");return ThemeScheduler::Reply{};};
        QVERIFY(ThemeScheduler::tick(p,runner,time("10:00")).ok);QCOMPARE(calls,1);QVERIFY(ThemeScheduler::tick(p,runner,time("11:00")).ok);QCOMPARE(calls,1);
        c=config();c["pauseUntil"]=time("23:00").toSecsSinceEpoch();put(p.store+"/settings.json",QJsonDocument::fromVariant(c).toJson());QVERIFY(ThemeScheduler::tick(p,runner,time("20:00")).ok);QCOMPARE(calls,1);
        c=config();c["darkTheme"]="missing";put(p.store+"/settings.json",QJsonDocument::fromVariant(c).toJson());QVERIFY(!ThemeScheduler::tick(p,runner,time("20:00")).ok);QCOMPARE(calls,1);
        put(p.store+"/settings.json",QJsonDocument::fromVariant(config()).toJson()); auto failing=[](const QString &,const QStringList &){return ThemeScheduler::Reply{false,"fake failure"};};QVERIFY(!ThemeScheduler::tick(p,failing,time("20:00")).ok);QVERIFY(get(p.store+"/status.json").contains("fake failure"));
    }
    void saveConflictAndRollback() {
        QTemporaryDir dir; const auto p=paths(dir.path());fixtures(p);QStringList commands;bool fail=false;
        auto runner=[&](const QString &program,const QStringList &args){commands << program+" "+args.join(' ');if(fail && args.contains("enable")){fail=false;return ThemeScheduler::Reply{false,"fixture failure"};}return ThemeScheduler::Reply{};};
        ThemeScheduler model(p,runner);fill(model);QVERIFY(model.preview());QVERIFY(commands.isEmpty());model.apply();QTRY_VERIFY(!model.busy());QVERIFY(!model.dirty());QVERIFY(get(p.units+"/westfarthing-moth.timer").contains("07:00"));QVERIFY(commands.contains("systemctl --user start westfarthing-moth.service"));
        const auto before=get(p.store+"/settings.json");model.setField("darkAt","21:30");QVERIFY(model.preview());fail=true;model.apply();QTRY_VERIFY(!model.busy());QCOMPARE(get(p.store+"/settings.json"),before);QVERIFY(model.dirty());QVERIFY(model.message().contains("fixture failure"));
        model.reload();model.setField("darkAt","22:00");QVERIFY(model.preview());put(p.store+"/settings.json","{}");const auto count=commands.size();model.apply();QTRY_VERIFY(!model.busy());QCOMPARE(commands.size(),count);QVERIFY(model.message().contains("changed on disk"));
        put(p.store+"/settings.json",before);model.reload();put(p.units+"/westfarthing-moth.timer","# someone else's timer\n");QVERIFY(model.preview());model.apply();QTRY_VERIFY(!model.busy());QVERIFY(model.message().contains("not managed"));
    }
    void realWindowReview() {
        QTemporaryDir dir;const auto p=paths(dir.path());fixtures(p);QStringList calls;auto runner=[&](const QString &,const QStringList &args){calls<<args.join(' ');return ThemeScheduler::Reply{};};ThemeScheduler model(p,runner);fill(model);
        Theme theme(dir.path(),nullptr,"/bin/true",dir.filePath("socket"));Translator translator(dir.filePath("language"));QQmlApplicationEngine engine;QStringList warnings;
        connect(&engine,&QQmlEngine::warnings,this,[&](const QList<QQmlError>&errors){for(const auto&e:errors)warnings<<e.toString();});
        engine.rootContext()->setContextProperty("themeScheduler",&model);engine.rootContext()->setContextProperty("theme",&theme);engine.rootContext()->setContextProperty("translator",&translator);
        engine.load(QUrl("qrc:/ThemeScheduler.qml"));QVERIFY(!engine.rootObjects().isEmpty());auto *window=qobject_cast<QQuickWindow*>(engine.rootObjects().first());QVERIFY(window);QVERIFY(QTest::qWaitForWindowExposed(window));
        auto *field=item(window->contentItem(),"mothLightAt");QVERIFY(field);field->forceActiveFocus();QTest::keyClick(window,Qt::Key_A,Qt::ControlModifier);for(const char c:QByteArray("08:30"))QTest::keyClick(window,c);QCOMPARE(model.draft()["lightAt"].toString(),"08:30");
        QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier);auto *dialog=window->findChild<QObject*>("mothConfirmation");QVERIFY(dialog);QTRY_VERIFY(dialog->property("opened").toBool());
        if(qEnvironmentVariableIsSet("MOTH_TEST_CAPTURE")){QTest::qWait(200);QVERIFY(window->grabWindow().save(qEnvironmentVariable("MOTH_TEST_CAPTURE")));}
        QMetaObject::invokeMethod(dialog,"reject");QTRY_VERIFY(!dialog->property("visible").toBool());QVERIFY(calls.isEmpty());
        QTest::keyClick(window,Qt::Key_S,Qt::ControlModifier);QTRY_VERIFY(dialog->property("opened").toBool());QMetaObject::invokeMethod(dialog,"accept");QTRY_VERIFY(!model.busy());QTRY_VERIFY(!model.dirty());QVERIFY(!calls.isEmpty());QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join('\n')));
    }
};
QTEST_MAIN(ThemeSchedulerTests)
#include "themescheduler_tests.moc"
