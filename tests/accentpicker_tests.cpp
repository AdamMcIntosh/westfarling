#include "accentcatalog.h"
#include "accentpicker.h"
#include "theme.h"
#include "translator.h"
#include <QApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSet>
#include <QTemporaryDir>
#include <QThread>
#include <QtTest>

namespace {
void put(const QString &path, const QByteArray &bytes) {
  QFile f(path);
  QVERIFY(f.open(QIODevice::WriteOnly));
  QCOMPARE(f.write(bytes), bytes.size());
}
QByteArray get(const QString &path) {
  QFile f(path);
  if (!f.open(QIODevice::ReadOnly))
    return {};
  return f.readAll();
}
} // namespace
class AccentTests : public QObject {
  Q_OBJECT
private slots:
  void cleanup() {
    qunsetenv("LARK_COPY_CAPTURE");
    qunsetenv("LARK_COPY_DELAY");
  }
  void normalizedCatalogAndSearch() {
    const auto rows = AccentCatalog::entries(QString());
    QVERIFY(rows.size() > 200);
    QSet<QString> seen;
    for (const auto &v : rows) {
      const auto c = v.toMap()["character"].toString();
      QCOMPARE(c.size(), 1);
      QCOMPARE(c.normalized(QString::NormalizationForm_C), c);
      QVERIFY(!seen.contains(c));
      seen.insert(c);
    }
    for (const auto &c : {"é", "É", "ü", "œ", "ß", "ẞ", "ș", "ł"})
      QVERIFY(AccentCatalog::contains(QString::fromUtf8(c)));
    QVERIFY(!AccentCatalog::contains("plain text"));
    QVERIFY(!AccentCatalog::contains("\n"));
    const auto letters = AccentCatalog::search(rows, "e");
    QVERIFY(letters.size() > 5);
    for (const auto &v : letters)
      QCOMPARE(v.toMap()["base"].toString(), "e");
    QCOMPARE(AccentCatalog::search(rows, "U+00E9").size(), 1);
    QVERIFY(!AccentCatalog::search(rows, "acute").isEmpty());
    QCOMPARE(AccentCatalog::search(rows, QString::fromUtf8("é")).size(), 2);
  }
  void composeHintsAreReadOnlyAndBounded() {
    QTemporaryDir dir;
    const auto path = dir.filePath("Compose");
    put(path, "<Multi_key> <apostrophe> <e> : \"é\" eacute\n<Multi_key> "
              "<quotedbl> <u> : \"ü\" udiaeresis\ninclude \"ignored-file\"\n");
    const auto rows = AccentCatalog::entries(path);
    const auto e = AccentCatalog::search(rows, "U+00E9");
    QCOMPARE(e[0].toMap()["compose"].toString(), "' → e");
    put(path, QByteArray(2097153, 'x'));
    const auto large =
        AccentCatalog::search(AccentCatalog::entries(path), "U+00E9");
    QVERIFY(large[0].toMap()["compose"].toString().isEmpty());
  }
  void favoritesConcurrentPersistenceAndMalformedState() {
    QTemporaryDir dir;
    const auto path = dir.filePath("state.json");
    AccentPicker a(path, "/bin/false", {}), b(path, "/bin/false", {});
    a.toggleFavorite("é");
    b.toggleFavorite("ü");
    a.reload();
    a.setView(1);
    QCOMPARE(a.results().size(), 2);
    a.toggleFavorite("é");
    QCOMPARE(a.results().size(), 1);
    put(path, "broken");
    const auto original = get(path);
    a.toggleFavorite("é");
    QCOMPARE(get(path), original);
    QVERIFY(!a.message().isEmpty());
    a.clearRecent();
    QCOMPARE(get(path), original);
  }
  void explicitCopyAndRecentOrder() {
    QTemporaryDir dir;
    const auto path = dir.filePath("state.json"),
               captured = dir.filePath("clipboard");
    qputenv("LARK_COPY_CAPTURE", captured.toUtf8());
    AccentPicker b(path, QCoreApplication::applicationFilePath(), {});
    b.search("e");
    QVERIFY(!QFile::exists(captured));
    b.copy("é");
    QTRY_VERIFY(!b.busy());
    QCOMPARE(get(captured), QByteArray("é"));
    QVERIFY(b.message().startsWith("Copied"));
    b.copy("ü");
    QTRY_VERIFY(!b.busy());
    b.copy("é");
    QTRY_VERIFY(!b.busy());
    b.search("");
    b.setView(2);
    QCOMPARE(b.results().size(), 2);
    QCOMPARE(b.results()[0].toMap()["character"].toString(), "é");
    b.toggleFavorite("é");
    b.clearRecent();
    QCOMPARE(b.results().size(), 0);
    b.setView(1);
    QCOMPARE(b.results().size(), 1);
    QCOMPARE(get(captured), QByteArray("é"));
  }
  void failedAndCancelledCopyDoNotRemember() {
    QTemporaryDir dir;
    const auto path = dir.filePath("state.json");
    AccentPicker failed(path, "/bin/false", {});
    failed.copy("é");
    QTRY_VERIFY(!failed.busy());
    QVERIFY(failed.message().contains("Could not copy"));
    failed.setView(2);
    QVERIFY(failed.results().isEmpty());
    qputenv("LARK_COPY_DELAY", "1");
    AccentPicker delayed(path, QCoreApplication::applicationFilePath(), {});
    delayed.copy("é");
    QVERIFY(delayed.busy());
    delayed.cancel();
    QTRY_VERIFY(!delayed.busy());
    QVERIFY(delayed.message().contains("cancelled"));
    delayed.setView(2);
    QVERIFY(delayed.results().isEmpty());
  }
  void successfulCopyWithStorageFailureIsReported() {
    QTemporaryDir dir;
    const auto path = dir.filePath("state.json"),
               captured = dir.filePath("clipboard");
    put(path, "broken");
    qputenv("LARK_COPY_CAPTURE", captured.toUtf8());
    AccentPicker b(path, QCoreApplication::applicationFilePath(), {});
    b.copy("é");
    QTRY_VERIFY(!b.busy());
    QCOMPARE(get(captured), QByteArray("é"));
    QVERIFY(b.message().contains("could not be saved"));
    QCOMPARE(get(path), QByteArray("broken"));
  }
  void realWindowKeyboard() {
    QTemporaryDir dir;
    const auto captured = dir.filePath("clipboard");
    qputenv("LARK_COPY_CAPTURE", captured.toUtf8());
    const auto compose = dir.filePath("Compose");
    put(compose, "<Multi_key> <apostrophe> <e> : \"é\" eacute\n");
    AccentPicker b(dir.filePath("state.json"),
                   QCoreApplication::applicationFilePath(), compose);
    Theme theme(dir.path(), nullptr, "/bin/true", dir.filePath("events"));
    Translator translator(dir.filePath("language"));
    QQmlApplicationEngine engine;
    QStringList warnings;
    connect(&engine, &QQmlEngine::warnings, this,
            [&](const QList<QQmlError> &errors) {
              for (const auto &e : errors)
                warnings << e.toString();
            });
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("accentPicker", &b);
    engine.load(QUrl("qrc:/AccentPicker.qml"));
    QVERIFY(!engine.rootObjects().isEmpty());
    auto *win = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    QVERIFY(QTest::qWaitForWindowExposed(win));
    QTest::keyClick(win, Qt::Key_E);
    QTRY_VERIFY(b.results().size() > 5);
    for (const auto &v : b.results())
      QCOMPARE(v.toMap()["base"].toString(), "e");
    QTest::keyClick(win, Qt::Key_Down);
    const auto selected = win->property("selection").toString();
    QCOMPARE(win->property("selectedIndex").toInt(), 1);
    QVERIFY(!selected.isEmpty());
    QVERIFY(!QFile::exists(captured));
    QTest::keyClick(win, Qt::Key_D, Qt::ControlModifier);
    QVERIFY(b.results()[1].toMap()["favorite"].toBool());
    QTest::keyClick(win, Qt::Key_Return);
    QTRY_VERIFY(!b.busy());
    QCOMPARE(get(captured), selected.toUtf8());
    if (qEnvironmentVariableIsSet("LARK_TEST_CAPTURE")) {
      QTest::qWait(200);
      QVERIFY(
          win->grabWindow().save(qEnvironmentVariable("LARK_TEST_CAPTURE")));
    }
    QTest::keyClick(win, Qt::Key_F1);
    QTest::qWait(100);
    QTest::keyClick(win, Qt::Key_Escape);
    QTest::qWait(100);
    QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
  }
};
int main(int argc, char **argv) {
  if (argc > 1 && QByteArray(argv[1]) == "--type") {
    QCoreApplication app(argc, argv);
    if (qEnvironmentVariableIsSet("LARK_COPY_DELAY"))
      QThread::msleep(2000);
    QFile input;
    if (!input.open(stdin, QIODevice::ReadOnly))
      return 1;
    const auto bytes = input.readAll();
    QFile output(qEnvironmentVariable("LARK_COPY_CAPTURE"));
    if (!output.open(QIODevice::WriteOnly))
      return 1;
    return output.write(bytes) == bytes.size() ? 0 : 1;
  }
  QApplication app(argc, argv);
  AccentTests tests;
  return QTest::qExec(&tests, argc, argv);
}
#include "accentpicker_tests.moc"
