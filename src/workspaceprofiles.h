#pragma once
#include <QLocalSocket>
#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <atomic>
#include <functional>
#include <memory>

class WorkspaceProfiles : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantList catalog READ catalog NOTIFY changed)
  Q_PROPERTY(QStringList windowClasses READ windowClasses NOTIFY changed)
  Q_PROPERTY(QVariantList targets READ targets NOTIFY changed)
  Q_PROPERTY(QVariantList entries READ entries NOTIFY changed)
  Q_PROPERTY(QVariantList profiles READ profiles NOTIFY changed)
  Q_PROPERTY(QString name READ name NOTIFY changed)
  Q_PROPERTY(QString message READ message NOTIFY changed)
  Q_PROPERTY(QString review READ review NOTIFY changed)
  Q_PROPERTY(QString reviewKind READ reviewKind NOTIFY changed)
  Q_PROPERTY(bool busy READ busy NOTIFY changed)
  Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
  Q_PROPERTY(bool pending READ pending NOTIFY changed)
public:
  struct Paths {
    QString store, userApps, mapping, events;
    QStringList appRoots;
  };
  struct Reply {
    bool ok;
    QByteArray output;
    QByteArray diagnostics = {};
  };
  using Runner =
      std::function<Reply(const QString &, const QStringList &,
                          const std::shared_ptr<std::atomic_bool> &)>;
  explicit WorkspaceProfiles(QObject *parent = nullptr);
  WorkspaceProfiles(Paths paths, Runner runner, QObject *parent = nullptr);
  QStringList windowClasses() const { return m_classes; }
  QVariantList catalog() const { return m_catalog; }
  QVariantList targets() const { return m_targets; }
  QVariantList entries() const { return m_entries; }
  QVariantList profiles() const { return m_profiles; }
  QString name() const { return m_name; }
  QString message() const { return m_message; }
  QString review() const { return m_review; }
  QString reviewKind() const { return m_kind; }
  bool busy() const { return m_busy; }
  bool dirty() const;
  bool pending() const { return !m_pending.isEmpty(); }
  Q_INVOKABLE void refresh();
  Q_INVOKABLE void setName(const QString &name);
  Q_INVOKABLE void addEntry(const QString &desktop);
  Q_INVOKABLE void setEntry(int index, const QString &field,
                            const QString &value);
  Q_INVOKABLE void removeEntry(int index);
  Q_INVOKABLE void newProfile();
  Q_INVOKABLE void save();
  Q_INVOKABLE void load(const QString &file);
  Q_INVOKABLE void previewLaunch();
  Q_INVOKABLE void previewPlacement();
  Q_INVOKABLE void confirm();
  Q_INVOKABLE void cancel();
  Q_INVOKABLE void finishSession();
  static Paths paths();
  static Reply run(const QString &, const QStringList &,
                   const std::shared_ptr<std::atomic_bool> &);
  static QVariantMap inspect(const Paths &, const Runner &,
                             const std::shared_ptr<std::atomic_bool> &);
  static QString placementCode(const QVariantMap &window,
                               const QVariantMap &target);
signals:
  void changed();
  void reviewReady();

private:
  using Job =
      std::function<QVariantMap(const std::shared_ptr<std::atomic_bool> &)>;
  void work(Job job, std::function<void(const QVariantMap &)> finish);
  void clearPlan();
  void listProfiles();
  QVariantMap profile() const;
  Paths m_paths;
  Runner m_runner;
  QVariantList m_catalog, m_targets, m_entries, m_profiles, m_pending, m_plan;
  QVariantMap m_saved;
  QStringList m_classes;
  QString m_name, m_message, m_review, m_kind;
  bool m_busy = false;
  std::shared_ptr<std::atomic_bool> m_cancel;
  QLocalSocket m_events;
};
