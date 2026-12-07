#pragma once
#include "keyboardprofile.h"
#include <QEventLoopLocker>
#include <QLockFile>
#include <QTimer>
class KeyboardManager : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantMap settings READ settings NOTIFY changed)
  Q_PROPERTY(QVariantList profiles READ profiles NOTIFY changed)
  Q_PROPERTY(QString message READ message NOTIFY changed)
  Q_PROPERTY(QString review READ review NOTIFY changed)
  Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
  Q_PROPERTY(bool busy READ busy NOTIFY changed)
  Q_PROPERTY(bool trial READ trial NOTIFY changed)
  Q_PROPERTY(bool canRestore READ canRestore NOTIFY changed)
public:
  struct Paths {
    QString store, input;
  };
  using Runner = WorkspaceProfiles::Runner;
  explicit KeyboardManager(QObject *parent = nullptr);
  KeyboardManager(Paths paths, Runner runner, QObject *parent = nullptr);
  QVariantMap settings() const { return m_settings; }
  QVariantList profiles() const { return m_profiles; }
  QString message() const { return m_message; }
  QString review() const { return m_review; }
  bool dirty() const { return m_settings != m_baseline; }
  bool busy() const { return m_busy; }
  bool trial() const { return m_trial; }
  bool canRestore() const { return m_canRestore; }
  Q_INVOKABLE void refresh();
  Q_INVOKABLE void set(const QString &key, const QVariant &value);
  Q_INVOKABLE void capsMode(int mode);
  Q_INVOKABLE void save(const QString &name);
  Q_INVOKABLE void load(const QString &file);
  Q_INVOKABLE void preview();
  Q_INVOKABLE void previewRestore();
  Q_INVOKABLE void test();
  Q_INVOKABLE void keep();
  Q_INVOKABLE void revert();
signals:
  void changed();
  void reviewReady();

private:
  void listProfiles();
  void prepare(bool restore);
  void work(
      std::function<QVariantMap(const std::shared_ptr<std::atomic_bool> &)> job,
      std::function<void(const QVariantMap &)> finish);
  Paths m_paths;
  Runner m_runner;
  QVariantMap m_settings, m_baseline, m_plan;
  QVariantList m_profiles;
  QString m_message, m_review;
  bool m_busy = false, m_trial = false, m_canRestore = false;
  QTimer m_timer;
  std::shared_ptr<QEventLoopLocker> m_trialLocker;
  std::shared_ptr<QLockFile> m_trialLock;
};
