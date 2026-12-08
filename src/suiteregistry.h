#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <functional>

struct SuiteEnvironment {
  std::function<QString(const QString &)> findExecutable;
  std::function<bool(const QString &)> pathExists;
  std::function<QString(const QString &)> envVar;
  std::function<QStringList()> ocrLanguages;
  bool sessionBusConnected = false;
  bool desktopPortalAvailable = false;

  static SuiteEnvironment live();
};

struct SuiteToolInfo {
  QString id;
  QString animal;
  QString categoryId;
  QString desktopId;
  QString cliFlag;
  QStringList headlessCommands;
  QStringList requiredExecutables;
  QStringList optionalExecutables;
  bool needsWayland = false;
  bool needsHyprland = false;
  bool needsSessionBus = false;
  bool needsPortal = false;
  bool needsPipeWire = false;
  bool needsOcrData = false;
  bool needsSystemdUser = false;
};

class SuiteRegistry : public QObject {
  Q_OBJECT
public:
  explicit SuiteRegistry(QObject *parent = nullptr);
  static QList<SuiteToolInfo> definitions();
  static QString categoryTitle(const QString &categoryId);
  static QString toolTitle(const QString &id);
  static QString toolSummary(const QString &id);
  static QJsonObject evaluateSession(const SuiteEnvironment &env);
  static QJsonArray catalog(const SuiteEnvironment &env);
  static QJsonObject report(const SuiteEnvironment &env);
};
