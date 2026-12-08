#include "portalfilepicker.h"
#include "presentationtools.h"
#include "screencapture.h"
#include "theme.h"
#include "translator.h"
#include <QApplication>
#include <QPainter>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QVideoFrame>
#include <QtTest>

class PresentationTests : public QObject {
  Q_OBJECT
private slots:
  void providerIsolationFromHummingbird() {
    CropPreview hummingbird;
    PresentationTools dragonfly;
    QImage green(200, 120, QImage::Format_RGB32);
    green.fill(QColor("#16a34a"));
    QImage navy(300, 180, QImage::Format_RGB32);
    navy.fill(QColor("#1e293b"));

    hummingbird.acceptImage(green);
    dragonfly.acceptImage(navy);

    QVERIFY(hummingbird.source().startsWith("image://hummingbird/"));
    QVERIFY(dragonfly.source().startsWith("image://dragonfly/"));
    QCOMPARE(hummingbird.imageWidth(), 200);
    QCOMPARE(dragonfly.imageWidth(), 300);

    RulerImageProvider cropProvider(hummingbird.fullData());
    RulerImageProvider presentProvider(dragonfly.fullData());
    QSize s1, s2;
    QCOMPARE(cropProvider.requestImage("", &s1, {}).pixelColor(10, 10),
             QColor("#16a34a"));
    QCOMPARE(presentProvider.requestImage("", &s2, {}).pixelColor(10, 10),
             QColor("#1e293b"));

    dragonfly.stop();
    QVERIFY(dragonfly.source().isEmpty());
    QVERIFY(!hummingbird.source().isEmpty());
  }

  void toolsUndoRedoBoundsAndClear() {
    PresentationTools p;
    QImage base(400, 240, QImage::Format_RGB32);
    base.fill(QColor("#1f2937"));
    p.acceptImage(base);
    QVERIFY(p.overlaySource().isEmpty());

    // Freehand pen stroke.
    p.setTool("pen");
    p.setColor("#ef4444");
    p.setStrokeWidth(6);
    p.beginStroke(40, 50);
    p.updateStroke(120, 50);
    p.finishStroke(200, 50);
    QCOMPARE(p.strokeCount(), 1);
    QVERIFY(p.canUndo());
    QVERIFY(!p.canRedo());
    QVERIFY(!p.overlaySource().isEmpty());
    QCOMPARE(p.renderAnnotatedImage().pixelColor(120, 50), QColor("#ef4444"));

    // Translucent highlighter blends over background rather than painting opaque.
    p.setTool("highlighter");
    p.setColor("#facc15");
    p.beginStroke(40, 100);
    p.finishStroke(200, 100);
    QCOMPARE(p.strokeCount(), 2);
    const QColor blended = p.renderAnnotatedImage().pixelColor(120, 100);
    QVERIFY(blended != QColor("#1f2937"));
    QVERIFY(blended != QColor("#facc15"));
    QVERIFY(blended.red() > QColor("#1f2937").red());

    // Unfilled rectangle keeps interior untouched.
    p.setTool("rectangle");
    p.setColor("#22c55e");
    p.beginStroke(250, 40);
    p.finishStroke(350, 140);
    QCOMPARE(p.strokeCount(), 3);
    const QImage withRect = p.renderAnnotatedImage();
    QCOMPARE(withRect.pixelColor(300, 40), QColor("#22c55e"));
    QCOMPARE(withRect.pixelColor(300, 90), QColor("#1f2937"));

    // Zero-length shape click does not add clutter.
    p.beginStroke(30, 30);
    p.finishStroke(30, 30);
    QCOMPARE(p.strokeCount(), 3);

    // Arrow and out-of-bounds clamping.
    p.setTool("arrow");
    p.setColor("#38bdf8");
    p.beginStroke(-40, 190);
    p.finishStroke(220, 190);
    QCOMPARE(p.strokeCount(), 4);
    const QImage withArrow = p.renderAnnotatedImage();
    QCOMPARE(withArrow.pixelColor(110, 190), QColor("#38bdf8"));

    // Undo and redo.
    p.undo();
    QCOMPARE(p.strokeCount(), 3);
    QVERIFY(p.canRedo());
    QCOMPARE(p.renderAnnotatedImage().pixelColor(110, 190), QColor("#1f2937"));

    p.redo();
    QCOMPARE(p.strokeCount(), 4);
    QCOMPARE(p.renderAnnotatedImage().pixelColor(110, 190), QColor("#38bdf8"));

    // New stroke clears redo history.
    p.setTool("line");
    p.setColor("#ffffff");
    p.beginStroke(20, 220);
    p.finishStroke(180, 220);
    QVERIFY(!p.canRedo());
    QCOMPARE(p.strokeCount(), 5);

    // Clear removes all drawings while keeping the captured frame.
    p.clearAnnotations();
    QCOMPARE(p.strokeCount(), 0);
    QVERIFY(!p.canUndo());
    QVERIFY(!p.hasAnnotations());
    QVERIFY(p.overlaySource().isEmpty());
    QCOMPARE(p.imageWidth(), 400);
    QCOMPARE(p.renderAnnotatedImage().pixelColor(120, 50), QColor("#1f2937"));
  }

  void liveFramesFreezeResizeLoadAndLateCancellation() {
    PresentationTools p;
    QImage frame1(320, 180, QImage::Format_RGB32);
    frame1.fill(QColor("#111827"));

    p.capture()->m_starting = true;
    p.capture()->receiveFrame(QVideoFrame(frame1));
    QTRY_VERIFY(p.live());
    QCOMPARE(p.imageWidth(), 320);

    p.setTool("line");
    p.setColor("#ef4444");
    p.setStrokeWidth(6);
    p.beginStroke(40, 90);
    p.finishStroke(280, 90);
    QCOMPARE(p.strokeCount(), 1);

    // Next live frame with identical dimensions preserves annotations.
    QImage frame2(320, 180, QImage::Format_RGB32);
    frame2.fill(QColor("#1d4ed8"));
    p.capture()->m_clock.invalidate();
    p.capture()->receiveFrame(QVideoFrame(frame2));
    QTRY_COMPARE(p.renderAnnotatedImage().pixelColor(10, 10),
                 QColor("#1d4ed8"));
    QCOMPARE(p.strokeCount(), 1);
    QCOMPARE(p.renderAnnotatedImage().pixelColor(160, 90), QColor("#ef4444"));

    // Freeze stops live capture and keeps both the last frame and annotations.
    p.freeze();
    QVERIFY(!p.live());
    QCOMPARE(p.imageWidth(), 320);
    QCOMPARE(p.strokeCount(), 1);
    QCOMPARE(p.renderAnnotatedImage().pixelColor(160, 90), QColor("#ef4444"));

    // Dimension change clears annotations so geometry never lands on wrong region.
    QImage resized(240, 180, QImage::Format_RGB32);
    resized.fill(QColor("#334155"));
    p.acceptImage(resized);
    QCOMPARE(p.imageWidth(), 240);
    QCOMPARE(p.strokeCount(), 0);
    QVERIFY(p.overlaySource().isEmpty());
    QVERIFY(p.message().contains("Annotations were cleared"));

    // Loading a new frozen snapshot clears previous annotations even at same size.
    p.beginStroke(20, 40);
    p.finishStroke(200, 40);
    QCOMPARE(p.strokeCount(), 1);

    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath("slide.png");
    QImage slide(240, 180, QImage::Format_RGB32);
    slide.fill(QColor("#0f172a"));
    QVERIFY(slide.save(path));

    p.loader()->load(QUrl::fromLocalFile(path));
    QTRY_VERIFY(!p.loader()->busy());
    QCOMPARE(p.imageWidth(), 240);
    QCOMPARE(p.strokeCount(), 0);
    QVERIFY(p.message().contains("Frozen image ready"));

    // Late video frame conversion and file loading cancel cleanly on stop().
    p.beginStroke(30, 60);
    p.finishStroke(180, 60);
    QCOMPARE(p.strokeCount(), 1);
    p.capture()->m_starting = true;
    p.capture()->m_clock.invalidate();
    p.capture()->receiveFrame(QVideoFrame(frame1));
    p.stop();
    QTRY_VERIFY(!p.capture()->m_converting);
    QVERIFY(!p.live());
    QCOMPARE(p.imageWidth(), 0);
    QCOMPARE(p.strokeCount(), 0);
    QVERIFY(p.source().isEmpty());
  }

  void realPresentationWindowDrawUndoRedoAndZoom() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    PresentationTools p;

    QImage slide(640, 360, QImage::Format_RGB32);
    slide.fill(QColor("#182232"));
    {
      QPainter painter(&slide);
      painter.fillRect(QRect(40, 36, 560, 56), QColor("#24344d"));
      painter.fillRect(QRect(40, 116, 260, 200), QColor("#223046"));
      painter.fillRect(QRect(324, 116, 276, 200), QColor("#223046"));
      painter.fillRect(QRect(64, 148, 180, 18), QColor("#64748b"));
      painter.fillRect(QRect(64, 182, 210, 14), QColor("#475569"));
      painter.fillRect(QRect(64, 208, 160, 14), QColor("#475569"));
      painter.fillRect(QRect(352, 154, 220, 124), QColor("#1b283b"));
    }
    p.acceptImage(slide);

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
    engine.addImageProvider("dragonfly", new RulerImageProvider(p.fullData()));
    engine.addImageProvider("dragonfly-ink", new PresentationInkProvider(&p));
    engine.rootContext()->setContextProperty("presentationTools", &p);
    engine.rootContext()->setContextProperty("presentationLoader", p.loader());
    engine.rootContext()->setContextProperty("presentationCapture", &capture);
    engine.rootContext()->setContextProperty("presentationPicker", &picker);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.load(QUrl("qrc:/PresentationTools.qml"));
    QVERIFY(!engine.rootObjects().isEmpty());

    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QVERIFY(win);
    QVERIFY(QTest::qWaitForWindowExposed(win));
    QTest::qWait(100);

    auto *area = win->findChild<QQuickItem *>("drawArea");
    auto *viewport = win->findChild<QQuickItem *>("presentationViewport");
    QVERIFY(area);
    QVERIFY(viewport);

    const double factor = viewport->property("factor").toDouble();
    QVERIFY(factor > 0.0);

    // Draw a rectangle callout around the right panel and an arrow pointing to it.
    p.setTool("rectangle");
    p.setColor("#facc15");
    p.setStrokeWidth(6);
    const QPoint rectStart =
        area->mapToScene({340 * factor, 142 * factor}).toPoint();
    const QPoint rectEnd =
        area->mapToScene({584 * factor, 290 * factor}).toPoint();
    QTest::mousePress(win, Qt::LeftButton, {}, rectStart);
    QTest::mouseMove(win, rectEnd);
    QTest::mouseRelease(win, Qt::LeftButton, {}, rectEnd);
    QCOMPARE(p.strokeCount(), 1);

    p.setTool("arrow");
    p.setColor("#ef4444");
    const QPoint arrowStart =
        area->mapToScene({250 * factor, 216 * factor}).toPoint();
    const QPoint arrowEnd =
        area->mapToScene({332 * factor, 216 * factor}).toPoint();
    QTest::mousePress(win, Qt::LeftButton, {}, arrowStart);
    QTest::mouseMove(win, arrowEnd);
    QTest::mouseRelease(win, Qt::LeftButton, {}, arrowEnd);
    QCOMPARE(p.strokeCount(), 2);

    QTest::qWait(120);
    const QImage shot = win->grabWindow();
    QVERIFY(!shot.isNull());
    const QPoint arrowMid =
        area->mapToScene({286 * factor, 216 * factor}).toPoint();
    QCOMPARE(shot.pixelColor(arrowMid), QColor("#ef4444"));

    if (qEnvironmentVariableIsSet("DRAGONFLY_TEST_CAPTURE")) {
      QVERIFY(shot.save(qEnvironmentVariable("DRAGONFLY_TEST_CAPTURE")));
    }

    // Undo and redo via window shortcuts.
    QTest::keyClick(win, Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(p.strokeCount(), 1);
    QTest::qWait(80);
    QVERIFY(win->grabWindow().pixelColor(arrowMid) != QColor("#ef4444"));

    QTest::keyClick(win, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QCOMPARE(p.strokeCount(), 2);
    QTest::qWait(80);
    QCOMPARE(win->grabWindow().pixelColor(arrowMid), QColor("#ef4444"));

    // Zoom in and switch to Pan mode without creating extra strokes.
    QTest::keyClick(win, Qt::Key_Equal, Qt::ControlModifier);
    QTest::keyClick(win, Qt::Key_Equal, Qt::ControlModifier);
    QTest::keyClick(win, Qt::Key_Equal, Qt::ControlModifier);
    QTRY_COMPARE(viewport->property("factor").toDouble(), 2.0);
    QTest::keyClick(win, Qt::Key_M);
    QCOMPARE(p.tool(), QString("pan"));
    QCOMPARE(p.strokeCount(), 2);

    win->close();
    QVERIFY(p.source().isEmpty());
    QCOMPARE(p.strokeCount(), 0);
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
  }
};

QTEST_MAIN(PresentationTests)
#include "presentationtools_tests.moc"
