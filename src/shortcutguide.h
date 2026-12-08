#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <atomic>
#include <functional>
#include <memory>

struct ShortcutCommandResult {
  int exitCode = -1;
  QByteArray stdOut;
  QString error;
};

class ShortcutGuide : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool busy READ busy NOTIFY changed)
  Q_PROPERTY(QString query READ query WRITE setQuery NOTIFY filterChanged)
  Q_PROPERTY(QString sourceFilter READ sourceFilter WRITE setSourceFilter NOTIFY
                 filterChanged)
  Q_PROPERTY(QVariantList entries READ entries NOTIFY filterChanged)
  Q_PROPERTY(QString moveSummary READ moveSummary NOTIFY changed)
  Q_PROPERTY(QString resizeSummary READ resizeSummary NOTIFY changed)
  Q_PROPERTY(QString zoomSummary READ zoomSummary NOTIFY changed)
  Q_PROPERTY(QString message READ message NOTIFY changed)
  Q_PROPERTY(bool canLaunchMenu READ canLaunchMenu NOTIFY changed)
public:
  using Runner = std::function<ShortcutCommandResult(
      const QString &program, const QStringList &args)>;

  explicit ShortcutGuide(QObject *parent = nullptr, Runner runner = nullptr,
                         const QString &manifestDir = QString());
  ~ShortcutGuide() override = default;

  static ShortcutCommandResult defaultRun(const QString &program,
                                          const QStringList &args);
  static QString formatChord(int modmask, const QString &rawKey, int keycode);
  static QVariantList parseHyprctlBinds(const QByteArray &text);
  static double parseZoomFactor(const QByteArray &jsonText);
  static QVariantList loadManifests(const QString &dirPath,
                                    QStringList *warnings = nullptr);
  static QVariantList westfarthingShortcuts();
  static QJsonObject collectSnapshot(Runner runner,
                                     const QString &manifestDir = QString(),
                                     const QString &query = QString());

  bool busy() const { return m_busy; }
  QString query() const { return m_query; }
  void setQuery(const QString &query);
  QString sourceFilter() const { return m_sourceFilter; }
  void setSourceFilter(const QString &filter);
  QVariantList entries() const { return m_filtered; }
  QString moveSummary() const { return m_moveSummary; }
  QString resizeSummary() const { return m_resizeSummary; }
  QString zoomSummary() const { return m_zoomSummary; }
  QString message() const { return m_message; }
  bool canLaunchMenu() const { return m_canLaunchMenu; }

  Q_INVOKABLE void refresh();
  Q_INVOKABLE void openOmarchyMenu();

signals:
  void changed();
  void filterChanged();

private:
  void applyFilter();
  Runner m_runner;
  QString m_manifestDir;
  QString m_query;
  QString m_sourceFilter = "all";
  QVariantList m_allEntries;
  QVariantList m_filtered;
  QString m_moveSummary;
  QString m_resizeSummary;
  QString m_zoomSummary;
  QString m_message;
  bool m_busy = false;
  bool m_launchingMenu = false;
  bool m_canLaunchMenu = false;
};
