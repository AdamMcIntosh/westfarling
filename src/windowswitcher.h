#pragma once
#include "workspaceprofiles.h"
#include <QTimer>

class WindowSwitcher : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantList windows READ windows NOTIFY changed)
  Q_PROPERTY(QStringList applications READ applications NOTIFY changed)
  Q_PROPERTY(QString application READ application NOTIFY changed)
  Q_PROPERTY(QString message READ message NOTIFY changed)
  Q_PROPERTY(bool busy READ busy NOTIFY changed)
public:
  using Runner = WorkspaceProfiles::Runner;
  explicit WindowSwitcher(QObject *parent = nullptr);
  WindowSwitcher(Runner runner, QString events, QObject *parent = nullptr);
  QVariantList windows() const { return m_windows; }
  QStringList applications() const { return m_applications; }
  QString application() const { return m_application; }
  QString message() const { return m_message; }
  bool busy() const { return m_busy; }
  void beginSession() {
    m_origin.clear();
    m_application.clear();
  }
  Q_INVOKABLE void refresh();
  Q_INVOKABLE void setApplication(const QString &value);
  Q_INVOKABLE void setScope(int scope);
  Q_INVOKABLE void focus(const QString &address);
  Q_INVOKABLE void cancel();
  static bool eligible(const QVariantMap &window);
  static QVariantMap inspect(const Runner &,
                             const std::shared_ptr<std::atomic_bool> &);
  static QVariantList candidates(const QVariantList &, const QString &,
                                 const QVariantMap &, int);
  static QVariantMap activate(const Runner &, const QVariantMap &,
                              const std::shared_ptr<std::atomic_bool> &);
  static QVariantMap cycle(const Runner &, int direction, int scope);
signals:
  void changed();
  void focused();

private:
  void work(
      std::function<QVariantMap(const std::shared_ptr<std::atomic_bool> &)> job,
      std::function<void(const QVariantMap &)> finish);
  void filter();
  Runner m_runner;
  QString m_eventPath, m_application, m_message;
  QVariantList m_clients, m_windows;
  QVariantMap m_origin;
  QStringList m_applications;
  int m_scope = 0;
  bool m_busy = false, m_refreshPending = false;
  std::shared_ptr<std::atomic_bool> m_cancel;
  QLocalSocket m_events;
  QTimer m_debounce;
};
