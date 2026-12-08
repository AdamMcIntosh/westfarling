#include "portalfilepicker.h"
#include "screencapture.h"
#include "textextractor.h"
#include "theme.h"
#include "translator.h"
#include <QApplication>
#include <QClipboard>
#include <QImage>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtTest>

class TextExtractorTests : public QObject {
  Q_OBJECT
private slots:
  void languageInspectionAndMissingPackReporting() {
    auto fakeRunner = [](const QString &prog, const QStringList &args,
                         const QByteArray &,
                         std::atomic_bool &) -> OcrCommandResult {
      if (prog == "tesseract" && args == QStringList{"--list-langs"}) {
        return {0,
                "List of available languages in \"/usr/share/tessdata/\" (3):\n"
                "ara\neng\nosd\n",
                {},
                {}};
      }
      return {1, {}, "unexpected", {}};
    };

    const auto ok = TextExtractor::inspectEnvironment(fakeRunner, "eng+ara");
    QVERIFY(ok["valid"].toBool());
    QCOMPARE(ok["installedLanguages"].toArray().size(), 2);

    const auto missing =
        TextExtractor::inspectEnvironment(fakeRunner, "eng+dan");
    QVERIFY(!missing["valid"].toBool());
    QCOMPARE(missing["missingLanguages"].toArray().first().toString(),
             QString("dan"));
  }

  void boundedImageExtractionAndExplicitCopy() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QImage img(240, 80, QImage::Format_RGB32);
    img.fill(Qt::white);
    const QString path = dir.filePath("note.png");
    QVERIFY(img.save(path));

    auto fakeRunner = [](const QString &prog, const QStringList &args,
                         const QByteArray &stdIn,
                         std::atomic_bool &) -> OcrCommandResult {
      if (prog == "tesseract" && args.contains("--list-langs")) {
        return {0,
                "List of available languages in \"/usr/share/tessdata/\" (1):\neng\n",
                {},
                {}};
      }
      if (prog == "tesseract" && args.first() == "stdin") {
        if (stdIn.isEmpty())
          return {1, {}, "empty stdin", {}};
        return {0, "Westfarthing Shire Notice\n\f", {}, {}};
      }
      return {1, {}, "unexpected", {}};
    };

    QGuiApplication::clipboard()->setText("preserve-existing-clipboard");

    TextExtractor extractor(nullptr, fakeRunner, "eng");
    extractor.refreshLanguages();
    QTRY_VERIFY(!extractor.busy());
    QVERIFY(extractor.ocrReady());

    extractor.extractFromUrl(QUrl::fromLocalFile(path));
    QTRY_VERIFY(!extractor.busy());
    QCOMPARE(extractor.text(), QString("Westfarthing Shire Notice"));
    // Extraction alone never overwrites the clipboard.
    QCOMPARE(QGuiApplication::clipboard()->text(),
             QString("preserve-existing-clipboard"));

    extractor.setText("Westfarthing Edited Notice");
    extractor.copyText();
    QCOMPARE(QGuiApplication::clipboard()->text(),
             QString("Westfarthing Edited Notice"));

    extractor.clearText();
    QVERIFY(extractor.text().isEmpty());
  }

  void realWindowLoadsEditsAndCopiesWithoutWarnings() {
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QImage img(200, 80, QImage::Format_RGB32);
    img.fill(Qt::white);
    const QString path = dir.filePath("sample.png");
    QVERIFY(img.save(path));

    auto fakeRunner = [](const QString &, const QStringList &args,
                         const QByteArray &,
                         std::atomic_bool &) -> OcrCommandResult {
      if (args.contains("--list-langs"))
        return {0, "List of available languages (1):\neng\n", {}, {}};
      return {0, "Recognized Line 1\n", {}, {}};
    };

    TextExtractor extractor(nullptr, fakeRunner, "eng");
    ScreenCapture capture(nullptr, "org.westfarthing.MissingCapture");
    PortalFilePicker picker(nullptr, "org.westfarthing.MissingPortal");
    Theme theme(dir.path(), nullptr, "/bin/true", dir.filePath("events"));
    Translator translator(dir.filePath("language"));

    QQmlApplicationEngine engine;
    QStringList warnings;
    connect(&engine, &QQmlEngine::warnings, this,
            [&](const QList<QQmlError> &errors) {
              for (const auto &e : errors)
                warnings << e.toString();
            });
    engine.rootContext()->setContextProperty("textExtractor", &extractor);
    engine.rootContext()->setContextProperty("ocrCapture", &capture);
    engine.rootContext()->setContextProperty("ocrPicker", &picker);
    engine.rootContext()->setContextProperty("initialOcrFile", QUrl());
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.load(QUrl("qrc:/TextExtractor.qml"));
    QVERIFY(!engine.rootObjects().isEmpty());

    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QVERIFY(QTest::qWaitForWindowExposed(win));
    QTRY_VERIFY(extractor.ocrReady());

    extractor.extractFromUrl(QUrl::fromLocalFile(path));
    QTRY_COMPARE(extractor.text(), QString("Recognized Line 1"));

    QGuiApplication::clipboard()->clear();
    QTest::keyClick(win, Qt::Key_C, Qt::ControlModifier | Qt::ShiftModifier);
    QCOMPARE(QGuiApplication::clipboard()->text(),
             QString("Recognized Line 1"));

    win->close();
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
  }
};

QTEST_MAIN(TextExtractorTests)
#include "textextractor_tests.moc"
