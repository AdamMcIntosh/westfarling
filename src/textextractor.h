#pragma once
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QUrl>
#include <atomic>
#include <functional>
#include <memory>

struct OcrCommandResult {
  int exitCode = -1;
  QByteArray stdOut;
  QByteArray stdErr;
  QString error;
};

class TextExtractor : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool busy READ busy NOTIFY changed)
  Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY changed)
  Q_PROPERTY(QStringList installedLanguages READ installedLanguages NOTIFY
                 changed)
  Q_PROPERTY(QStringList missingLanguages READ missingLanguages NOTIFY changed)
  Q_PROPERTY(bool ocrReady READ ocrReady NOTIFY changed)
  Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)
  Q_PROPERTY(QString message READ message NOTIFY changed)
  Q_PROPERTY(QString sourceLabel READ sourceLabel NOTIFY changed)
public:
  using Runner = std::function<OcrCommandResult(
      const QString &program, const QStringList &args,
      const QByteArray &stdIn, std::atomic_bool &cancel)>;

  explicit TextExtractor(QObject *parent = nullptr, Runner runner = nullptr,
                         const QString &configuredLangs = QString());
  ~TextExtractor() override;

  static OcrCommandResult defaultRun(const QString &program,
                                     const QStringList &args,
                                     const QByteArray &stdIn,
                                     std::atomic_bool &cancel);
  static QStringList parseLanguageList(const QByteArray &output);
  static QJsonObject inspectEnvironment(Runner runner,
                                        const QString &configuredLangs);
  static QJsonObject extractFile(const QString &filePath,
                                 const QString &language, Runner runner,
                                 std::atomic_bool &cancel);

  bool busy() const { return m_busy; }
  QString language() const { return m_language; }
  void setLanguage(const QString &language);
  QStringList installedLanguages() const { return m_installed; }
  QStringList missingLanguages() const;
  bool ocrReady() const;
  QString text() const { return m_text; }
  void setText(const QString &text);
  QString message() const { return m_message; }
  QString sourceLabel() const { return m_sourceLabel; }

  Q_INVOKABLE void refreshLanguages();
  Q_INVOKABLE void extractFromUrl(const QUrl &url);
  Q_INVOKABLE void launchDesktopCapture();
  Q_INVOKABLE void copyText();
  Q_INVOKABLE void clearText();
  Q_INVOKABLE void cancel();
  void reportError(const QString &message);

signals:
  void changed();
  void textChanged();

private:
  Runner m_runner;
  QString m_configured;
  QString m_language;
  QStringList m_installed;
  QString m_text;
  QString m_message;
  QString m_sourceLabel;
  std::shared_ptr<std::atomic_bool> m_cancel;
  bool m_busy = false;
  bool m_quickCapturing = false;
};
