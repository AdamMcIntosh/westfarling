#pragma once
#include "desktopsettings.h"
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

class DesktopPreservation {
public:
    struct Paths {
        QString store;
        QString stateStore;
        QString config;
        QString units;
        QString omarchyState;
        QString userApps;
        QStringList appRoots;
        QStringList binPaths;
        QString pacmanLocalDir;
        QString pacmanLogPath;
        QString pacmanLockPath;
        QString omarchyLockPath;
        QString procRoot;
        QString rootPrefix;
        QString executable;
    };

    struct WaitOptions {
        int maxWaitMs = 45 * 60 * 1000;
        int pollIntervalMs = 500;
        int quietWindowMs = 3000;
    };

    struct ReconcileOptions {
        bool wait = false;
        bool dryRun = false;
        bool force = false;
        bool interactiveInstall = false;
        bool notify = false;
        QString trigger = "manual";
        WaitOptions waitOptions;
    };

    struct Catalog {
        bool pacmanAvailable = false;
        QHash<QString, QString> syncRepositories;
        QSet<QString> installedPackages;
        QHash<QString, QString> desktopOwners;
    };

    using Reply = DesktopSettings::Reply;
    using Runner = DesktopSettings::Runner;

    static Paths defaultPaths();
    static Paths fromSettingsPaths(const DesktopSettings::Paths &settingsPaths);

    static QStringList supportedRoles();
    static QString mimeForRole(const QString &role);
    static QString roleLabel(const QString &role);
    static bool validPackageName(const QString &name);
    static bool validDesktopId(const QString &id);

    static QJsonObject defaultPolicy();
    static QString validatePolicy(const QJsonObject &policy);
    static QJsonObject readPolicy(const Paths &paths, QString &error);
    static bool writePolicy(const Paths &paths, const QJsonObject &policy, QString &error);

    static QJsonObject defaultState();
    static QJsonObject readState(const Paths &paths, QString &error);
    static bool writeState(const Paths &paths, const QJsonObject &state, QString &error);

    static Catalog queryCatalog(const Paths &paths, const Runner &runner);
    static QJsonObject resolvePackageForApp(const Paths &paths, const Catalog &catalog, const Runner &runner,
                                            const QString &desktopId, const QString &knownPackage,
                                            const QString &executable);
    static QString findExecutable(const Paths &paths, const QString &executable);
    static bool isAppAvailable(const Paths &paths, const Catalog &catalog, const QJsonObject &entry);

    static QString systemCursor(const Paths &paths);
    static void refreshOwnedPaths(const Paths &paths, const Runner &runner, const QJsonObject &policy,
                                  const Catalog &catalog, QJsonObject &state);

    static QByteArray hookScript(const QString &executable, const QString &trigger);
    static QByteArray pathUnit(const Paths &paths);
    static QByteArray serviceUnit(const QString &executable);
    static QString syncTriggers(const Paths &paths, const Runner &runner, bool enabled);

    static bool isUpdateInProgress(const Paths &paths, QString *reason = nullptr);
    static bool waitForUpdateCompletion(const Paths &paths, const WaitOptions &options, QString *reason = nullptr);

    static bool enqueuePending(const Paths &paths, const QString &trigger, QString &error);
    static QJsonObject checkDriftSummary(const Paths &paths, const Runner &runner);
    static QJsonObject reconcile(const Paths &paths, const Runner &runner, const ReconcileOptions &options);
    static int runInteractiveInstall(const Paths &paths, const Runner &runner);
    static int runInteractiveConflictReplace(const Paths &paths, const Runner &runner,
                                             const QString &protectedPkg, const QString &conflictingPkg);
    static int runNotificationPrompt(const Paths &paths, const Runner &runner);

    static QStringList reviewDiff(const QJsonObject &before, const QJsonObject &after);
    static QByteArray restoreFilesShortcutConfig(const QByteArray &original, QString &error);
};
