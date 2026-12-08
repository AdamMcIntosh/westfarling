#include "portalfilepicker.h"
#include "screencapture.h"
#include "screenruler.h"
#include "theme.h"
#include "translator.h"
#include <QApplication>
#include <QClipboard>
#include <QDBusConnection>
#include <QDBusContext>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QFile>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>
#include <limits>
class FakeScreenshot : public QObject, protected QDBusContext {
  Q_OBJECT
  Q_CLASSINFO("D-Bus Interface", "org.freedesktop.portal.Screenshot")
public:
  QUrl uri;
  uint code = 0;
  bool respond = true;
  QVariantMap options;
  QString path;
public slots:
  QDBusObjectPath Screenshot(const QString &, const QVariantMap &opts) {
    options = opts;
    QString sender = message().service().mid(1);
    sender.replace('.', '_');
    path = "/org/freedesktop/portal/desktop/request/" + sender + "/" +
           opts["handle_token"].toString();
    if (respond)
      QTimer::singleShot(20, this, [this] {
        auto signal = QDBusMessage::createSignal(
            path, "org.freedesktop.portal.Request", "Response");
        signal << code << QVariantMap{{"uri", uri.toString()}};
        QDBusConnection::sessionBus().send(signal);
      });
    return QDBusObjectPath(path);
  }
};
class RulerTests : public QObject {
  Q_OBJECT
private slots:
  void geometry() {
    const auto a = ScreenRuler::measure({200, 100}, 30, 40, 0, 0);
    QCOMPARE(a["width"].toInt(), 30);
    QCOMPARE(a["height"].toInt(), 40);
    QCOMPARE(a["distance"].toDouble(), 50.);
    QCOMPARE(a["x"].toInt(), 0);
    const auto b = ScreenRuler::measure({200, 100}, -20, -10, 400, 300);
    QCOMPARE(b["width"].toInt(), 200);
    QCOMPARE(b["height"].toInt(), 100);
    QCOMPARE(ScreenRuler::measure({200, 100}, 0, 0, 10, 0)["width"].toInt(),
             10);
    QVERIFY(ScreenRuler::measure(
                {200, 100}, std::numeric_limits<double>::quiet_NaN(), 0, 1, 1)
                .isEmpty());
    QVERIFY(ScreenRuler::measure({0, 0}, 0, 0, 1, 1).isEmpty());
  }
  void loadingAndCancellation() {
    QTemporaryDir dir;
    QImage image(400, 200, QImage::Format_RGB32);
    image.fill(Qt::green);
    const auto path = dir.filePath("image.png");
    QVERIFY(image.save(path));
    ScreenRuler r;
    r.load(QUrl::fromLocalFile(path));
    QTRY_VERIFY(!r.busy());
    QCOMPARE(r.imageWidth(), 400);
    QCOMPARE(r.imageHeight(), 200);
    r.select(3, 4, 6, 8);
    QCOMPARE(r.measurement()["distance"].toDouble(), 5.);
    RulerImageProvider provider(r.imageData());
    QSize size;
    const auto result = provider.requestImage("", &size, {});
    QCOMPARE(size, QSize(400, 200));
    QCOMPARE(result.pixelColor(0, 0), QColor(Qt::green));
    r.load(QUrl("https://example.com/image.png"));
    QVERIFY(r.message().contains("local"));
    QCOMPARE(r.imageWidth(), 400);
    QFile malformed(dir.filePath("bad.png"));
    QVERIFY(malformed.open(QIODevice::WriteOnly));
    malformed.write("not an image");
    malformed.close();
    r.load(QUrl::fromLocalFile(malformed.fileName()));
    QTRY_VERIFY(!r.busy());
    QVERIFY(!r.message().isEmpty());
    QCOMPARE(r.imageWidth(), 400);
    r.load(QUrl::fromLocalFile(path));
    r.cancel();
    QTRY_VERIFY(!r.busy());
    QVERIFY(r.message().contains("cancelled"));
    QCOMPARE(r.measurement()["width"].toInt(), 3);
    r.copyMeasurement();
    QCOMPARE(QGuiApplication::clipboard()->text(),
             "x=3 y=4 width=3 height=4 distance=5.00 px");
    r.clearImage();
    QCOMPARE(r.imageWidth(), 0);
    QVERIFY(r.measurement().isEmpty());
    QVERIFY(r.imageSource().isEmpty());
  }
  void screenshotPortal() {
    auto bus = QDBusConnection::sessionBus();
    const QString service = "org.westfarthing.RulerTest";
    QVERIFY(bus.registerService(service));
    FakeScreenshot fake;
    QVERIFY(bus.registerObject("/org/freedesktop/portal/desktop", &fake,
                               QDBusConnection::ExportAllSlots));
    ScreenCapture c(nullptr, service);
    QSignalSpy got(&c, &ScreenCapture::captured),
        failed(&c, &ScreenCapture::failed);
    fake.uri = QUrl::fromLocalFile("/tmp/fixture.png");
    c.capture();
    QTRY_COMPARE(got.size(), 1);
    QVERIFY(!c.busy());
    QCOMPARE(got.first().first().toUrl(), fake.uri);
    QCOMPARE(fake.options["interactive"].toBool(), true);
    fake.code = 1;
    c.capture();
    QTRY_COMPARE(failed.size(), 1);
    QCOMPARE(got.size(), 1);
    fake.code = 0;
    fake.uri = QUrl("https://example.com/forbidden");
    c.capture();
    QTRY_COMPARE(failed.size(), 2);
    QCOMPARE(got.size(), 1);
    fake.respond = false;
    c.capture();
    QVERIFY(c.busy());
    c.cancel();
    QVERIFY(!c.busy());
    QCOMPARE(failed.size(), 3);
    c.capture();
    QTest::qWait(30);
    bus.unregisterService(service);
    QTRY_COMPARE(failed.size(), 4);
    QVERIFY(!c.busy());
    bus.unregisterObject("/org/freedesktop/portal/desktop");
    ScreenCapture missing(nullptr, "org.westfarthing.MissingCapture");
    QSignalSpy error(&missing, &ScreenCapture::failed);
    missing.capture();
    QTRY_COMPARE(error.size(), 1);
    QVERIFY(!missing.busy());
  }
  void realWindowMeasurement() {
    QTemporaryDir dir;
    QImage fixture(400, 200, QImage::Format_RGB32);
    fixture.fill(QColor("#304060"));
    for (int y = 40; y < 160; ++y)
      for (int x = 80; x < 320; ++x)
        fixture.setPixelColor(x, y, QColor("#e0b060"));
    const auto path = dir.filePath("fixture.png");
    QVERIFY(fixture.save(path));
    ScreenRuler r;
    r.load(QUrl::fromLocalFile(path));
    QTRY_VERIFY(!r.busy());
    ScreenCapture capture(nullptr, "org.westfarthing.MissingCapture");
    PortalFilePicker picker;
    Theme theme(dir.path(), nullptr, "/bin/true", dir.filePath("events"));
    Translator translator(dir.filePath("language"));
    QQmlApplicationEngine engine;
    QStringList warnings;
    connect(&engine, &QQmlEngine::warnings, this,
            [&](const QList<QQmlError> &errors) {
              for (const auto &error : errors)
                warnings << error.toString();
            });
    engine.addImageProvider("ruler", new RulerImageProvider(r.imageData()));
    engine.rootContext()->setContextProperty("screenRuler", &r);
    engine.rootContext()->setContextProperty("screenCapture", &capture);
    engine.rootContext()->setContextProperty("rulerPicker", &picker);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.load(QUrl("qrc:/ScreenRuler.qml"));
    QVERIFY(!engine.rootObjects().isEmpty());
    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QVERIFY(QTest::qWaitForWindowExposed(win));
    auto *area = win->findChild<QQuickItem *>("rulerMeasureArea");
    QVERIFY(area);
    auto start = area->mapToScene({80, 40}).toPoint(),
         end = area->mapToScene({320, 160}).toPoint();
    QTest::mousePress(win, Qt::LeftButton, {}, start);
    QTest::mouseMove(win, end);
    QTest::mouseRelease(win, Qt::LeftButton, {}, end);
    QCOMPARE(r.measurement()["width"].toInt(), 240);
    QCOMPARE(r.measurement()["height"].toInt(), 120);
    win->setProperty("zoom", 2.);
    QTest::qWait(100);
    start = area->mapToScene({40, 40}).toPoint();
    end = area->mapToScene({100, 120}).toPoint();
    QTest::mousePress(win, Qt::LeftButton, {}, start);
    QTest::mouseMove(win, end);
    QTest::mouseRelease(win, Qt::LeftButton, {}, end);
    QCOMPARE(r.measurement()["width"].toInt(), 30);
    QCOMPARE(r.measurement()["height"].toInt(), 40);
    if (qEnvironmentVariableIsSet("MANTIS_TEST_CAPTURE")) {
      QTest::qWait(100);
      QVERIFY(
          win->grabWindow().save(qEnvironmentVariable("MANTIS_TEST_CAPTURE")));
    }
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
  }
};
QTEST_MAIN(RulerTests)
#include "screenruler_tests.moc"
