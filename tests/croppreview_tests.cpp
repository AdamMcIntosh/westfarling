#include "croppreview.h"
#include "portalfilepicker.h"
#include "screencapture.h"
#include "theme.h"
#include "translator.h"
#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QVideoFrame>
#include <QtTest>
class CropTests : public QObject {
  Q_OBJECT
private slots:
  void frameSelectionAndSizeChange() {
    CropPreview b;
    QVERIFY(!b.live());
    QVERIFY(!b.starting());
    QVERIFY(b.source().isEmpty());
    QImage image(400, 200, QImage::Format_RGB32);
    image.fill(Qt::green);
    b.acceptImage(image);
    b.select(320, 160, 80, 40);
    QCOMPARE(b.crop()["x"].toInt(), 80);
    QCOMPARE(b.crop()["width"].toInt(), 240);
    QCOMPARE(b.crop()["height"].toInt(), 120);
    QVERIFY(!b.cropSource().isEmpty());
    image.fill(Qt::red);
    b.acceptImage(image);
    QCOMPARE(b.crop()["width"].toInt(), 240);
    RulerImageProvider provider(b.fullData());
    QSize size;
    QCOMPARE(provider.requestImage("", &size, {}).pixelColor(100, 50),
             QColor(Qt::red));
    b.freeze();
    QVERIFY(!b.live());
    QCOMPARE(b.imageWidth(), 400);
    QCOMPARE(b.crop()["width"].toInt(), 240);
    QImage changed(300, 200, QImage::Format_RGB32);
    changed.fill(Qt::blue);
    b.acceptImage(changed);
    QVERIFY(b.cropSource().isEmpty());
    QCOMPARE(b.crop()["width"].toInt(), 0);
    b.select(10, 10, 10, 20);
    QVERIFY(b.cropSource().isEmpty());
    b.stop();
    QVERIFY(b.source().isEmpty());
    QCOMPARE(b.imageWidth(), 0);
    QVERIFY(provider.requestImage("", &size, {}).isNull());
  }
  void loadImageAndStop() {
    QTemporaryDir dir;
    QImage image(320, 160, QImage::Format_RGB32);
    image.fill(Qt::cyan);
    const auto path = dir.filePath("fixture.png");
    QVERIFY(image.save(path));
    CropPreview b;
    b.loader()->load(QUrl::fromLocalFile(path));
    QTRY_VERIFY(!b.loader()->busy());
    QCOMPARE(b.imageWidth(), 320);
    QVERIFY(!b.live());
    b.select(0, 0, 80, 40);
    b.stop();
    QCOMPARE(b.loader()->imageWidth(), 0);
    QCOMPARE(b.imageWidth(), 0);
    b.loader()->load(QUrl::fromLocalFile(path));
    b.stop();
    QTRY_VERIFY(!b.loader()->busy());
    QCOMPARE(b.imageWidth(), 0);
  }
  void videoFramesAndLateCancellation() {
    CropPreview b;
    QImage image(320, 160, QImage::Format_RGB32);
    image.fill(Qt::magenta);
    b.m_starting = true;
    b.receiveFrame(QVideoFrame(image));
    QTRY_VERIFY(b.live());
    QCOMPARE(b.imageWidth(), 320);
    b.select(0, 0, 80, 40);
    b.freeze();
    QVERIFY(!b.live());
    QCOMPARE(b.crop()["width"].toInt(), 80);
    b.stop();
    b.m_starting = true;
    b.m_clock.invalidate();
    b.receiveFrame(QVideoFrame(image));
    b.stop();
    QTRY_VERIFY(!b.m_converting);
    QVERIFY(!b.live());
    QCOMPARE(b.imageWidth(), 0);
  }
  void realCropWindow() {
    QTemporaryDir dir;
    CropPreview b;
    QImage image(400, 200, QImage::Format_RGB32);
    image.fill(QColor("#304060"));
    for (int y = 40; y < 160; ++y)
      for (int x = 80; x < 320; ++x)
        image.setPixelColor(x, y, QColor("#e0b060"));
    b.acceptImage(image);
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
    engine.addImageProvider("hummingbird",
                            new RulerImageProvider(b.fullData()));
    engine.rootContext()->setContextProperty("cropPreview", &b);
    engine.rootContext()->setContextProperty("cropLoader", b.loader());
    engine.rootContext()->setContextProperty("cropCapture", &capture);
    engine.rootContext()->setContextProperty("cropPicker", &picker);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.load(QUrl("qrc:/CropPreview.qml"));
    QVERIFY(!engine.rootObjects().isEmpty());
    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QVERIFY(QTest::qWaitForWindowExposed(win));
    auto *area = win->findChild<QQuickItem *>("cropArea");
    QVERIFY(area);
    const auto start = area->mapToScene({80, 40}).toPoint(),
               end = area->mapToScene({320, 160}).toPoint();
    QTest::mousePress(win, Qt::LeftButton, {}, start);
    QTest::mouseMove(win, end);
    QTest::mouseRelease(win, Qt::LeftButton, {}, end);
    QCOMPARE(b.crop()["width"].toInt(), 240);
    QCOMPARE(b.crop()["height"].toInt(), 120);
    auto *preview = win->findChild<QQuickWindow *>("croppedPreview");
    QVERIFY(preview);
    preview->show();
    QVERIFY(QTest::qWaitForWindowExposed(preview));
    QTest::qWait(150);
    const auto shot = preview->grabWindow();
    QVERIFY(!shot.isNull());
    QCOMPARE(shot.pixelColor(shot.width() / 2, shot.height() / 2),
             QColor("#e0b060"));
    if (qEnvironmentVariableIsSet("HUMMINGBIRD_TEST_CAPTURE")) {
      QVERIFY(shot.save(qEnvironmentVariable("HUMMINGBIRD_TEST_CAPTURE")));
    }
    preview->close();
    QVERIFY(!b.source().isEmpty());
    win->close();
    QVERIFY(b.source().isEmpty());
    QVERIFY(!preview->isVisible());
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
  }
};
QTEST_MAIN(CropTests)
#include "croppreview_tests.moc"
