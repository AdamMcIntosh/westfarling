#pragma once
#include "workspaceprofiles.h"
#include <QObject>
#include <QVariantList>
#include <QVariantMap>
#include <functional>

class WindowLayouts : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantMap layout READ layout NOTIFY changed)
  Q_PROPERTY(QVariantList profiles READ profiles NOTIFY changed)
  Q_PROPERTY(QVariantList windows READ windows NOTIFY changed)
  Q_PROPERTY(QVariantList monitors READ monitors NOTIFY changed)
  Q_PROPERTY(QString message READ message NOTIFY changed)
  Q_PROPERTY(QString review READ review NOTIFY changed)
  Q_PROPERTY(bool busy READ busy NOTIFY changed)
  Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
  Q_PROPERTY(bool canUndoEdit READ canUndoEdit NOTIFY changed)
  Q_PROPERTY(bool canRestore READ canRestore NOTIFY changed)
public:
  struct Paths {
    QString store, session;
  };
  using Runner = WorkspaceProfiles::Runner;
  explicit WindowLayouts(QObject *parent = nullptr);
  WindowLayouts(Paths paths, Runner runner, QObject *parent = nullptr);
  QVariantMap layout() const { return m_layout; }
  QVariantList profiles() const { return m_profiles; }
  QVariantList windows() const { return m_windows; }
  QVariantList monitors() const { return m_monitors; }
  QString message() const { return m_message; }
  QString review() const { return m_review; }
  bool busy() const { return m_busy; }
  bool dirty() const { return m_layout != m_saved; }
  bool canUndoEdit() const { return !m_history.isEmpty(); }
  bool canRestore() const { return m_canRestore; }
  Q_INVOKABLE void refresh();
  Q_INVOKABLE void preset(int columns, int rows);
  Q_INVOKABLE void setName(const QString &name);
  Q_INVOKABLE void setGap(int gap);
  Q_INVOKABLE void setZoneName(int index, const QString &name);
  Q_INVOKABLE void setZoneRect(int index, int x, int y, int width, int height);
  Q_INVOKABLE void addZone();
  Q_INVOKABLE void removeZone(int index);
  Q_INVOKABLE void undoEdit();
  Q_INVOKABLE void save();
  Q_INVOKABLE void load(const QString &file);
  Q_INVOKABLE void preview(const QString &window, const QString &monitor,
                           int zone);
  Q_INVOKABLE void previewRestore();
  Q_INVOKABLE void apply();
  Q_INVOKABLE void cancel();
  static QVariantMap inspect(const Runner &,
                             const std::shared_ptr<std::atomic_bool> &);
  static bool verify(const QVariantMap &window, const QVariantMap &target,
                     const QRect &rect, bool tiled, int workspace);
signals:
  void changed();
  void reviewReady();

private:
  void edit(const QVariantMap &layout);
  void listProfiles();
  void work(
      std::function<QVariantMap(const std::shared_ptr<std::atomic_bool> &)> job,
      std::function<void(const QVariantMap &)> finish);
  Paths m_paths;
  Runner m_runner;
  QVariantMap m_layout, m_saved, m_plan;
  QVariantList m_profiles, m_windows, m_monitors;
  QList<QVariantMap> m_history;
  QString m_message, m_review;
  bool m_busy = false, m_canRestore = false;
  std::shared_ptr<std::atomic_bool> m_cancel;
};
