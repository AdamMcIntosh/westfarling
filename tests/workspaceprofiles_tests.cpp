#include <QtTest>
#include <QApplication>
#include <QTimer>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include "workspaceprofiles.h"
#include "workspacescene.h"
#include "theme.h"
#include "translator.h"

class WorkspaceTests : public QObject {
    Q_OBJECT
    static void put(const QString &path,const QByteArray &data){QFile f(path);QVERIFY(f.open(QIODevice::WriteOnly));QCOMPARE(f.write(data),data.size());}
    static QVariantMap window(QString address="0xabc",int pid=100){return {{"address",address},{"pid",pid},{"mapped",true},{"initialClass","Demo"},{"class","Demo"},{"title","Demo notes"},{"workspace",QVariantMap{{"id",1},{"name","1"}}},{"focusHistoryID",0},{"grouped",QVariantList()}};}
    struct Fixture {
        QTemporaryDir dir;
        QVariantList windows{window()}, monitors{QVariantMap{{"name","eDP-1"}},QVariantMap{{"name","DP-1"}}}, workspaces{QVariantMap{{"id",1},{"monitor","eDP-1"}}};
        int launches=0,moves=0;bool failLaunch=false,failMove=false;
        Fixture(){QDir().mkpath(dir.filePath("apps"));put(dir.filePath("apps/demo.desktop"),"[Desktop Entry]\nType=Application\nName=Demo\nExec=/bin/true\nStartupWMClass=Demo\n");put(dir.filePath("mapping"),"0\teDP-1\tLaptop\n1\tDP-1\tStudio\n");}
        WorkspaceProfiles::Paths paths(){return {dir.filePath("store"),dir.filePath("apps"),dir.filePath("mapping"),{}, {}};}
        WorkspaceProfiles::Runner runner(){return [this](const QString &program,const QStringList &args,const std::shared_ptr<std::atomic_bool>&cancel)->WorkspaceProfiles::Reply {
            if(cancel->load())return {false,"Cancelled"};
            if(program=="gio"){++launches;return {!failLaunch,failLaunch?QByteArray("Launch failed"):QByteArray()};}
            if(program!="hyprctl")return {false,"Unexpected provider"};
            if(args.first()=="clients")return {true,QJsonDocument(QJsonArray::fromVariantList(windows)).toJson()};
            if(args.first()=="monitors")return {true,QJsonDocument(QJsonArray::fromVariantList(monitors)).toJson()};
            if(args.first()=="workspaces")return {true,QJsonDocument(QJsonArray::fromVariantList(workspaces)).toJson()};
            if(args.first()=="eval"){
                ++moves;if(failMove)return {false,"Move rejected"};auto match=QRegularExpression("workspace = \"([0-9]+)\"").match(args[1]);if(!match.hasMatch())return {false,"Invalid generated code"};int id=match.captured(1).toInt();auto w=windows[0].toMap();w["workspace"]=QVariantMap{{"id",id},{"name",QString::number(id)}};windows[0]=w;workspaces<<QVariantMap{{"id",id},{"monitor",id>10?"DP-1":"eDP-1"}};return {true,"ok"};
            }return {false,"Unknown query"};
        };}
    };
    static void prepare(WorkspaceProfiles &b){b.refresh();QTRY_VERIFY(!b.busy());b.setName("Writing");b.addEntry("demo.desktop");b.setEntry(0,"target","Studio/3");}
private slots:
    void identityAndValidation(){
        Fixture f;auto t=WorkspaceScene::targets("0\teDP-1\tLaptop\n1\tDP-1\tStudio\n",f.monitors);QCOMPARE(t.size(),20);QCOMPARE(WorkspaceScene::target(t,"Studio/3")["workspace"].toInt(),13);
        QVERIFY(WorkspaceScene::targets("0\teDP-1\tLaptop\n0\tDP-1\tStudio\n",f.monitors).isEmpty());
        auto w=window();QVERIFY(WorkspaceScene::sameWindow(w,w));auto reused=w;reused["pid"]=101;QVERIFY(!WorkspaceScene::sameWindow(w,reused));
        QVERIFY(WorkspaceScene::chooseWindow(f.windows,"Dem").isEmpty());QVERIFY(WorkspaceScene::chooseWindow(f.windows,"Demo",{"0xabc"}).isEmpty());
        auto evil=w;evil["address"]="0xabc\"); os.execute('bad')";QVERIFY(WorkspaceScene::moveExpression(evil,2).isEmpty());QVERIFY(WorkspaceProfiles::placementCode(w,{{"workspace",2},{"monitor","DP-1\";bad"}}).isEmpty());
        QVariantMap p{{"schema",1},{"name","Work"},{"entries",QVariantList{QVariantMap{{"desktop","demo.desktop"},{"class","Demo"},{"target","Studio/3"}}}}};QVERIFY(WorkspaceScene::validate(p).isEmpty());p["schema"]="1";QVERIFY(!WorkspaceScene::validate(p).isEmpty());
    }
    void reuseWithSeparatePlacementReview(){
        Fixture f;WorkspaceProfiles b(f.paths(),f.runner());prepare(b);b.save();QCOMPARE(b.profiles().size(),1);QVERIFY(!b.dirty());
        b.previewLaunch();QTRY_VERIFY(!b.busy());QVERIFY(b.review().contains("Reuse Demo"));QCOMPARE(b.reviewKind(),"launch");QCOMPARE(f.launches,0);QCOMPARE(f.moves,0);
        b.confirm();QTRY_VERIFY(!b.busy());QVERIFY(b.pending());QCOMPARE(f.launches,0);QCOMPARE(f.moves,0);
        b.previewPlacement();QTRY_VERIFY(!b.busy());QCOMPARE(b.reviewKind(),"placement");QVERIFY(b.review().contains("DP-1"));b.confirm();QTRY_VERIFY(!b.busy());QCOMPARE(f.moves,1);QVERIFY2(!b.pending(),qPrintable(b.message()));
        const auto file=f.dir.filePath("store/"+b.profiles()[0].toMap()["file"].toString());QVERIFY(WorkspaceScene::check(file).isEmpty());
    }
    void slowLaunchAndChangedWindow(){
        Fixture f;f.windows.clear();WorkspaceProfiles b(f.paths(),f.runner());prepare(b);b.previewLaunch();QTRY_VERIFY(!b.busy());b.confirm();QTRY_VERIFY(!b.busy());QCOMPARE(f.launches,1);QVERIFY(b.pending());
        b.previewPlacement();QTRY_VERIFY(!b.busy());QVERIFY(b.message().contains("Waiting"));QCOMPARE(f.moves,0);
        f.windows<<window();b.previewPlacement();QTRY_VERIFY(!b.busy());QCOMPARE(b.reviewKind(),"placement");auto replaced=window();replaced["pid"]=101;f.windows={replaced};b.confirm();QTRY_VERIFY(!b.busy());QCOMPARE(f.moves,0);QVERIFY(b.message().contains("changed"));
    }
    void launchRaceMissingMonitorAndChangedEntry(){
        Fixture f;f.windows.clear();WorkspaceProfiles b(f.paths(),f.runner());prepare(b);b.previewLaunch();QTRY_VERIFY(!b.busy());f.windows<<window();b.confirm();QTRY_VERIFY(!b.busy());QCOMPARE(f.launches,0);QVERIFY(b.message().contains("appeared"));
        b.previewLaunch();QTRY_VERIFY(!b.busy());put(f.dir.filePath("apps/demo.desktop"),"[Desktop Entry]\nType=Application\nName=Changed\nExec=/bin/false\n");b.confirm();QTRY_VERIFY(!b.busy());QCOMPARE(f.launches,0);QVERIFY(b.message().contains("launcher changed"));
        f.monitors.removeLast();b.previewLaunch();QTRY_VERIFY(!b.busy());QVERIFY(b.message().contains("missing"));QCOMPARE(f.moves,0);
    }
    void rejectedPlacementKeepsSession(){
        Fixture f;WorkspaceProfiles b(f.paths(),f.runner());prepare(b);b.previewLaunch();QTRY_VERIFY(!b.busy());b.confirm();QTRY_VERIFY(!b.busy());b.previewPlacement();QTRY_VERIFY(!b.busy());f.failMove=true;b.confirm();QTRY_VERIFY(!b.busy());QVERIFY(b.pending());QVERIFY(b.message().contains("Stopped"));b.finishSession();QVERIFY(!b.pending());QCOMPARE(f.windows.size(),1);
    }
    void realWindowReview(){
        Fixture f;WorkspaceProfiles b(f.paths(),f.runner());Theme theme(f.dir.path(),nullptr,"/bin/true",f.dir.filePath("socket"));Translator translator(f.dir.filePath("language"));QQmlApplicationEngine engine;QStringList warnings;
        connect(&engine,&QQmlEngine::warnings,this,[&](const QList<QQmlError>&errors){for(const auto&e:errors)warnings<<e.toString();});
        engine.rootContext()->setContextProperty("theme",&theme);engine.rootContext()->setContextProperty("translator",&translator);engine.rootContext()->setContextProperty("workspaceProfiles",&b);engine.load(QUrl("qrc:/WorkspaceProfiles.qml"));QVERIFY(!engine.rootObjects().isEmpty());auto *window=qobject_cast<QQuickWindow*>(engine.rootObjects().first());QVERIFY(QTest::qWaitForWindowExposed(window));QTRY_VERIFY(!b.busy());b.setName("Writing");b.addEntry("demo.desktop");b.setEntry(0,"target","Studio/3");
        QTest::keyClick(window,Qt::Key_Return,Qt::ControlModifier);QTRY_VERIFY(!b.busy());auto *dialog=window->findChild<QObject*>("workspaceReviewDialog");QVERIFY(dialog);QTRY_VERIFY(dialog->property("opened").toBool());QCOMPARE(f.launches,0);QCOMPARE(f.moves,0);
        if(qEnvironmentVariableIsSet("SQUIRREL_TEST_CAPTURE")){QTest::qWait(200);QVERIFY(window->grabWindow().save(qEnvironmentVariable("SQUIRREL_TEST_CAPTURE")));}
        QTest::keyClick(window,Qt::Key_Escape);QTRY_VERIFY(!dialog->property("visible").toBool());QVERIFY2(warnings.isEmpty(),qPrintable(warnings.join('\n')));
    }
};
int main(int argc, char **argv) {
    QApplication app(argc, argv);
    if (app.arguments().contains("--live-placement-smoke")) {
        QQuickWindow window; window.setTitle("Westfarthing placement test fixture");
        window.setFlags(Qt::Window | Qt::WindowDoesNotAcceptFocus); window.resize(360, 180); window.show();
        QTimer::singleShot(1200, &app, [&] {
            auto cancelled=std::make_shared<std::atomic_bool>(false);
            auto state=WorkspaceProfiles::inspect(WorkspaceProfiles::paths(),WorkspaceProfiles::run,cancelled);
            QVariantMap own,target;
            for(const auto &v:state["clients"].toList())if(v.toMap()["pid"].toLongLong()==QCoreApplication::applicationPid())own=v.toMap();
            QString monitor;
            for(const auto &v:state["monitors"].toList())if(v.toMap()["id"]==own["monitor"])monitor=v.toMap()["name"].toString();
            for(const auto &v:state["targets"].toList()){
                auto t=v.toMap();bool exists=false;
                for(const auto &ws:state["workspaces"].toList())if(ws.toMap()["id"]==t["workspace"])exists=true;
                if(!exists && t["monitor"]==monitor){target=t;break;}
            }
            if(own.isEmpty()||target.isEmpty()){qWarning("Could not locate the test window and an unused workspace on its monitor");app.exit(1);return;}
            const auto result=WorkspaceProfiles::run("hyprctl",{"eval",WorkspaceProfiles::placementCode(own,target)},cancelled);
            auto after=WorkspaceProfiles::inspect(WorkspaceProfiles::paths(),WorkspaceProfiles::run,cancelled);bool confirmed=false;
            for(const auto &v:after["clients"].toList()){auto w=v.toMap();if(WorkspaceScene::sameWindow(own,w)&&w["workspace"].toMap()["id"]==target["workspace"])confirmed=true;}
            qInfo().noquote()<<"Fixture-only placement:"<<result.output.trimmed()<<"verified:"<<confirmed;
            window.close();app.exit(result.ok&&confirmed?0:1);
        });
        QTimer::singleShot(20000,&app,[&]{app.exit(1);});return app.exec();
    }
    WorkspaceTests tests;return QTest::qExec(&tests,argc,argv);
}
#include "workspaceprofiles_tests.moc"
