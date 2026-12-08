#pragma once
#include <QJsonObject>
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <QTimer>
#include <QVariantList>
#include <functional>

class CrossComputerInput : public QObject {
  Q_OBJECT
  Q_PROPERTY(QVariantList peers READ peers NOTIFY changed)
  Q_PROPERTY(int listenPort READ listenPort WRITE setListenPort NOTIFY changed)
  Q_PROPERTY(int releasePreset READ releasePreset WRITE setReleasePreset NOTIFY changed)
  Q_PROPERTY(bool allowUnverifiedPairing READ allowUnverifiedPairing WRITE setAllowUnverifiedPairing NOTIFY changed)
  Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
  Q_PROPERTY(bool running READ running NOTIFY sessionChanged)
  Q_PROPERTY(bool starting READ starting NOTIFY sessionChanged)
  Q_PROPERTY(bool providerAvailable READ providerAvailable NOTIFY environmentChanged)
  Q_PROPERTY(QString providerPath READ providerPath NOTIFY environmentChanged)
  Q_PROPERTY(QStringList alternateProviders READ alternateProviders NOTIFY environmentChanged)
  Q_PROPERTY(bool waylandReady READ waylandReady NOTIFY environmentChanged)
  Q_PROPERTY(bool hyprlandReady READ hyprlandReady NOTIFY environmentChanged)
  Q_PROPERTY(bool inputCapturePortal READ inputCapturePortal NOTIFY environmentChanged)
  Q_PROPERTY(QVariantList diagnostics READ diagnostics NOTIFY environmentChanged)
  Q_PROPERTY(QString review READ review NOTIFY reviewChanged)
  Q_PROPERTY(QString tomlPreview READ tomlPreview NOTIFY changed)
  Q_PROPERTY(QString logText READ logText NOTIFY logChanged)
  Q_PROPERTY(QStringList discoveredFingerprints READ discoveredFingerprints NOTIFY logChanged)
  Q_PROPERTY(QString message READ message NOTIFY messageChanged)

public:
  using ExecutableFinder = std::function<QString(const QString &)>;
  using PathChecker = std::function<bool(const QString &)>;
  using EnvReader = std::function<QString(const QString &)>;

  static constexpr int MaxPeers = 4;
  static constexpr int MaxConfigBytes = 65536;
  static constexpr int MaxLogLines = 120;

  explicit CrossComputerInput(QObject *parent = nullptr,
                              const QString &configPath = {},
                              const QString &runtimeTomlPath = {},
                              ExecutableFinder finder = {},
                              PathChecker pathChecker = {},
                              EnvReader envReader = {});
  ~CrossComputerInput() override;

  static QString defaultConfigPath();
  static QString defaultRuntimeTomlPath();
  static QString normalizeFingerprint(const QString &input, bool *ok = nullptr);
  static bool validHostOrIp(const QString &value);
  static QString releaseChordForPreset(int preset);

  QVariantList peers() const { return m_peers; }
  int listenPort() const { return m_listenPort; }
  void setListenPort(int port);
  int releasePreset() const { return m_releasePreset; }
  void setReleasePreset(int preset);
  bool allowUnverifiedPairing() const { return m_allowUnverifiedPairing; }
  void setAllowUnverifiedPairing(bool allow);

  bool dirty() const { return m_dirty; }
  bool running() const { return m_running; }
  bool starting() const { return m_starting; }

  bool providerAvailable() const { return !m_providerPath.isEmpty(); }
  QString providerPath() const { return m_providerPath; }
  QStringList alternateProviders() const { return m_alternateProviders; }
  bool waylandReady() const { return m_waylandReady; }
  bool hyprlandReady() const { return m_hyprlandReady; }
  bool inputCapturePortal() const { return m_inputCapturePortal; }
  QVariantList diagnostics() const { return m_diagnostics; }

  QString review() const { return m_review; }
  QString tomlPreview() const;
  QString logText() const { return m_logLines.join('\n'); }
  QStringList discoveredFingerprints() const { return m_discoveredFingerprints; }
  QString message() const { return m_message; }

  bool validateConfiguration(bool requireActivePeer, QString *errorOut,
                             QString *tomlOut = nullptr) const;
  QJsonObject headlessReport() const;

  Q_INVOKABLE void refreshEnvironment();
  Q_INVOKABLE void retranslate();
  Q_INVOKABLE void reload();
  Q_INVOKABLE bool save();
  Q_INVOKABLE void addPeer();
  Q_INVOKABLE void removePeer(int index);
  Q_INVOKABLE void setPeerField(int index, const QString &field,
                                const QVariant &value);
  Q_INVOKABLE void pinFingerprint(int index, const QString &fingerprint);
  Q_INVOKABLE void clearLogs();
  Q_INVOKABLE bool previewStart();
  Q_INVOKABLE bool startSession();
  Q_INVOKABLE void stopSession();
  Q_INVOKABLE bool reconnectSession();

signals:
  void changed();
  void sessionChanged();
  void environmentChanged();
  void reviewChanged();
  void logChanged();
  void messageChanged();

private:
  void setMessage(const QString &msg);
  void appendOutput(const QByteArray &raw);
  void buildDiagnostics();
  QString nextAvailablePosition() const;

  QString m_configPath;
  QString m_runtimeTomlPath;
  ExecutableFinder m_findExecutable;
  PathChecker m_pathExists;
  EnvReader m_envVar;

  QVariantList m_peers;
  int m_listenPort = 4242;
  int m_releasePreset = 0;
  bool m_allowUnverifiedPairing = false;
  bool m_dirty = false;

  QString m_providerPath;
  QStringList m_alternateProviders;
  bool m_waylandReady = false;
  bool m_hyprlandReady = false;
  bool m_inputCapturePortal = false;
  QVariantList m_diagnostics;

  QProcess m_process;
  QTimer m_stopTimer;
  bool m_running = false;
  bool m_starting = false;
  bool m_stoppingIntentionally = false;
  bool m_reconnectPending = false;

  QString m_review;
  QStringList m_logLines;
  QStringList m_discoveredFingerprints;
  QString m_message;
};
