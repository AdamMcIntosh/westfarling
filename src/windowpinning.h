#pragma once
#include "windowlayouts.h"

class WindowPinning : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantList windows READ windows NOTIFY changed)
  Q_PROPERTY(QString message READ message NOTIFY changed)
  Q_PROPERTY(QString review READ review NOTIFY changed)
  Q_PROPERTY(bool busy READ busy NOTIFY changed)
  Q_PROPERTY(bool canRestore READ canRestore NOTIFY changed)
public:
  using Paths = WindowLayouts::Paths;
  using Runner = WorkspaceProfiles::Runner;
  explicit WindowPinning(QObject *parent = nullptr);
  WindowPinning(Paths paths, Runner runner, QObject *parent = nullptr);
  QVariantList windows() const { return m_windows; }
  QString message() const { return m_message; }
  QString review() const { return m_review; }
  bool busy() const { return m_busy; }
  bool canRestore() const { return m_canRestore; }
  Q_INVOKABLE void refresh();
  Q_INVOKABLE void preview(const QString &address, bool pin);
  Q_INVOKABLE void previewRestore();
  Q_INVOKABLE void apply();
  Q_INVOKABLE void cancel();
  static bool eligible(QVariantMap window);
  static QString command(const QVariantMap &plan);
signals:
  void changed();
  void reviewReady();

private:
  void work(
      std::function<QVariantMap(const std::shared_ptr<std::atomic_bool> &)> job,
      std::function<void(const QVariantMap &)> finish);
  void acceptPlan(const QVariantMap &plan);
  void readRecovery();
  Paths m_paths;
  Runner m_runner;
  QVariantList m_windows;
  QVariantMap m_plan;
  QString m_message, m_review;
  bool m_busy = false, m_canRestore = false;
  std::shared_ptr<std::atomic_bool> m_cancel;
};
