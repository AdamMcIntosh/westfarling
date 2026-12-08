#pragma once
#include "workspaceprofiles.h"
#include <QEventLoopLocker>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QPoint>
#include <QRect>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>
#include <atomic>
#include <memory>

class MouseUtilities : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool busy READ busy NOTIFY changed)
  Q_PROPERTY(bool hyprlandReady READ hyprlandReady NOTIFY changed)
  Q_PROPERTY(bool trial READ trial NOTIFY changed)
  Q_PROPERTY(bool locating READ locating NOTIFY changed)
  Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
  Q_PROPERTY(bool canRestore READ canRestore NOTIFY changed)
  Q_PROPERTY(QVariantMap settings READ settings NOTIFY changed)
  Q_PROPERTY(QVariantList monitors READ monitors NOTIFY changed)
  Q_PROPERTY(QVariantMap desktopBounds READ desktopBounds NOTIFY changed)
  Q_PROPERTY(int cursorX READ cursorX NOTIFY changed)
  Q_PROPERTY(int cursorY READ cursorY NOTIFY changed)
  Q_PROPERTY(QString cursorMonitor READ cursorMonitor NOTIFY changed)
  Q_PROPERTY(QVariantList capabilities READ capabilities NOTIFY capabilitiesChanged)
  Q_PROPERTY(QString message READ message NOTIFY changed)
public:
  struct Paths {
    QString storeDir;
    QString inputLua;
  };
  using Runner = WorkspaceProfiles::Runner;

  explicit MouseUtilities(QObject *parent = nullptr);
  MouseUtilities(Paths paths, Runner runner, QObject *parent = nullptr);
  ~MouseUtilities() override;

  static QString validateSettings(const QVariantMap &settings);
  static QString luaConfig(const QVariantMap &settings);
  static QByteArray mergeInputLua(const QByteArray &original,
                                  const QVariantMap &settings, QString &error);
  static QVariantList parseMonitors(const QByteArray &jsonBytes,
                                    QRect *boundsOut = nullptr);
  static bool parseCursorPos(const QByteArray &jsonBytes, QPoint *posOut);
  static QPoint clampToNearestMonitor(const QVariantList &monitors, int x,
                                      int y, QString *monitorOut = nullptr);
  static QPoint computeEdgeWrap(const QVariantList &monitors,
                                const QPoint &current,
                                const QString &direction);
  static QVariantMap inspectCursorSettings(
      const Runner &runner, const std::shared_ptr<std::atomic_bool> &cancel);
  static QVariantList capabilityMatrix();
  static QJsonObject statusSnapshot(const Runner &runner);
  static QJsonObject jumpCommand(const Runner &runner, const QString &monitor,
                                 const QString &edge, bool hasCoords, int x,
                                 int y);

  bool busy() const { return m_busy; }
  bool hyprlandReady() const { return m_hyprlandReady; }
  bool trial() const { return m_trial; }
  bool locating() const { return m_locating; }
  bool dirty() const { return m_hyprlandReady && m_settings != m_baseline; }
  bool canRestore() const { return m_canRestore; }
  QVariantMap settings() const { return m_settings; }
  QVariantList monitors() const { return m_monitors; }
  QVariantMap desktopBounds() const;
  int cursorX() const { return m_cursor.x(); }
  int cursorY() const { return m_cursor.y(); }
  QString cursorMonitor() const { return m_cursorMonitor; }
  QVariantList capabilities() const { return capabilityMatrix(); }
  QString message() const { return m_message; }

  Q_INVOKABLE void refresh();
  Q_INVOKABLE void setSetting(const QString &key, const QVariant &value);
  Q_INVOKABLE void startTrial();
  Q_INVOKABLE void keepSettings();
  Q_INVOKABLE void revertTrial();
  Q_INVOKABLE void restorePrevious();
  Q_INVOKABLE void jumpTo(double x, double y);
  Q_INVOKABLE void jumpToMonitor(const QString &name);
  Q_INVOKABLE void wrapEdge(const QString &direction);
  Q_INVOKABLE void locatePointer();
  Q_INVOKABLE void resetZoom();
  void retranslate() { emit capabilitiesChanged(); }

signals:
  void changed();
  void capabilitiesChanged();

private:
  void runAsync(
      std::function<QVariantMap(const std::shared_ptr<std::atomic_bool> &)> job,
      std::function<void(const QVariantMap &)> done);
  void updateCanRestore();

  Paths m_paths;
  Runner m_runner;
  QVariantMap m_settings;
  QVariantMap m_baseline;
  QVariantList m_monitors;
  QRect m_bounds;
  QPoint m_cursor{0, 0};
  QString m_cursorMonitor;
  QString m_message;
  bool m_busy = false;
  bool m_hyprlandReady = false;
  bool m_trial = false;
  bool m_locating = false;
  bool m_canRestore = false;
  double m_savedZoom = 1.0;
  QTimer m_trialTimer;
  QTimer m_locateTimer;
  std::shared_ptr<QEventLoopLocker> m_trialLocker;
  std::shared_ptr<QEventLoopLocker> m_locateLocker;
};
