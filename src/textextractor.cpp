#include "textextractor.h"
#include <QBuffer>
#include <QClipboard>
#include <QElapsedTimer>
#include <QEventLoopLocker>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QImageReader>
#include <QJsonArray>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QThread>

OcrCommandResult TextExtractor::defaultRun(const QString &program,
                                           const QStringList &args,
                                           const QByteArray &stdIn,
                                           std::atomic_bool &cancel) {
  OcrCommandResult out;
  const QString exe = QStandardPaths::findExecutable(program);
  if (exe.isEmpty()) {
    out.error = QStringLiteral("Missing executable: %1").arg(program);
    return out;
  }
  QProcess proc;
  proc.start(exe, args);
  if (!proc.waitForStarted(3000)) {
    out.error = proc.errorString();
    return out;
  }
  if (!stdIn.isEmpty()) {
    proc.write(stdIn);
  }
  proc.closeWriteChannel();

  QElapsedTimer timer;
  timer.start();
  while (!proc.waitForFinished(100)) {
    if (cancel.load()) {
      proc.kill();
      proc.waitForFinished(1000);
      out.error = QStringLiteral("cancelled");
      return out;
    }
    if (timer.elapsed() > 30000) {
      proc.kill();
      proc.waitForFinished(1000);
      out.error = QStringLiteral("OCR timed out after 30 seconds.");
      return out;
    }
  }
  out.exitCode =
      proc.exitStatus() == QProcess::NormalExit ? proc.exitCode() : -1;
  out.stdOut = proc.readAllStandardOutput().left(1024 * 1024);
  out.stdErr = proc.readAllStandardError().left(65536);
  return out;
}

QStringList TextExtractor::parseLanguageList(const QByteArray &output) {
  QStringList langs;
  const auto lines =
      QString::fromUtf8(output).split('\n', Qt::SkipEmptyParts);
  static const QRegularExpression validLang("^[A-Za-z0-9_]+$");
  for (int i = 0; i < lines.size(); ++i) {
    const QString trimmed = lines[i].trimmed();
    if (i == 0 && trimmed.startsWith("List of available languages"))
      continue;
    if (trimmed.isEmpty() || trimmed == "osd")
      continue;
    if (validLang.match(trimmed).hasMatch() && !langs.contains(trimmed))
      langs.append(trimmed);
  }
  langs.sort();
  return langs;
}

static bool validLanguageSpec(const QString &spec) {
  static const QRegularExpression re("^[A-Za-z0-9_]+(\\+[A-Za-z0-9_]+)*$");
  return re.match(spec).hasMatch();
}

QJsonObject TextExtractor::inspectEnvironment(Runner runner,
                                              const QString &configuredLangs) {
  if (!runner)
    runner = defaultRun;
  std::atomic_bool cancel{false};
  const QString requested =
      configuredLangs.trimmed().isEmpty()
          ? (qEnvironmentVariable("OMARCHY_OCR_LANGS").trimmed().isEmpty()
                 ? QStringLiteral("eng")
                 : qEnvironmentVariable("OMARCHY_OCR_LANGS").trimmed())
          : configuredLangs.trimmed();
  const auto res = runner("tesseract", {"--list-langs"}, {}, cancel);
  const QStringList installed =
      res.exitCode == 0 ? parseLanguageList(res.stdOut) : QStringList();
  const QStringList reqList = requested.split('+', Qt::SkipEmptyParts);
  QStringList missing;
  for (const auto &lang : reqList) {
    if (!installed.contains(lang.trimmed()))
      missing.append(lang.trimmed());
  }
  QString error;
  if (!res.error.isEmpty())
    error = res.error;
  else if (res.exitCode != 0)
    error = QString::fromUtf8(res.stdErr).trimmed();
  else if (installed.isEmpty())
    error = QStringLiteral("No Tesseract OCR language data installed.");
  else if (!missing.isEmpty())
    error = QStringLiteral("Missing OCR language data: %1")
                .arg(missing.join(", "));

  return {
      {"valid", error.isEmpty()},
      {"requestedLanguage", requested},
      {"installedLanguages", QJsonArray::fromStringList(installed)},
      {"missingLanguages", QJsonArray::fromStringList(missing)},
      {"error", error},
  };
}

QJsonObject TextExtractor::extractFile(const QString &filePath,
                                       const QString &language, Runner runner,
                                       std::atomic_bool &cancel) {
  if (!runner)
    runner = defaultRun;
  const QString lang = language.trimmed().isEmpty() ? QStringLiteral("eng")
                                                    : language.trimmed();
  if (!validLanguageSpec(lang)) {
    return {{"valid", false},
            {"error", tr("Invalid OCR language code.")},
            {"text", QString()}};
  }
  QFile f(filePath);
  QFileInfo info(f);
  if (!info.isFile() || info.size() > 32 * 1024 * 1024 ||
      !f.open(QIODevice::ReadOnly)) {
    return {{"valid", false},
            {"error", tr("Could not read image (maximum 32 MiB).")},
            {"text", QString()}};
  }
  const QByteArray bytes = f.read(32 * 1024 * 1024 + 1);
  if (bytes.size() > 32 * 1024 * 1024) {
    return {{"valid", false},
            {"error", tr("Could not read image (maximum 32 MiB).")},
            {"text", QString()}};
  }
  QBuffer buf;
  buf.setData(bytes);
  buf.open(QIODevice::ReadOnly);
  QImageReader reader(&buf);
  reader.setAutoTransform(true);
  const QByteArray fmt = reader.format();
  const QSize sz = reader.size();
  if ((fmt != "png" && fmt != "jpeg" && fmt != "bmp") ||
      reader.imageCount() > 1 || !sz.isValid() ||
      qint64(sz.width()) * sz.height() > 32000000) {
    return {{"valid", false},
            {"error",
             tr("Use a static PNG, JPEG or BMP image up to 32 million pixels.")},
            {"text", QString()}};
  }
  if (cancel.load()) {
    return {{"valid", false},
            {"error", tr("OCR cancelled.")},
            {"text", QString()}};
  }
  const QImage decoded = reader.read();
  if (decoded.isNull()) {
    return {{"valid", false},
            {"error", tr("The image could not be decoded.")},
            {"text", QString()}};
  }

  // Re-encode normalized PNG for tesseract stdin so no file path is ever passed
  // or misinterpreted as an option, and EXIF rotation is already applied.
  QByteArray pngBytes;
  QBuffer outBuf(&pngBytes);
  outBuf.open(QIODevice::WriteOnly);
  if (!decoded.save(&outBuf, "PNG")) {
    return {{"valid", false},
            {"error", tr("Could not prepare image for OCR.")},
            {"text", QString()}};
  }
  if (cancel.load()) {
    return {{"valid", false},
            {"error", tr("OCR cancelled.")},
            {"text", QString()}};
  }

  const auto res =
      runner("tesseract",
             {"stdin", "stdout", "--oem", "1", "--psm", "6", "-l", lang,
              "--dpi", "300", "-c", "preserve_interword_spaces=1"},
             pngBytes, cancel);
  if (cancel.load() || res.error == "cancelled") {
    return {{"valid", false},
            {"error", tr("OCR cancelled.")},
            {"text", QString()}};
  }
  if (!res.error.isEmpty()) {
    return {{"valid", false}, {"error", res.error}, {"text", QString()}};
  }
  if (res.exitCode != 0) {
    const QString detail = QString::fromUtf8(res.stdErr).trimmed();
    return {{"valid", false},
            {"error", detail.isEmpty()
                          ? tr("Tesseract OCR failed (exit code %1).")
                                .arg(res.exitCode)
                          : tr("Tesseract OCR failed: %1").arg(detail)},
            {"text", QString()}};
  }
  QString extracted = QString::fromUtf8(res.stdOut);
  while (extracted.endsWith('\n') || extracted.endsWith('\r') ||
         extracted.endsWith('\f'))
    extracted.chop(1);
  return {
      {"valid", true},
      {"language", lang},
      {"width", decoded.width()},
      {"height", decoded.height()},
      {"text", extracted},
      {"empty", extracted.trimmed().isEmpty()},
      {"error", QString()},
  };
}

TextExtractor::TextExtractor(QObject *parent, Runner runner,
                             const QString &configuredLangs)
    : QObject(parent),
      m_runner(runner ? std::move(runner) : Runner(defaultRun)),
      m_configured(configuredLangs.trimmed().isEmpty()
                       ? qEnvironmentVariable("OMARCHY_OCR_LANGS").trimmed()
                       : configuredLangs.trimmed()) {
  m_language = m_configured.isEmpty() ? QStringLiteral("eng") : m_configured;
}

TextExtractor::~TextExtractor() { cancel(); }

void TextExtractor::setLanguage(const QString &language) {
  const QString trimmed = language.trimmed();
  if (trimmed.isEmpty() || !validLanguageSpec(trimmed) ||
      m_language == trimmed)
    return;
  m_language = trimmed;
  emit changed();
}

QStringList TextExtractor::missingLanguages() const {
  QStringList missing;
  for (const auto &part : m_language.split('+', Qt::SkipEmptyParts)) {
    if (!m_installed.contains(part.trimmed()))
      missing.append(part.trimmed());
  }
  return missing;
}

bool TextExtractor::ocrReady() const {
  return !m_installed.isEmpty() && missingLanguages().isEmpty();
}

void TextExtractor::setText(const QString &text) {
  if (m_text == text)
    return;
  m_text = text;
  emit textChanged();
}

void TextExtractor::reportError(const QString &message) {
  m_message = message;
  emit changed();
}

void TextExtractor::cancel() {
  if (m_cancel)
    m_cancel->store(true);
}

void TextExtractor::refreshLanguages() {
  if (m_busy)
    return;
  m_busy = true;
  emit changed();
  auto cancelFlag = std::make_shared<std::atomic_bool>(false);
  m_cancel = cancelFlag;
  const auto runner = m_runner;
  const QString lang = m_language;
  auto result = std::make_shared<QJsonObject>();
  auto locker = std::make_shared<QEventLoopLocker>();
  auto *worker = QThread::create([runner, lang, result, locker] {
    *result = inspectEnvironment(runner, lang);
  });
  connect(worker, &QThread::finished, this,
          [this, result, cancelFlag, locker] {
            m_busy = false;
            m_cancel.reset();
            if (cancelFlag->load()) {
              emit changed();
              return;
            }
            QStringList langs;
            for (const auto &v : (*result)["installedLanguages"].toArray())
              langs.append(v.toString());
            m_installed = langs;
            const QStringList missing = missingLanguages();
            if (m_installed.isEmpty()) {
              const QString err = (*result)["error"].toString();
              m_message =
                  err.isEmpty()
                      ? tr("No Tesseract OCR language packs were found.")
                      : err;
            } else if (!missing.isEmpty()) {
              m_message =
                  tr("Missing OCR language data for %1. Install the corresponding tesseract-data package or pick an installed language.")
                      .arg(missing.join(", "));
            } else {
              m_message =
                  tr("OCR ready (%1). Capture a screenshot or open an image to extract text.")
                      .arg(m_language);
            }
            emit changed();
          });
  connect(worker, &QThread::finished, worker, &QObject::deleteLater);
  worker->start();
}

void TextExtractor::extractFromUrl(const QUrl &url) {
  if (m_busy)
    return;
  if (!url.isLocalFile()) {
    reportError(tr("Choose a local PNG, JPEG or BMP image."));
    return;
  }
  if (!ocrReady()) {
    const auto missing = missingLanguages();
    reportError(
        missing.isEmpty()
            ? tr("No Tesseract OCR language packs were found.")
            : tr("Missing OCR language data for %1. Install the corresponding tesseract-data package or pick an installed language.")
                  .arg(missing.join(", ")));
    return;
  }
  m_busy = true;
  m_message = tr("Extracting text with Tesseract (%1)…").arg(m_language);
  emit changed();

  auto cancelFlag = std::make_shared<std::atomic_bool>(false);
  m_cancel = cancelFlag;
  const auto runner = m_runner;
  const QString path = url.toLocalFile();
  const QString lang = m_language;
  auto result = std::make_shared<QJsonObject>();
  auto locker = std::make_shared<QEventLoopLocker>();
  auto *worker = QThread::create([path, lang, runner, cancelFlag, result, locker] {
    *result = extractFile(path, lang, runner, *cancelFlag);
  });
  connect(worker, &QThread::finished, this,
          [this, path, result, locker] {
            m_busy = false;
            m_cancel.reset();
            if (!(*result)["valid"].toBool()) {
              m_message = (*result)["error"].toString();
              emit changed();
              return;
            }
            m_sourceLabel = QFileInfo(path).fileName();
            const QString extracted = (*result)["text"].toString();
            setText(extracted);
            m_message =
                extracted.trimmed().isEmpty()
                    ? tr("No text was recognized in %1.").arg(m_sourceLabel)
                    : tr("Recognized text from %1. Review or edit below, then copy explicitly.")
                          .arg(m_sourceLabel);
            emit changed();
          });
  connect(worker, &QThread::finished, worker, &QObject::deleteLater);
  worker->start();
}

void TextExtractor::launchDesktopCapture() {
  if (m_quickCapturing)
    return;
  const QString omarchyExe = QStandardPaths::findExecutable("omarchy");
  if (omarchyExe.isEmpty()) {
    reportError(tr("Omarchy desktop capture command is unavailable."));
    return;
  }
  auto *proc = new QProcess(this);
  proc->setStandardInputFile(QProcess::nullDevice());
  proc->setStandardOutputFile(QProcess::nullDevice());
  proc->setStandardErrorFile(QProcess::nullDevice());
  m_quickCapturing = true;
  m_message = tr("Select a screen region for direct clipboard OCR…");
  emit changed();
  connect(proc, &QProcess::errorOccurred, this,
          [this, proc](QProcess::ProcessError err) {
            if (err == QProcess::FailedToStart) {
              m_quickCapturing = false;
              proc->deleteLater();
              reportError(tr("Could not start Omarchy region OCR."));
            }
          });
  connect(proc, &QProcess::finished, this,
          [this, proc](int code, QProcess::ExitStatus status) {
            m_quickCapturing = false;
            proc->deleteLater();
            if (status == QProcess::NormalExit && code == 0)
              reportError(tr("Region OCR finished (copied by Omarchy if a region with text was selected)."));
            else
              reportError(tr("Region OCR ended without recognized text (exit code %1).").arg(code));
          });
  proc->start(omarchyExe, {"capture", "text"});
}

void TextExtractor::copyText() {
  if (m_text.isEmpty())
    return;
  QGuiApplication::clipboard()->setText(m_text);
  reportError(tr("Extracted text copied to the clipboard."));
}

void TextExtractor::clearText() {
  setText(QString());
  m_sourceLabel.clear();
  reportError(tr("Cleared extracted text."));
}
