#include "desktoppreservation.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLockFile>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QStandardPaths>
#include <QTextStream>
#include <QThread>
#include <QUuid>
#include <errno.h>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

namespace {
const QByteArray hookMarker("# Managed by Westfarthing Bowerbird\n");
const QByteArray blockStart("-- BEGIN WESTFARTHING BOWERBIRD\n");
const QByteArray blockEnd("-- END WESTFARTHING BOWERBIRD\n");
const QByteArray shortcutComment("-- Bowerbird files shortcut\n");
const QByteArray shortcutBind("o.rebind(\"SUPER + SHIFT + F\", \"File manager\", \"xdg-open ~\")\n");

bool hasControlChars(const QString &s) {
    static const QRegularExpression re("[\\x00-\\x1f\\x7f]");
    return re.match(s).hasMatch();
}

bool validRepoName(const QString &s) {
    static const QRegularExpression re("^[a-z0-9][a-z0-9._+-]{0,63}\\z");
    return re.match(s).hasMatch();
}

bool validExecName(const QString &s) {
    static const QRegularExpression re("^[A-Za-z0-9_.+-]{1,200}\\z");
    return re.match(s).hasMatch();
}

bool validAppIdentifier(const QString &s) {
    static const QRegularExpression re("^[A-Za-z0-9_.-]{1,240}\\z");
    return re.match(s).hasMatch();
}

QByteArray readBounded(const QString &path, QString &error, qint64 limit = 256 * 1024) {
    if (QFileInfo(path).isSymLink()) {
        error = QObject::tr("Refusing to read a symlinked configuration file: %1.").arg(path);
        return {};
    }
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        error = QObject::tr("Could not read %1.").arg(path);
        return {};
    }
    const auto data = f.read(limit + 1);
    if (data.size() > limit) {
        error = QObject::tr("File is too large: %1.").arg(path);
        return {};
    }
    return data;
}

bool writeBounded(const QString &path, const QByteArray &bytes, QString &error,
                  QFileDevice::Permissions perms = QFileDevice::ReadOwner | QFileDevice::WriteOwner) {
    if (QFileInfo(path).isSymLink() || !QDir().mkpath(QFileInfo(path).absolutePath())) {
        error = QObject::tr("Cannot write this path: %1.").arg(path);
        return false;
    }
    QSaveFile f(path);
    f.setDirectWriteFallback(false);
    if (!f.open(QIODevice::WriteOnly) || !f.setPermissions(perms) || f.write(bytes) != bytes.size() || !f.commit()) {
        error = QObject::tr("Could not save %1.").arg(path);
        return false;
    }
    return true;
}

QString shellDoubleQuoteEscape(QString s) {
    s.replace('\\', "\\\\");
    s.replace('"', "\\\"");
    s.replace('$', "\\$");
    s.replace('`', "\\`");
    return s;
}

QString systemdEscapeExec(QString s) {
    s.replace('\\', "\\\\");
    s.replace('"', "\\\"");
    s.replace('%', "%%");
    s.replace('$', "$$");
    return s;
}

QString stripVersionConstraint(const QString &token) {
    static const QRegularExpression op("[<>=]");
    const auto idx = token.indexOf(op);
    return (idx > 0 ? token.left(idx) : token).trimmed();
}

struct PacmanSiInfo {
    bool found = false;
    QString repository;
    QString name;
    QStringList conflicts;
    QStringList replaces;
    QStringList provides;
};

PacmanSiInfo parsePacmanSi(const QByteArray &raw) {
    PacmanSiInfo info;
    auto splitList = [](const QString &value) {
        QStringList items;
        if (value == "None" || value.isEmpty()) return items;
        for (const auto &part : value.split(QRegularExpression("\\s+"), Qt::SkipEmptyParts)) {
            const auto name = stripVersionConstraint(part);
            if (!name.isEmpty() && name != "None") items.append(name);
        }
        items.removeDuplicates();
        return items;
    };
    for (const auto &line : QString::fromUtf8(raw).split('\n')) {
        const auto colon = line.indexOf(':');
        if (colon <= 0 || line.startsWith(' ')) continue;
        const auto key = line.left(colon).trimmed();
        const auto val = line.mid(colon + 1).trimmed();
        if (key == "Repository" && info.repository.isEmpty()) info.repository = val;
        else if (key == "Name" && info.name.isEmpty()) { info.name = val; info.found = !val.isEmpty(); }
        else if (key == "Conflicts With") info.conflicts.append(splitList(val));
        else if (key == "Replaces") info.replaces.append(splitList(val));
        else if (key == "Provides") info.provides.append(splitList(val));
    }
    return info;
}

QStringList knownSingletonPaths(const QString &pkgName) {
    // Known undeclared file collisions across Omarchy app migrations where neither
    // package declares Conflicts With in pacman sync metadata.
    if (pkgName == "nautilus")
        return {"/usr/share/dbus-1/services/org.freedesktop.FileManager1.service",
                "/usr/bin/nautilus",
                "/usr/share/applications/org.gnome.Nautilus.desktop"};
    if (pkgName == "folio")
        return {"/usr/share/dbus-1/services/org.freedesktop.FileManager1.service",
                "/usr/bin/folio",
                "/usr/share/applications/folio.desktop"};
    return {};
}

bool isCriticalTrackedPath(const QString &path) {
    if (path.endsWith('/') || path.isEmpty()) return false;
    return path.startsWith("/usr/bin/")
        || path.startsWith("/usr/share/dbus-1/services/")
        || path.startsWith("/usr/share/applications/")
        || path.startsWith("/etc/");
}

QString mappedHostPath(const DesktopPreservation::Paths &paths, const QString &systemPath) {
    if (paths.rootPrefix.isEmpty()) return systemPath;
    if (systemPath.startsWith(paths.rootPrefix)) return systemPath;
    return paths.rootPrefix + (systemPath.startsWith('/') ? systemPath : "/" + systemPath);
}

QString unmappedSystemPath(const DesktopPreservation::Paths &paths, const QString &hostPath) {
    if (!paths.rootPrefix.isEmpty() && hostPath.startsWith(paths.rootPrefix + "/"))
        return hostPath.mid(paths.rootPrefix.size());
    return hostPath;
}

QHash<QString, QString> parsePacmanOwners(const DesktopPreservation::Paths &paths, const QByteArray &output) {
    QHash<QString, QString> owners;
    static const QRegularExpression re("^(.+) is owned by ([a-z0-9@._+][a-z0-9@._+-]*) [^ ]+\\s*$");
    for (const auto &line : QString::fromUtf8(output).split('\n', Qt::SkipEmptyParts)) {
        const auto m = re.match(line.trimmed());
        if (m.hasMatch()) {
            owners.insert(m.captured(1).trimmed(), m.captured(2));
            owners.insert(unmappedSystemPath(paths, m.captured(1).trimmed()), m.captured(2));
        }
    }
    return owners;
}

bool desktopEntryUsable(const DesktopPreservation::Paths &paths, const QString &desktopId) {
    if (!DesktopPreservation::validDesktopId(desktopId)) return false;
    QStringList roots = paths.appRoots;
    if (!paths.userApps.isEmpty() && !roots.contains(paths.userApps)) roots.prepend(paths.userApps);
    for (const auto &root : roots) {
        const auto file = root + "/" + desktopId;
        if (!QFileInfo::exists(file)) continue;
        QSettings entry(file, QSettings::IniFormat);
        entry.beginGroup("Desktop Entry");
        if (entry.value("Hidden", false).toBool()) return false;
        return entry.value("Type").toString() == "Application";
    }
    return false;
}

} // namespace

DesktopPreservation::Paths DesktopPreservation::defaultPaths() {
    return fromSettingsPaths(DesktopSettings::defaultPaths());
}

DesktopPreservation::Paths DesktopPreservation::fromSettingsPaths(const DesktopSettings::Paths &s) {
    const auto defaults = DesktopSettings::defaultPaths();
    const bool isDefault = (s.store == defaults.store && s.config == defaults.config);
    Paths p;
    p.store = s.store;
    p.config = s.config;
    p.units = s.config + "/systemd/user";
    p.omarchyState = s.state;
    p.userApps = s.apps.isEmpty() ? s.store + "/applications" : s.apps;
    p.appRoots = s.appRoots;
    p.executable = QCoreApplication::applicationFilePath();

    if (isDefault) {
        auto stateBase = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation);
        if (stateBase.isEmpty()) stateBase = QDir::homePath() + "/.local/state";
        p.stateStore = stateBase + "/westfarthing/bowerbird";
        p.pacmanLocalDir = "/var/lib/pacman/local";
        p.pacmanLogPath = "/var/log/pacman.log";
        p.pacmanLockPath = "/var/lib/pacman/db.lck";
        const auto runtimeDir = qEnvironmentVariable("XDG_RUNTIME_DIR", QString("/tmp/omarchy-%1").arg(::geteuid()));
        p.omarchyLockPath = runtimeDir + "/omarchy-update.lock";
        p.procRoot = "/proc";
    } else {
        const auto sandboxRoot = QFileInfo(s.state).absolutePath();
        p.stateStore = sandboxRoot + "/preservation-state";
        p.pacmanLocalDir = s.state + "/pacman/local";
        p.pacmanLogPath = s.state + "/pacman/pacman.log";
        p.pacmanLockPath = s.state + "/pacman/db.lck";
        p.omarchyLockPath = s.state + "/omarchy-update.lock";
        p.procRoot = s.state + "/proc";
        p.rootPrefix = sandboxRoot + "/sysroot";
        p.binPaths = {sandboxRoot + "/bin"};
    }
    return p;
}

QStringList DesktopPreservation::supportedRoles() {
    return {"fileManager", "pdf", "video", "image", "browser", "terminal", "editor"};
}

QString DesktopPreservation::mimeForRole(const QString &role) {
    return QMap<QString, QString>{
        {"fileManager", "inode/directory"},
        {"pdf", "application/pdf"},
        {"video", "video/mp4"},
        {"image", "image/png"}
    }.value(role);
}

QString DesktopPreservation::roleLabel(const QString &role) {
    const QMap<QString, QString> names{
        {"fileManager", QObject::tr("Folder explorer")},
        {"browser", QObject::tr("Web browser")},
        {"terminal", QObject::tr("Terminal")},
        {"editor", QObject::tr("Editor")},
        {"pdf", QObject::tr("PDF documents")},
        {"video", QObject::tr("MP4 video")},
        {"image", QObject::tr("PNG images")}
    };
    return names.value(role, role);
}

bool DesktopPreservation::validPackageName(const QString &name) {
    static const QRegularExpression re("^[a-z0-9@._+][a-z0-9@._+-]{0,127}\\z");
    return re.match(name).hasMatch();
}

bool DesktopPreservation::validDesktopId(const QString &id) {
    static const QRegularExpression re("^[A-Za-z0-9_.-]{1,240}\\.desktop\\z");
    return re.match(id).hasMatch();
}

QJsonObject DesktopPreservation::defaultPolicy() {
    return {
        {"schema", 1},
        {"enabled", false},
        {"protectedDefaults", QJsonObject{}},
        {"protectedSettings", QJsonObject{{"filesShortcut", false}}},
        {"protectedPackages", QJsonArray{}}
    };
}

QString DesktopPreservation::validatePolicy(const QJsonObject &policy) {
    if (QJsonDocument(policy).toJson(QJsonDocument::Compact).size() > 256 * 1024)
        return QObject::tr("Preservation configuration is too large.");
    const QStringList allowedTop{"schema", "enabled", "protectedDefaults", "protectedSettings", "protectedPackages"};
    for (const auto &k : policy.keys())
        if (!allowedTop.contains(k)) return QObject::tr("Unknown preservation field: %1.").arg(k);
    for (const auto &k : allowedTop)
        if (!policy.contains(k)) return QObject::tr("Missing preservation field: %1.").arg(k);

    const auto schemaVal = policy["schema"];
    if (!schemaVal.isDouble() || schemaVal.isBool() || schemaVal.toInt(-1) != 1 || schemaVal.toDouble() != 1.0)
        return QObject::tr("Unsupported preservation configuration version.");
    if (!policy["enabled"].isBool())
        return QObject::tr("Invalid preservation toggle.");

    auto validatePkgObj = [](const QJsonValue &val, bool requireRepo) -> QString {
        if (!val.isObject()) return QObject::tr("Invalid protected package metadata.");
        const auto pkg = val.toObject();
        const QStringList keys{"name", "source", "repository"};
        for (const auto &k : pkg.keys())
            if (!keys.contains(k)) return QObject::tr("Unknown package field: %1.").arg(k);
        for (const auto &k : keys)
            if (!pkg.contains(k) || !pkg[k].isString()) return QObject::tr("Invalid protected package metadata.");
        const auto source = pkg["source"].toString();
        const auto name = pkg["name"].toString();
        const auto repo = pkg["repository"].toString();
        if (requireRepo && source != "repo")
            return QObject::tr("Only repository packages can be protected for automatic reinstallation.");
        if (!QStringList{"repo", "foreign", "unmanaged"}.contains(source))
            return QObject::tr("Unsupported package source: %1.").arg(source);
        if (source == "unmanaged") {
            if (!name.isEmpty() || !repo.isEmpty())
                return QObject::tr("Unmanaged applications cannot specify a package name.");
        } else {
            if (!validPackageName(name))
                return QObject::tr("Invalid package name: %1.").arg(name);
            if (!repo.isEmpty() && !validRepoName(repo))
                return QObject::tr("Invalid package repository: %1.").arg(repo);
            if (source == "foreign" && !repo.isEmpty())
                return QObject::tr("Foreign packages cannot specify a sync repository.");
        }
        return {};
    };

    if (!policy["protectedDefaults"].isObject())
        return QObject::tr("Invalid protected defaults map.");
    const auto defs = policy["protectedDefaults"].toObject();
    const QStringList entryKeys{"id", "label", "executable", "desktopEntry", "package"};
    for (auto it = defs.begin(); it != defs.end(); ++it) {
        if (!supportedRoles().contains(it.key()) || !it.value().isObject())
            return QObject::tr("Unsupported protected default role: %1.").arg(it.key());
        const auto entry = it.value().toObject();
        for (const auto &k : entry.keys())
            if (!entryKeys.contains(k)) return QObject::tr("Unknown protected default field: %1.").arg(k);
        for (const auto &k : entryKeys)
            if (!entry.contains(k)) return QObject::tr("Invalid protected default entry for %1.").arg(it.key());
        const auto id = entry["id"].toString();
        const auto label = entry["label"].toString();
        const auto exec = entry["executable"].toString();
        const auto desktop = entry["desktopEntry"].toString();
        if (!entry["id"].isString() || !validAppIdentifier(id))
            return QObject::tr("Invalid application identifier for %1.").arg(it.key());
        if (!mimeForRole(it.key()).isEmpty() && (!validDesktopId(id) || desktop != id))
            return QObject::tr("MIME default %1 requires a valid desktop entry.").arg(it.key());
        if (!entry["label"].isString() || label.isEmpty() || label.size() > 200 || hasControlChars(label))
            return QObject::tr("Invalid application label for %1.").arg(it.key());
        if (!entry["executable"].isString() || (!exec.isEmpty() && !validExecName(exec)))
            return QObject::tr("Invalid executable name for %1.").arg(it.key());
        if (!entry["desktopEntry"].isString() || (!desktop.isEmpty() && !validDesktopId(desktop)))
            return QObject::tr("Invalid desktop entry for %1.").arg(it.key());
        const auto pkgErr = validatePkgObj(entry["package"], false);
        if (!pkgErr.isEmpty()) return pkgErr;
    }

    if (!policy["protectedSettings"].isObject())
        return QObject::tr("Invalid protected settings map.");
    const auto settings = policy["protectedSettings"].toObject();
    if (settings.keys() != QStringList{"filesShortcut"} || !settings["filesShortcut"].isBool())
        return QObject::tr("Unsupported protected setting.");

    if (!policy["protectedPackages"].isArray())
        return QObject::tr("Invalid protected packages list.");
    const auto pkgs = policy["protectedPackages"].toArray();
    if (pkgs.size() > 500)
        return QObject::tr("Too many protected packages.");
    QSet<QString> seen;
    const QStringList pkgItemKeys{"name", "source", "repository", "label", "desktopEntry", "executable"};
    for (const auto &v : pkgs) {
        if (!v.isObject()) return QObject::tr("Invalid protected package entry.");
        const auto o = v.toObject();
        for (const auto &k : o.keys())
            if (!pkgItemKeys.contains(k)) return QObject::tr("Unknown protected package field: %1.").arg(k);
        for (const auto &k : pkgItemKeys)
            if (!o.contains(k) || !o[k].isString()) return QObject::tr("Invalid protected package entry.");
        if (o["source"].toString() != "repo")
            return QObject::tr("Only repository packages can be protected for automatic reinstallation.");
        const auto name = o["name"].toString();
        if (!validPackageName(name) || seen.contains(name))
            return QObject::tr("Invalid or duplicate protected package: %1.").arg(name);
        seen.insert(name);
        if (!o["repository"].toString().isEmpty() && !validRepoName(o["repository"].toString()))
            return QObject::tr("Invalid package repository: %1.").arg(o["repository"].toString());
        const auto label = o["label"].toString();
        if (label.isEmpty() || label.size() > 200 || hasControlChars(label))
            return QObject::tr("Invalid protected package label.");
        if (!o["desktopEntry"].toString().isEmpty() && !validDesktopId(o["desktopEntry"].toString()))
            return QObject::tr("Invalid desktop entry: %1.").arg(o["desktopEntry"].toString());
        if (!o["executable"].toString().isEmpty() && !validExecName(o["executable"].toString()))
            return QObject::tr("Invalid executable name: %1.").arg(o["executable"].toString());
    }
    return {};
}

QJsonObject DesktopPreservation::readPolicy(const Paths &paths, QString &error) {
    const auto file = paths.store + "/preservation.json";
    if (!QFileInfo::exists(file) && !QFileInfo(file).isSymLink())
        return defaultPolicy();
    const auto bytes = readBounded(file, error);
    if (!error.isEmpty()) return {};
    QJsonParseError parse;
    const auto doc = QJsonDocument::fromJson(bytes, &parse);
    if (parse.error != QJsonParseError::NoError || !doc.isObject()) {
        error = QObject::tr("Invalid configuration file: %1.").arg(file);
        return {};
    }
    error = validatePolicy(doc.object());
    return error.isEmpty() ? doc.object() : QJsonObject{};
}

bool DesktopPreservation::writePolicy(const Paths &paths, const QJsonObject &policy, QString &error) {
    error = validatePolicy(policy);
    if (!error.isEmpty()) return false;
    return writeBounded(paths.store + "/preservation.json", QJsonDocument(policy).toJson(), error);
}

QJsonObject DesktopPreservation::defaultState() {
    return {
        {"schema", 1},
        {"pendingReconcile", false},
        {"pendingReason", ""},
        {"lastCursor", ""},
        {"knownOwnedPaths", QJsonObject{}},
        {"attemptLedger", QJsonObject{}},
        {"latestReport", QJsonObject{}},
        {"history", QJsonArray{}}
    };
}

QJsonObject DesktopPreservation::readState(const Paths &paths, QString &error) {
    const auto file = paths.stateStore + "/preservation-state.json";
    if (!QFileInfo::exists(file) && !QFileInfo(file).isSymLink())
        return defaultState();
    const auto bytes = readBounded(file, error, 512 * 1024);
    if (!error.isEmpty()) return defaultState();
    QJsonParseError parse;
    const auto doc = QJsonDocument::fromJson(bytes, &parse);
    if (parse.error != QJsonParseError::NoError || !doc.isObject()) {
        error = QObject::tr("Invalid state file: %1.").arg(file);
        return defaultState();
    }
    auto obj = defaultState();
    const auto loaded = doc.object();
    for (auto it = loaded.begin(); it != loaded.end(); ++it)
        if (obj.contains(it.key())) obj[it.key()] = it.value();
    return obj;
}

bool DesktopPreservation::writeState(const Paths &paths, const QJsonObject &state, QString &error) {
    auto trimmed = state;
    auto history = trimmed["history"].toArray();
    while (history.size() > 9) history.removeLast();
    trimmed["history"] = history;
    auto ledger = trimmed["attemptLedger"].toObject();
    if (ledger.size() > 200) {
        const auto keys = ledger.keys();
        for (int i = 0; i < keys.size() - 100; ++i) ledger.remove(keys[i]);
    }
    trimmed["attemptLedger"] = ledger;
    return writeBounded(paths.stateStore + "/preservation-state.json", QJsonDocument(trimmed).toJson(), error);
}

DesktopPreservation::Catalog DesktopPreservation::queryCatalog(const Paths &paths, const Runner &runner) {
    Catalog cat;
    const auto sl = runner("pacman", {"-Sl"});
    const auto qq = runner("pacman", {"-Qq"});
    if (!sl.ok && !qq.ok) return cat;
    cat.pacmanAvailable = true;

    for (const auto &line : QString::fromUtf8(sl.output).split('\n', Qt::SkipEmptyParts)) {
        const auto parts = line.trimmed().split(QRegularExpression("\\s+"), Qt::SkipEmptyParts);
        if (parts.size() >= 3 && validRepoName(parts[0]) && validPackageName(parts[1])) {
            if (!cat.syncRepositories.contains(parts[1]))
                cat.syncRepositories.insert(parts[1], parts[0]);
        }
    }
    for (const auto &line : QString::fromUtf8(qq.output).split('\n', Qt::SkipEmptyParts)) {
        const auto pkg = line.trimmed();
        if (validPackageName(pkg)) cat.installedPackages.insert(pkg);
    }

    QStringList desktopFiles;
    QHash<QString, QString> pathToDesktopId;
    for (const auto &root : paths.appRoots) {
        if (!paths.userApps.isEmpty() && QFileInfo(root).canonicalFilePath() == QFileInfo(paths.userApps).canonicalFilePath()
            && !QFileInfo(root).canonicalFilePath().isEmpty())
            continue;
        if (root == paths.userApps) continue;
        for (const auto &fi : QDir(root).entryInfoList({"*.desktop"}, QDir::Files)) {
            if (!pathToDesktopId.contains(fi.filePath()) && !cat.desktopOwners.contains(fi.fileName())) {
                desktopFiles.append(fi.filePath());
                pathToDesktopId.insert(fi.filePath(), fi.fileName());
            }
        }
    }

    for (int offset = 0; offset < desktopFiles.size(); offset += 150) {
        QStringList args{"-Qo", "--"};
        args.append(desktopFiles.mid(offset, 150));
        const auto qo = runner("pacman", args);
        const auto owners = parsePacmanOwners(paths, qo.output);
        for (auto it = owners.begin(); it != owners.end(); ++it) {
            const auto id = pathToDesktopId.value(it.key());
            if (!id.isEmpty() && !cat.desktopOwners.contains(id))
                cat.desktopOwners.insert(id, it.value());
        }
    }
    return cat;
}

QString DesktopPreservation::findExecutable(const Paths &paths, const QString &executable) {
    if (executable.isEmpty()) return {};
    if (!paths.binPaths.isEmpty() && QFileInfo(paths.binPaths.first()).isDir())
        return QStandardPaths::findExecutable(executable, paths.binPaths);
    return QStandardPaths::findExecutable(executable);
}

QJsonObject DesktopPreservation::resolvePackageForApp(const Paths &paths, const Catalog &catalog, const Runner &runner,
                                                      const QString &desktopId, const QString &knownPackage,
                                                      const QString &executable) {
    auto unmanaged = [] { return QJsonObject{{"name", ""}, {"source", "unmanaged"}, {"repository", ""}}; };
    if (!catalog.pacmanAvailable) {
        if (!knownPackage.isEmpty() && validPackageName(knownPackage))
            return {{"name", knownPackage}, {"source", "repo"}, {"repository", ""}};
        return unmanaged();
    }

    QString pkgName = catalog.desktopOwners.value(desktopId);
    if (pkgName.isEmpty() && !knownPackage.isEmpty() && validPackageName(knownPackage))
        pkgName = knownPackage;
    if (pkgName.isEmpty() && !executable.isEmpty()) {
        const auto bin = findExecutable(paths, executable);
        if (!bin.isEmpty()) {
            const auto qo = runner("pacman", {"-Qo", "--", bin});
            const auto owners = parsePacmanOwners(paths, qo.output);
            pkgName = owners.value(bin);
        }
    }
    if (pkgName.isEmpty() || !validPackageName(pkgName))
        return unmanaged();
    if (catalog.syncRepositories.contains(pkgName))
        return {{"name", pkgName}, {"source", "repo"}, {"repository", catalog.syncRepositories.value(pkgName)}};
    if (catalog.installedPackages.contains(pkgName))
        return {{"name", pkgName}, {"source", "foreign"}, {"repository", ""}};
    return unmanaged();
}

bool DesktopPreservation::isAppAvailable(const Paths &paths, const Catalog &catalog, const QJsonObject &entry) {
    const auto pkg = entry["package"].toObject();
    if (catalog.pacmanAvailable && pkg["source"].toString() == "repo") {
        if (!catalog.installedPackages.contains(pkg["name"].toString()))
            return false;
    }
    const auto exec = entry["executable"].toString();
    if (!exec.isEmpty() && findExecutable(paths, exec).isEmpty())
        return false;
    const auto desktop = entry["desktopEntry"].toString();
    if (!desktop.isEmpty() && !desktopEntryUsable(paths, desktop))
        return false;
    return true;
}

QString DesktopPreservation::systemCursor(const Paths &paths) {
    QString pacmanPart = "none";
    QFile logFile(paths.pacmanLogPath);
    if (logFile.open(QIODevice::ReadOnly)) {
        if (logFile.size() > 65536) logFile.seek(logFile.size() - 65536);
        const auto tail = QString::fromUtf8(logFile.readAll()).split('\n', Qt::SkipEmptyParts);
        for (int i = tail.size() - 1; i >= 0; --i) {
            if (tail[i].contains("[ALPM] transaction completed")) {
                pacmanPart = tail[i].trimmed();
                break;
            }
        }
    }
    if (pacmanPart == "none" && QFileInfo(paths.pacmanLocalDir).isDir()) {
        const QFileInfo dirInfo(paths.pacmanLocalDir);
        const auto entries = QDir(paths.pacmanLocalDir).entryList(QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name);
        pacmanPart = QString::number(entries.size()) + ":" + entries.value(entries.size() - 1)
            + ":" + QString::number(dirInfo.lastModified().toMSecsSinceEpoch());
    }

    QString migPart = "none";
    const QDir migDir(paths.omarchyState + "/migrations");
    if (migDir.exists()) {
        const auto files = migDir.entryList({"*.sh"}, QDir::Files, QDir::Name);
        if (!files.isEmpty())
            migPart = QString::number(files.size()) + ":" + files.last();
    }
    return pacmanPart + "|" + migPart;
}

void DesktopPreservation::refreshOwnedPaths(const Paths &, const Runner &runner, const QJsonObject &policy,
                                            const Catalog &catalog, QJsonObject &state) {
    if (!catalog.pacmanAvailable) return;
    QSet<QString> trackedPackages;
    for (const auto &v : policy["protectedPackages"].toArray())
        trackedPackages.insert(v.toObject()["name"].toString());
    const auto defs = policy["protectedDefaults"].toObject();
    for (auto it = defs.begin(); it != defs.end(); ++it) {
        const auto pkg = it.value().toObject()["package"].toObject();
        if (pkg["source"].toString() == "repo") trackedPackages.insert(pkg["name"].toString());
    }

    auto ownedMap = state["knownOwnedPaths"].toObject();
    for (const auto &pkg : trackedPackages) {
        if (pkg.isEmpty() || !catalog.installedPackages.contains(pkg)) continue;
        const auto ql = runner("pacman", {"-Qlq", pkg});
        if (!ql.ok) continue;
        QJsonArray arr;
        for (const auto &line : QString::fromUtf8(ql.output).split('\n', Qt::SkipEmptyParts)) {
            const auto path = line.trimmed();
            if (isCriticalTrackedPath(path) && arr.size() < 64)
                arr.append(path);
        }
        if (!arr.isEmpty()) ownedMap[pkg] = arr;
    }
    state["knownOwnedPaths"] = ownedMap;
}

QByteArray DesktopPreservation::hookScript(const QString &executable, const QString &trigger) {
    if (!QDir::isAbsolutePath(executable) || executable.contains('\n') || executable.contains('\r') || executable.contains(QChar::Null))
        return {};
    if (trigger != "post-update" && trigger != "post-boot")
        return {};
    const auto exe = shellDoubleQuoteEscape(executable).toUtf8();
    QByteArray script = "#!/bin/bash\n" + hookMarker;
    script += "# Close inherited file descriptors (including OMARCHY_UPDATE_LOCK_FD)\n"
              "# so background reconciliation never holds omarchy-update.lock open.\n"
              "for fd_path in /proc/self/fd/*; do\n"
              "  fd_num=\"${fd_path##*/}\"\n"
              "  if [[ \"$fd_num\" =~ ^[0-9]+$ ]] && (( fd_num > 2 )); then\n"
              "    eval \"exec ${fd_num}>&-\" 2>/dev/null || true\n"
              "  fi\n"
              "done\n"
              "unset OMARCHY_UPDATE_LOCK_FD\n"
              "\"" + exe + "\" settings-reconcile --enqueue " + trigger.toUtf8() + " >/dev/null 2>&1 || true\n"
              "if command -v systemctl >/dev/null 2>&1 && systemctl --user show-environment >/dev/null 2>&1; then\n"
              "  systemctl --user start --no-block westfarthing-preserve.service >/dev/null 2>&1 && exit 0\n"
              "fi\n"
              "setsid \"" + exe + "\" settings-reconcile --wait --notify </dev/null >/dev/null 2>&1 &\n"
              "exit 0\n";
    return script;
}

QByteArray DesktopPreservation::pathUnit(const Paths &paths) {
    const auto migDir = paths.omarchyState + "/migrations";
    QByteArray unit = hookMarker;
    unit += "[Unit]\n"
            "Description=Watch package and Omarchy migration state for Bowerbird desktop preservation\n"
            "PartOf=graphical-session.target\n"
            "After=graphical-session.target\n\n"
            "[Path]\n"
            "PathChanged=" + paths.pacmanLocalDir.toUtf8() + "\n"
            "PathChanged=" + migDir.toUtf8() + "\n"
            "Unit=westfarthing-preserve.service\n\n"
            "[Install]\n"
            "WantedBy=graphical-session.target\n";
    return unit;
}

QByteArray DesktopPreservation::serviceUnit(const QString &executable) {
    if (!QDir::isAbsolutePath(executable) || executable.contains('\n') || executable.contains('\r') || executable.contains(QChar::Null))
        return {};
    const auto exe = systemdEscapeExec(executable).toUtf8();
    return hookMarker
        + "[Unit]\n"
          "Description=Reconcile protected Bowerbird desktop choices after updates\n"
          "After=graphical-session.target\n\n"
          "[Service]\n"
          "Type=oneshot\n"
          "TimeoutStartSec=2700s\n"
          "ExecStart=\"" + exe + "\" settings-reconcile --wait --notify\n";
}

QString DesktopPreservation::syncTriggers(const Paths &paths, const Runner &runner, bool enabled) {
    const QString postUpdatePath = paths.config + "/omarchy/hooks/post-update.d/westfarthing-preserve";
    const QString postBootPath = paths.config + "/omarchy/hooks/post-boot.d/westfarthing-preserve";
    const QString pathUnitFile = paths.units + "/westfarthing-preserve.path";
    const QString serviceUnitFile = paths.units + "/westfarthing-preserve.service";

    const QStringList managedFiles{postUpdatePath, postBootPath, pathUnitFile, serviceUnitFile};
    for (const auto &file : managedFiles) {
        if (QFileInfo(file).isSymLink())
            return QObject::tr("Refusing to replace a symlinked preservation trigger: %1.").arg(file);
        if (QFileInfo::exists(file)) {
            QString err;
            const auto content = readBounded(file, err);
            if (!err.isEmpty()) return err;
            if (!content.contains(hookMarker))
                return QObject::tr("Existing preservation hook or unit is not managed by Bowerbird: %1.").arg(file);
        }
    }

    if (!enabled) {
        if (QFileInfo::exists(pathUnitFile))
            runner("systemctl", {"--user", "disable", "--now", "westfarthing-preserve.path"});
        for (const auto &file : managedFiles) {
            if (QFileInfo::exists(file) && !QFile::remove(file))
                return QObject::tr("Could not remove %1.").arg(file);
        }
        runner("systemctl", {"--user", "daemon-reload"});
        return {};
    }

    const auto postUpdateBytes = hookScript(paths.executable, "post-update");
    const auto postBootBytes = hookScript(paths.executable, "post-boot");
    const auto serviceBytes = serviceUnit(paths.executable);
    const auto pathBytes = pathUnit(paths);
    if (postUpdateBytes.isEmpty() || postBootBytes.isEmpty() || serviceBytes.isEmpty())
        return QObject::tr("The Westfarthing executable path cannot be used in preservation hooks.");

    const auto execPerms = QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner
        | QFileDevice::ReadGroup | QFileDevice::ExeGroup | QFileDevice::ReadOther | QFileDevice::ExeOther;
    const auto unitPerms = QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup | QFileDevice::ReadOther;

    QString error;
    if (!writeBounded(postUpdatePath, postUpdateBytes, error, execPerms)
        || !writeBounded(postBootPath, postBootBytes, error, execPerms)
        || !writeBounded(serviceUnitFile, serviceBytes, error, unitPerms)
        || !writeBounded(pathUnitFile, pathBytes, error, unitPerms))
        return error;

    // Activate user path unit when a systemd user session is reachable; in headless
    // containers without a user bus, the Omarchy hooks and on-open check remain active.
    if (runner("systemctl", {"--user", "daemon-reload"}).ok)
        runner("systemctl", {"--user", "enable", "--now", "westfarthing-preserve.path"});
    return {};
}

bool DesktopPreservation::isUpdateInProgress(const Paths &paths, QString *reason) {
    if (QFileInfo::exists(paths.pacmanLockPath) || QFileInfo(paths.pacmanLockPath).isSymLink()) {
        if (reason) *reason = "pacman-db-lock";
        return true;
    }

    if (QFileInfo::exists(paths.omarchyLockPath)) {
        const auto encoded = QFile::encodeName(paths.omarchyLockPath);
        int fd = ::open(encoded.constData(), O_RDWR | O_CLOEXEC);
        if (fd < 0 && (errno == EACCES || errno == EROFS))
            fd = ::open(encoded.constData(), O_RDONLY | O_CLOEXEC);
        if (fd >= 0) {
            const bool locked = (::flock(fd, LOCK_EX | LOCK_NB) != 0 && (errno == EWOULDBLOCK || errno == EAGAIN));
            if (!locked) ::flock(fd, LOCK_UN);
            ::close(fd);
            if (locked) {
                if (reason) *reason = "omarchy-update-lock";
                return true;
            }
        }
    }

    const QDir procDir(paths.procRoot);
    if (procDir.exists()) {
        static const QSet<QString> blockers{
            "omarchy-update", "omarchy-update-perform", "omarchy-update-system-pkgs",
            "omarchy-update-aur-pkgs", "omarchy-update-orphan-pkgs", "omarchy-update-boot",
            "omarchy-update-restart", "omarchy-migrate", "omarchy-reinstall", "pacman"
        };
        const auto selfPid = QString::number(::getpid());
        for (const auto &entry : procDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            if (entry == selfPid) continue;
            bool numeric = false;
            entry.toLongLong(&numeric);
            if (!numeric) continue;

            QFile commFile(paths.procRoot + "/" + entry + "/comm");
            if (commFile.open(QIODevice::ReadOnly)) {
                const auto comm = QString::fromUtf8(commFile.readLine()).trimmed();
                if (blockers.contains(comm)) {
                    if (reason) *reason = "process:" + comm;
                    return true;
                }
            }
            QFile cmdFile(paths.procRoot + "/" + entry + "/cmdline");
            if (cmdFile.open(QIODevice::ReadOnly)) {
                const auto args = cmdFile.read(4096).split('\0');
                for (int i = 0; i < qMin<int>(args.size(), 3); ++i) {
                    if (args[i].isEmpty()) continue;
                    const auto base = QFileInfo(QString::fromUtf8(args[i])).fileName();
                    if (blockers.contains(base)) {
                        if (reason) *reason = "process:" + base;
                        return true;
                    }
                }
            }
        }
    }
    if (reason) reason->clear();
    return false;
}

bool DesktopPreservation::waitForUpdateCompletion(const Paths &paths, const WaitOptions &options, QString *reason) {
    QElapsedTimer totalTimer;
    totalTimer.start();
    QElapsedTimer quietTimer;
    bool quietStarted = false;
    const int sleepMs = qBound(10, options.pollIntervalMs, 5000);
    const int neededQuietMs = qMax(0, options.quietWindowMs);

    while (true) {
        QString activeReason;
        if (!isUpdateInProgress(paths, &activeReason)) {
            if (!quietStarted) {
                quietStarted = true;
                quietTimer.start();
            }
            if (quietTimer.elapsed() >= neededQuietMs) {
                if (reason) reason->clear();
                return true;
            }
        } else {
            quietStarted = false;
            if (reason) *reason = activeReason;
        }
        if (totalTimer.elapsed() >= options.maxWaitMs)
            return false;
        QThread::msleep(static_cast<unsigned long>(qMin<qint64>(sleepMs, qMax<qint64>(10, options.maxWaitMs - totalTimer.elapsed()))));
    }
}

bool DesktopPreservation::enqueuePending(const Paths &paths, const QString &trigger, QString &error) {
    const auto policy = readPolicy(paths, error);
    if (!error.isEmpty()) return false;
    if (!policy["enabled"].toBool()) return true;
    QLockFile lock(paths.store + "/reconcile.lock");
    lock.tryLock(2000);
    QString stateErr;
    auto state = readState(paths, stateErr);
    state["pendingReconcile"] = true;
    state["pendingReason"] = trigger;
    return writeState(paths, state, error);
}

QByteArray DesktopPreservation::restoreFilesShortcutConfig(const QByteArray &original, QString &error) {
    const auto start = original.indexOf(blockStart);
    const auto end = original.indexOf(blockEnd);
    if ((start < 0) != (end < 0)
        || (start >= 0 && (end < start || original.indexOf(blockStart, start + 1) >= 0 || original.indexOf(blockEnd, end + 1) >= 0))) {
        error = QObject::tr("The Bowerbird section in looknfeel.lua was edited. Resolve it before applying.");
        return {};
    }
    if (original.contains(shortcutComment))
        return original;

    auto result = original;
    const QByteArray snippet = shortcutComment + shortcutBind;
    if (start >= 0) {
        result.insert(end, snippet);
    } else {
        if (!result.isEmpty() && !result.endsWith('\n')) result += '\n';
        result += blockStart + snippet + blockEnd;
    }
    return result;
}

QJsonObject DesktopPreservation::checkDriftSummary(const Paths &paths, const Runner &runner) {
    ReconcileOptions opts;
    opts.dryRun = true;
    opts.force = true;
    opts.trigger = "status";
    return reconcile(paths, runner, opts);
}

QJsonObject DesktopPreservation::reconcile(const Paths &paths, const Runner &runner, const ReconcileOptions &options) {
    QString error;
    const auto policy = readPolicy(paths, error);
    if (!error.isEmpty())
        return {{"ok", false}, {"error", error}};

    if (!policy["enabled"].toBool()) {
        if (!options.dryRun && QFileInfo::exists(paths.stateStore + "/preservation-state.json")) {
            QString sErr;
            auto st = readState(paths, sErr);
            if (st["pendingReconcile"].toBool()) {
                st["pendingReconcile"] = false;
                st["pendingReason"] = "";
                writeState(paths, st, sErr);
            }
        }
        return {{"ok", true}, {"skipped", "disabled"}};
    }

    if (options.wait) {
        QString busyReason;
        if (!waitForUpdateCompletion(paths, options.waitOptions, &busyReason)) {
            return {
                {"ok", false},
                {"deferred", true},
                {"busyReason", busyReason},
                {"error", QObject::tr("An update is still running. Bowerbird will finish restoring your choices after it completes.")}
            };
        }
    } else if (!options.dryRun) {
        QString busyReason;
        if (isUpdateInProgress(paths, &busyReason)) {
            return {
                {"ok", false},
                {"deferred", true},
                {"busyReason", busyReason},
                {"error", QObject::tr("Wait until package and Omarchy updates finish before restoring protected choices.")}
            };
        }
    }

    std::unique_ptr<QLockFile> reconcileLock;
    std::unique_ptr<QLockFile> applyLock;
    if (!options.dryRun) {
        QDir().mkpath(paths.store);
        reconcileLock = std::make_unique<QLockFile>(paths.store + "/reconcile.lock");
        if (!reconcileLock->tryLock(options.wait ? 5000 : 0))
            return {{"ok", false}, {"error", QObject::tr("Another Bowerbird reconciliation is already running.")}};
        applyLock = std::make_unique<QLockFile>(paths.store + "/apply.lock");
        if (!applyLock->tryLock(options.wait ? 5000 : 0))
            return {{"ok", false}, {"error", QObject::tr("Another Bowerbird operation is running.")}};
    }

    QString stateErr;
    auto state = readState(paths, stateErr);
    const auto cursor = systemCursor(paths);
    const bool pending = state["pendingReconcile"].toBool();
    const bool cursorChanged = (cursor != state["lastCursor"].toString());
    if (!options.force && !options.dryRun && !options.interactiveInstall && !pending && !cursorChanged)
        return {{"ok", true}, {"skipped", "up-to-date"}, {"report", state["latestReport"].toObject()}};

    auto catalog = queryCatalog(paths, runner);
    if (!options.dryRun)
        refreshOwnedPaths(paths, runner, policy, catalog, state);

    struct TargetPkg {
        QString name;
        QString repository;
        QString label;
        QString desktopEntry;
        QString executable;
    };
    QMap<QString, TargetPkg> requiredPackages;
    for (const auto &v : policy["protectedPackages"].toArray()) {
        const auto o = v.toObject();
        requiredPackages.insert(o["name"].toString(),
            {o["name"].toString(), o["repository"].toString(), o["label"].toString(),
             o["desktopEntry"].toString(), o["executable"].toString()});
    }
    const auto protectedDefaults = policy["protectedDefaults"].toObject();
    for (auto it = protectedDefaults.begin(); it != protectedDefaults.end(); ++it) {
        const auto entry = it.value().toObject();
        const auto pkg = entry["package"].toObject();
        if (pkg["source"].toString() == "repo") {
            const auto name = pkg["name"].toString();
            if (!requiredPackages.contains(name)) {
                requiredPackages.insert(name,
                    {name, pkg["repository"].toString(), entry["label"].toString(),
                     entry["desktopEntry"].toString(), entry["executable"].toString()});
            }
        }
    }

    QJsonArray detected;
    QJsonArray restored;
    QJsonArray attention;
    QStringList cleanInstallPackages;
    auto ledger = state["attemptLedger"].toObject();
    const auto nowIso = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);

    // Phase A: Inspect protected repository packages (never removing replacement apps).
    if (catalog.pacmanAvailable) {
        const auto knownOwnedMap = state["knownOwnedPaths"].toObject();
        for (auto it = requiredPackages.begin(); it != requiredPackages.end(); ++it) {
            const auto &pkg = it.value();
            if (catalog.installedPackages.contains(pkg.name))
                continue;

            const auto displayPkg = pkg.repository.isEmpty() ? pkg.name : (pkg.repository + "/" + pkg.name);
            detected.append(QJsonObject{
                {"kind", "package-removed"},
                {"target", pkg.name},
                {"label", pkg.label},
                {"detail", QObject::tr("Protected package %1 (%2) is not installed.").arg(pkg.label, displayPkg)}
            });

            const auto ledgerKey = pkg.name + "@" + cursor;
            const auto priorAttempt = ledger.value(ledgerKey).toObject();
            if (!options.force && !options.interactiveInstall && !options.dryRun && !priorAttempt.isEmpty()) {
                const auto priorMsg = priorAttempt["message"].toString();
                attention.append(QJsonObject{
                    {"code", priorAttempt["code"].toString("already-attempted")},
                    {"target", pkg.name},
                    {"label", pkg.label},
                    {"conflictingPackage", priorAttempt["conflictingPackage"].toString()},
                    {"conflictingPath", priorAttempt["conflictingPath"].toString()},
                    {"canReplaceInTerminal", priorAttempt["canReplaceInTerminal"].toBool()},
                    {"message", priorMsg.isEmpty()
                        ? QObject::tr("Automatic restoration for %1 was already attempted after this update.").arg(pkg.label)
                        : priorMsg}
                });
                continue;
            }

            // 1. Sync repository availability & rename check.
            const auto siReply = runner("pacman", {"-Si", pkg.name});
            const auto si = parsePacmanSi(siReply.output);
            if (!siReply.ok || !si.found) {
                QString replacementSuggestion;
                const auto ssq = runner("pacman", {"-Ssq", pkg.name});
                for (const auto &cand : QString::fromUtf8(ssq.output).split('\n', Qt::SkipEmptyParts)) {
                    const auto cName = cand.trimmed();
                    if (!validPackageName(cName) || cName == pkg.name) continue;
                    const auto cSi = parsePacmanSi(runner("pacman", {"-Si", cName}).output);
                    if (cSi.replaces.contains(pkg.name) || cSi.provides.contains(pkg.name)) {
                        replacementSuggestion = cName;
                        break;
                    }
                }
                const auto msg = replacementSuggestion.isEmpty()
                    ? QObject::tr("%1 (%2) is unavailable in configured repositories and was not forced.").arg(pkg.label, displayPkg)
                    : QObject::tr("%1 (%2) is no longer in repositories; %3 lists it as a replacement. Review and update your protection settings.")
                        .arg(pkg.label, displayPkg, replacementSuggestion);
                QJsonObject item{
                    {"code", replacementSuggestion.isEmpty() ? "package-unavailable" : "package-renamed"},
                    {"target", pkg.name},
                    {"label", pkg.label},
                    {"suggestedPackage", replacementSuggestion},
                    {"message", msg}
                };
                attention.append(item);
                ledger[ledgerKey] = QJsonObject{{"code", item["code"]}, {"message", msg}, {"at", nowIso}};
                continue;
            }

            // 2. Declared Conflicts With check.
            QString declaredConflict;
            for (const auto &c : si.conflicts) {
                if (c != pkg.name && catalog.installedPackages.contains(c)) {
                    declaredConflict = c;
                    break;
                }
            }
            if (!declaredConflict.isEmpty()) {
                const auto msg = QObject::tr("%1 (%2) conflicts with installed package %3. Bowerbird kept %3 installed instead of forcing removal.")
                    .arg(pkg.label, displayPkg, declaredConflict);
                attention.append(QJsonObject{
                    {"code", "package-conflict"},
                    {"target", pkg.name},
                    {"label", pkg.label},
                    {"conflictingPackage", declaredConflict},
                    {"canReplaceInTerminal", true},
                    {"message", msg}
                });
                ledger[ledgerKey] = QJsonObject{
                    {"code", "package-conflict"},
                    {"conflictingPackage", declaredConflict},
                    {"canReplaceInTerminal", true},
                    {"message", msg},
                    {"at", nowIso}
                };
                continue;
            }

            // 3. Undeclared filesystem path-ownership collision check (e.g., org.freedesktop.FileManager1.service).
            QStringList candidatePaths = knownSingletonPaths(pkg.name);
            for (const auto &v : knownOwnedMap.value(pkg.name).toArray())
                candidatePaths.append(v.toString());
            if (!pkg.executable.isEmpty()) candidatePaths.append("/usr/bin/" + pkg.executable);
            if (!pkg.desktopEntry.isEmpty()) candidatePaths.append("/usr/share/applications/" + pkg.desktopEntry);
            candidatePaths.removeDuplicates();

            QStringList existingHostPaths;
            for (const auto &sysPath : candidatePaths) {
                const auto hostPath = mappedHostPath(paths, sysPath);
                if (QFileInfo::exists(hostPath)) existingHostPaths.append(hostPath);
            }

            QString fileConflictPkg;
            QString fileConflictPath;
            if (!existingHostPaths.isEmpty()) {
                QStringList qoArgs{"-Qo", "--"};
                qoArgs.append(existingHostPaths);
                const auto qo = runner("pacman", qoArgs);
                const auto owners = parsePacmanOwners(paths, qo.output);
                for (const auto &hostPath : existingHostPaths) {
                    const auto sysPath = unmappedSystemPath(paths, hostPath);
                    const auto owner = owners.value(hostPath, owners.value(sysPath));
                    if (!owner.isEmpty() && owner != pkg.name && catalog.installedPackages.contains(owner)) {
                        fileConflictPkg = owner;
                        fileConflictPath = sysPath;
                        break;
                    }
                }
            }
            if (!fileConflictPkg.isEmpty()) {
                const auto msg = QObject::tr("%1 (%2) shares %3 with installed package %4. Bowerbird kept %4 installed and did not overwrite system files.")
                    .arg(pkg.label, displayPkg, fileConflictPath, fileConflictPkg);
                attention.append(QJsonObject{
                    {"code", "package-file-conflict"},
                    {"target", pkg.name},
                    {"label", pkg.label},
                    {"conflictingPackage", fileConflictPkg},
                    {"conflictingPath", fileConflictPath},
                    {"canReplaceInTerminal", true},
                    {"message", msg}
                });
                ledger[ledgerKey] = QJsonObject{
                    {"code", "package-file-conflict"},
                    {"conflictingPackage", fileConflictPkg},
                    {"conflictingPath", fileConflictPath},
                    {"canReplaceInTerminal", true},
                    {"message", msg},
                    {"at", nowIso}
                };
                continue;
            }

            // 4. Dependency / dry-run print check (`pacman -Sp`).
            const auto sp = runner("pacman", {"-Sp", "--print-format", "%n", pkg.name});
            if (!sp.ok) {
                const auto detail = sp.error.isEmpty() ? QString::fromUtf8(sp.output).trimmed() : sp.error;
                const auto msg = QObject::tr("%1 (%2) failed dependency verification and was not installed: %3")
                    .arg(pkg.label, displayPkg, detail.left(240));
                attention.append(QJsonObject{
                    {"code", "package-incompatible"},
                    {"target", pkg.name},
                    {"label", pkg.label},
                    {"message", msg}
                });
                ledger[ledgerKey] = QJsonObject{{"code", "package-incompatible"}, {"message", msg}, {"at", nowIso}};
                continue;
            }

            cleanInstallPackages.append(pkg.name);
        }
    }

    // Execute package reinstallation only in interactive terminal mode; otherwise surface honest auth action.
    if (!cleanInstallPackages.isEmpty()) {
        if (options.interactiveInstall && !options.dryRun) {
            QStringList args{"pacman", "-S", "--needed", "--"};
            args.append(cleanInstallPackages);
            const auto installReply = runner("sudo", args);
            catalog = queryCatalog(paths, runner);
            refreshOwnedPaths(paths, runner, policy, catalog, state);

            const auto combinedOut = QString::fromUtf8(installReply.output) + "\n" + installReply.error;
            static const QRegularExpression fileConflictRe("([^:\\s]+): (\\S+) exists in filesystem \\(owned by ([a-z0-9@._+][a-z0-9@._+-]*)\\)");

            for (const auto &pkgName : cleanInstallPackages) {
                const auto &pkg = requiredPackages[pkgName];
                const auto ledgerKey = pkgName + "@" + cursor;
                if (catalog.installedPackages.contains(pkgName)) {
                    restored.append(QJsonObject{
                        {"kind", "package-reinstalled"},
                        {"target", pkgName},
                        {"label", pkg.label},
                        {"detail", QObject::tr("Reinstalled protected package %1 (%2).").arg(pkg.label, pkgName)}
                    });
                    ledger.remove(ledgerKey);
                } else {
                    const auto m = fileConflictRe.match(combinedOut);
                    if (m.hasMatch() && m.captured(1) == pkgName) {
                        const auto conflictPath = m.captured(2);
                        const auto conflictOwner = m.captured(3);
                        const auto msg = QObject::tr("%1 (%2) shares %3 with installed package %4. Bowerbird kept %4 installed and did not overwrite system files.")
                            .arg(pkg.label, pkgName, conflictPath, conflictOwner);
                        attention.append(QJsonObject{
                            {"code", "package-file-conflict"},
                            {"target", pkgName},
                            {"label", pkg.label},
                            {"conflictingPackage", conflictOwner},
                            {"conflictingPath", conflictPath},
                            {"canReplaceInTerminal", true},
                            {"message", msg}
                        });
                        ledger[ledgerKey] = QJsonObject{
                            {"code", "package-file-conflict"},
                            {"conflictingPackage", conflictOwner},
                            {"conflictingPath", conflictPath},
                            {"canReplaceInTerminal", true},
                            {"message", msg},
                            {"at", nowIso}
                        };
                    } else {
                        const auto msg = QObject::tr("Package installation for %1 (%2) was cancelled or did not complete.").arg(pkg.label, pkgName);
                        attention.append(QJsonObject{
                            {"code", "install-incomplete"},
                            {"target", pkgName},
                            {"label", pkg.label},
                            {"requiresInstall", true},
                            {"message", msg}
                        });
                        ledger[ledgerKey] = QJsonObject{{"code", "install-incomplete"}, {"message", msg}, {"at", nowIso}};
                    }
                }
            }
        } else {
            for (const auto &pkgName : cleanInstallPackages) {
                const auto &pkg = requiredPackages[pkgName];
                const auto displayPkg = pkg.repository.isEmpty() ? pkg.name : (pkg.repository + "/" + pkg.name);
                const auto msg = QObject::tr("%1 (%2) needs administrator authentication in a terminal to reinstall.")
                    .arg(pkg.label, displayPkg);
                attention.append(QJsonObject{
                    {"code", "auth-required"},
                    {"target", pkgName},
                    {"label", pkg.label},
                    {"requiresInstall", true},
                    {"message", msg}
                });
                if (!options.dryRun) {
                    ledger[pkgName + "@" + cursor] = QJsonObject{
                        {"code", "auth-required"},
                        {"message", msg},
                        {"at", nowIso}
                    };
                }
            }
        }
    }

    // Phase B: Reapply protected default-app associations ONLY when verified available.
    for (auto it = protectedDefaults.begin(); it != protectedDefaults.end(); ++it) {
        const auto role = it.key();
        const auto entry = it.value().toObject();
        const auto expectedId = entry["id"].toString();
        const auto label = entry["label"].toString();
        const auto mime = mimeForRole(role);

        const auto queryReply = mime.isEmpty()
            ? runner("omarchy", {"default", role})
            : runner("xdg-mime", {"query", "default", mime});
        if (!queryReply.ok) {
            attention.append(QJsonObject{
                {"code", "query-failed"},
                {"target", role},
                {"label", roleLabel(role)},
                {"message", QObject::tr("Could not read current default for %1.").arg(roleLabel(role))}
            });
            continue;
        }

        const auto currentId = QString::fromUtf8(queryReply.output).trimmed();
        if (currentId == expectedId)
            continue;

        detected.append(QJsonObject{
            {"kind", "default-changed"},
            {"target", role},
            {"label", roleLabel(role)},
            {"expected", expectedId},
            {"actual", currentId},
            {"detail", QObject::tr("%1 changed from %2 to %3.").arg(roleLabel(role), expectedId, currentId.isEmpty() ? QObject::tr("unset") : currentId)}
        });

        if (!isAppAvailable(paths, catalog, entry)) {
            attention.append(QJsonObject{
                {"code", "default-waiting-for-app"},
                {"target", role},
                {"label", roleLabel(role)},
                {"expected", expectedId},
                {"actual", currentId},
                {"message", QObject::tr("%1 was kept as %2 because %3 is not installed yet.")
                    .arg(roleLabel(role), currentId.isEmpty() ? QObject::tr("unset") : currentId, label)}
            });
            continue;
        }

        if (options.dryRun)
            continue;

        const auto setReply = mime.isEmpty()
            ? runner("omarchy", {"default", role, expectedId})
            : runner("xdg-mime", {"default", expectedId, mime});
        const auto verifyReply = mime.isEmpty()
            ? runner("omarchy", {"default", role})
            : runner("xdg-mime", {"query", "default", mime});
        if (setReply.ok && verifyReply.ok && QString::fromUtf8(verifyReply.output).trimmed() == expectedId) {
            restored.append(QJsonObject{
                {"kind", "default-restored"},
                {"target", role},
                {"label", roleLabel(role)},
                {"value", expectedId},
                {"detail", QObject::tr("Restored %1 default to %2.").arg(roleLabel(role), label)}
            });
        } else {
            attention.append(QJsonObject{
                {"code", "default-restore-failed"},
                {"target", role},
                {"label", roleLabel(role)},
                {"message", QObject::tr("Could not restore %1 to %2.").arg(roleLabel(role), label)}
            });
        }
    }

    // Phase B.2: Restore protected Super+Shift+F folder shortcut if removed.
    if (policy["protectedSettings"].toObject()["filesShortcut"].toBool()) {
        const auto lookFile = paths.config + "/hypr/looknfeel.lua";
        QString lookErr;
        const bool existed = QFileInfo::exists(lookFile);
        if (QFileInfo(lookFile).isSymLink()) {
            attention.append(QJsonObject{
                {"code", "shortcut-blocked"},
                {"target", "filesShortcut"},
                {"label", QObject::tr("Use the folder explorer for Super+Shift+F")},
                {"message", QObject::tr("Bowerbird cannot edit a symlinked looknfeel.lua.")}
            });
        } else {
            const auto lookBytes = existed ? readBounded(lookFile, lookErr, 1024 * 1024) : QByteArray();
            if (!lookErr.isEmpty()) {
                attention.append(QJsonObject{
                    {"code", "shortcut-blocked"},
                    {"target", "filesShortcut"},
                    {"label", QObject::tr("Use the folder explorer for Super+Shift+F")},
                    {"message", lookErr}
                });
            } else if (!lookBytes.contains(shortcutComment)) {
                detected.append(QJsonObject{
                    {"kind", "shortcut-removed"},
                    {"target", "filesShortcut"},
                    {"label", QObject::tr("Use the folder explorer for Super+Shift+F")},
                    {"detail", QObject::tr("The Super+Shift+F folder explorer shortcut was removed.")}
                });

                const bool noGaps = QFileInfo::exists(paths.omarchyState + "/toggles/hypr/window-no-gaps.lua");
                bool fmReady = true;
                if (protectedDefaults.contains("fileManager"))
                    fmReady = isAppAvailable(paths, catalog, protectedDefaults["fileManager"].toObject());

                if (!fmReady) {
                    attention.append(QJsonObject{
                        {"code", "shortcut-waiting-for-app"},
                        {"target", "filesShortcut"},
                        {"label", QObject::tr("Use the folder explorer for Super+Shift+F")},
                        {"message", QObject::tr("Super+Shift+F shortcut restoration is waiting until your protected folder explorer is available.")}
                    });
                } else if (noGaps) {
                    attention.append(QJsonObject{
                        {"code", "shortcut-blocked"},
                        {"target", "filesShortcut"},
                        {"label", QObject::tr("Use the folder explorer for Super+Shift+F")},
                        {"message", QObject::tr("Disable Remove gaps before restoring the Super+Shift+F shortcut.")}
                    });
                } else if (!options.dryRun) {
                    QString cfgErr;
                    const auto updated = restoreFilesShortcutConfig(lookBytes, cfgErr);
                    const auto preErrors = runner("hyprctl", {"configerrors"});
                    if (!cfgErr.isEmpty()) {
                        attention.append(QJsonObject{
                            {"code", "shortcut-blocked"},
                            {"target", "filesShortcut"},
                            {"label", QObject::tr("Use the folder explorer for Super+Shift+F")},
                            {"message", cfgErr}
                        });
                    } else if (!preErrors.ok || !preErrors.output.trimmed().isEmpty()) {
                        attention.append(QJsonObject{
                            {"code", "shortcut-blocked"},
                            {"target", "filesShortcut"},
                            {"label", QObject::tr("Use the folder explorer for Super+Shift+F")},
                            {"message", QObject::tr("Resolve existing Hyprland configuration errors before restoring Super+Shift+F.")}
                        });
                    } else if (!writeBounded(lookFile, updated, cfgErr)) {
                        attention.append(QJsonObject{
                            {"code", "shortcut-blocked"},
                            {"target", "filesShortcut"},
                            {"label", QObject::tr("Use the folder explorer for Super+Shift+F")},
                            {"message", cfgErr}
                        });
                    } else {
                        runner("hyprctl", {"reload"});
                        const auto postErrors = runner("hyprctl", {"configerrors"});
                        if (!postErrors.ok || !postErrors.output.trimmed().isEmpty()) {
                            QString rbErr;
                            if (existed) writeBounded(lookFile, lookBytes, rbErr);
                            else QFile::remove(lookFile);
                            runner("hyprctl", {"reload"});
                            attention.append(QJsonObject{
                                {"code", "shortcut-blocked"},
                                {"target", "filesShortcut"},
                                {"label", QObject::tr("Use the folder explorer for Super+Shift+F")},
                                {"message", QObject::tr("Hyprland reported configuration errors; looknfeel.lua was rolled back.")}
                            });
                        } else {
                            restored.append(QJsonObject{
                                {"kind", "shortcut-restored"},
                                {"target", "filesShortcut"},
                                {"label", QObject::tr("Use the folder explorer for Super+Shift+F")},
                                {"detail", QObject::tr("Restored Super+Shift+F folder explorer shortcut.")}
                            });
                        }
                    }
                }
            }
        }
    }

    bool requiresInstall = false;
    for (const auto &v : attention) {
        if (v.toObject()["requiresInstall"].toBool()) {
            requiresInstall = true;
            break;
        }
    }

    QJsonObject report{
        {"id", QUuid::createUuid().toString(QUuid::WithoutBraces).left(12)},
        {"timestamp", nowIso},
        {"trigger", options.trigger},
        {"cursor", cursor},
        {"acknowledged", restored.isEmpty() && attention.isEmpty()},
        {"requiresInstall", requiresInstall},
        {"missingPackages", QJsonArray::fromStringList(cleanInstallPackages)},
        {"detected", detected},
        {"restored", restored},
        {"attention", attention}
    };

    if (options.dryRun)
        return {{"ok", true}, {"dryRun", true}, {"report", report}};

    state["attemptLedger"] = ledger;
    state["lastCursor"] = cursor;
    state["pendingReconcile"] = false;
    state["pendingReason"] = "";

    const bool hasChanges = !detected.isEmpty() || !restored.isEmpty() || !attention.isEmpty();
    if (hasChanges || options.force || options.interactiveInstall) {
        const auto prev = state["latestReport"].toObject();
        if (!prev.isEmpty()) {
            auto history = state["history"].toArray();
            history.prepend(prev);
            state["history"] = history;
        }
        state["latestReport"] = report;
    }

    QString saveErr;
    if (!writeState(paths, state, saveErr))
        return {{"ok", false}, {"error", saveErr}, {"report", report}};

    applyLock.reset();
    reconcileLock.reset();

    if (options.notify && (!restored.isEmpty() || !attention.isEmpty())) {
        if (!attention.isEmpty()) {
            if (paths.rootPrefix.isEmpty() && !paths.executable.isEmpty() && QFileInfo::exists(paths.executable)) {
                QProcess::startDetached(paths.executable, {"settings-reconcile", "--prompt-notification"});
            } else {
                const auto summary = requiresInstall
                    ? QObject::tr("Bowerbird: Protected packages need reinstallation")
                    : QObject::tr("Bowerbird: Desktop choices need attention");
                const auto body = attention.first().toObject()["message"].toString();
                runner("notify-send", {"-a", "Bowerbird", "-i", "westfarthing-bowerbird", summary, body});
            }
        } else {
            runner("notify-send", {
                "-a", "Bowerbird", "-i", "westfarthing-bowerbird",
                QObject::tr("Bowerbird restored your desktop choices"),
                QObject::tr("Restored %1 protected setting(s) after the update.").arg(restored.size())
            });
        }
    }

    return {{"ok", true}, {"report", report}};
}

int DesktopPreservation::runInteractiveInstall(const Paths &paths, const Runner &runner) {
    QTextStream out(stdout);
    QTextStream err(stderr);
    ReconcileOptions dryOpts;
    dryOpts.dryRun = true;
    dryOpts.force = true;
    dryOpts.trigger = "terminal-install";
    const auto dry = reconcile(paths, runner, dryOpts);
    if (!dry["ok"].toBool()) {
        err << dry["error"].toString() << '\n';
        return 1;
    }
    const auto report = dry["report"].toObject();
    QStringList pkgs;
    for (const auto &v : report["missingPackages"].toArray()) pkgs.append(v.toString());

    if (pkgs.isEmpty() && report["detected"].toArray().isEmpty()) {
        out << QObject::tr("All protected packages and desktop choices are already in place.") << '\n';
        return 0;
    }

    ReconcileOptions execOpts;
    execOpts.force = true;
    execOpts.interactiveInstall = true;
    execOpts.trigger = "terminal-install";

    // When using the real desktop runner on a TTY, forward terminal channels so sudo/pacman
    // can prompt and show live progress directly to the user.
    const bool useLiveTty = (!paths.executable.isEmpty() && QFileInfo(paths.executable).exists() && ::isatty(STDIN_FILENO));
    Runner effectiveRunner = runner;
    if (useLiveTty && paths.rootPrefix.isEmpty()) {
        effectiveRunner = [runner](const QString &program, const QStringList &args) -> Reply {
            if (program == "sudo") {
                QProcess p;
                p.setProcessChannelMode(QProcess::ForwardedChannels);
                p.start(program, args);
                if (!p.waitForStarted(5000)) return {false, {}, QObject::tr("Could not start %1.").arg(program)};
                p.waitForFinished(-1);
                return {p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0, {}, {}};
            }
            return runner(program, args);
        };
    }

    if (!pkgs.isEmpty()) {
        out << QObject::tr("Reinstalling protected repository package(s): %1").arg(pkgs.join(", ")) << '\n';
        out << QObject::tr("Replacement applications installed by Omarchy will remain installed.") << '\n';
        out.flush();
    }

    const auto result = reconcile(paths, effectiveRunner, execOpts);
    if (!result["ok"].toBool()) {
        err << result["error"].toString() << '\n';
        return 1;
    }
    const auto finalReport = result["report"].toObject();
    for (const auto &v : finalReport["restored"].toArray())
        out << "  + " << v.toObject()["detail"].toString() << '\n';
    for (const auto &v : finalReport["attention"].toArray())
        err << "  ! " << v.toObject()["message"].toString() << '\n';
    return finalReport["attention"].toArray().isEmpty() ? 0 : 1;
}

int DesktopPreservation::runInteractiveConflictReplace(const Paths &paths, const Runner &runner,
                                                       const QString &protectedPkg, const QString &conflictingPkg) {
    QTextStream out(stdout);
    QTextStream err(stderr);
    if (!validPackageName(protectedPkg) || !validPackageName(conflictingPkg) || protectedPkg == conflictingPkg) {
        err << QObject::tr("Invalid package conflict parameters.") << '\n';
        return 2;
    }

    QString stateErr;
    const auto state = readState(paths, stateErr);
    const auto attention = state["latestReport"].toObject()["attention"].toArray();
    bool authorizedPair = false;
    for (const auto &v : attention) {
        const auto o = v.toObject();
        if (o["target"].toString() == protectedPkg
            && o["conflictingPackage"].toString() == conflictingPkg
            && o["canReplaceInTerminal"].toBool()) {
            authorizedPair = true;
            break;
        }
    }
    if (!authorizedPair) {
        err << QObject::tr("No matching package conflict record was found for %1 and %2.").arg(protectedPkg, conflictingPkg) << '\n';
        return 1;
    }

    out << QObject::tr("Replacing conflicting package %1 with protected package %2…").arg(conflictingPkg, protectedPkg) << '\n';
    out << QObject::tr("Review pacman's dependency prompt carefully before confirming.") << '\n';
    out.flush();

    const bool useLiveTty = (paths.rootPrefix.isEmpty() && ::isatty(STDIN_FILENO));
    auto invokeSudo = [&](const QStringList &sudoArgs) -> Reply {
        if (useLiveTty) {
            QProcess p;
            p.setProcessChannelMode(QProcess::ForwardedChannels);
            p.start("sudo", sudoArgs);
            if (!p.waitForStarted(5000)) return {false, {}, QObject::tr("Could not start sudo.")};
            p.waitForFinished(-1);
            return {p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0, {}, {}};
        }
        return runner("sudo", sudoArgs);
    };

    const auto dropReply = invokeSudo({"pacman", "-R", "--", conflictingPkg});
    if (!dropReply.ok) {
        err << QObject::tr("Conflicting package %1 was not removed; %2 was not installed.").arg(conflictingPkg, protectedPkg) << '\n';
        return 1;
    }

    const auto addReply = invokeSudo({"pacman", "-S", "--needed", "--", protectedPkg});
    if (!addReply.ok) {
        err << QObject::tr("Removed %1, but installing %2 did not complete.").arg(conflictingPkg, protectedPkg) << '\n';
    }

    ReconcileOptions opts;
    opts.force = true;
    opts.trigger = "conflict-resolved";
    const auto result = reconcile(paths, runner, opts);
    if (!result["ok"].toBool()) {
        err << result["error"].toString() << '\n';
        return 1;
    }
    const auto finalReport = result["report"].toObject();
    for (const auto &v : finalReport["restored"].toArray())
        out << "  + " << v.toObject()["detail"].toString() << '\n';
    for (const auto &v : finalReport["attention"].toArray())
        err << "  ! " << v.toObject()["message"].toString() << '\n';
    return (addReply.ok && finalReport["attention"].toArray().isEmpty()) ? 0 : 1;
}

int DesktopPreservation::runNotificationPrompt(const Paths &paths, const Runner &runner) {
    QString err;
    const auto state = readState(paths, err);
    const auto report = state["latestReport"].toObject();
    const auto attention = report["attention"].toArray();
    if (attention.isEmpty()) return 0;

    const bool requiresInstall = report["requiresInstall"].toBool();
    QStringList args{"-a", "Bowerbird", "-i", "westfarthing-bowerbird"};
    if (requiresInstall) {
        args << "-A" << ("install=" + QObject::tr("Reinstall in terminal…"))
             << "-A" << ("open=" + QObject::tr("Open Bowerbird"))
             << QObject::tr("Bowerbird: Protected packages need reinstallation")
             << attention.first().toObject()["message"].toString();
    } else {
        args << "-A" << ("open=" + QObject::tr("Open Bowerbird"))
             << QObject::tr("Bowerbird: Desktop choices need attention")
             << attention.first().toObject()["message"].toString();
    }
    const auto reply = runner("notify-send", args);
    const auto choice = QString::fromUtf8(reply.output).trimmed();
    if (choice == "install" && !paths.executable.isEmpty())
        QProcess::startDetached("xdg-terminal-exec", {"--", paths.executable, "settings-reconcile", "--install-missing"});
    else if (choice == "open" && !paths.executable.isEmpty())
        QProcess::startDetached(paths.executable, {"--settings"});
    return 0;
}

QStringList DesktopPreservation::reviewDiff(const QJsonObject &before, const QJsonObject &after) {
    QStringList lines;
    const auto b = before.isEmpty() ? defaultPolicy() : before;
    const auto a = after.isEmpty() ? defaultPolicy() : after;
    if (b == a) return lines;

    if (b["enabled"].toBool() != a["enabled"].toBool()) {
        lines.append(a["enabled"].toBool()
            ? QObject::tr("Preserve desktop choices across updates: Enabled")
            : QObject::tr("Preserve desktop choices across updates: Disabled"));
    }

    const auto bDefs = b["protectedDefaults"].toObject();
    const auto aDefs = a["protectedDefaults"].toObject();
    for (const auto &role : supportedRoles()) {
        const auto oldEntry = bDefs.value(role).toObject();
        const auto newEntry = aDefs.value(role).toObject();
        if (oldEntry == newEntry) continue;
        if (newEntry.isEmpty()) {
            lines.append(QObject::tr("Stop preserving default for %1 (%2)")
                .arg(roleLabel(role), oldEntry["label"].toString()));
        } else {
            const auto pkg = newEntry["package"].toObject();
            const auto badge = pkg["source"].toString() == "repo"
                ? (pkg["repository"].toString().isEmpty() ? pkg["name"].toString() : pkg["repository"].toString() + "/" + pkg["name"].toString())
                : QObject::tr("default only");
            lines.append(QObject::tr("Preserve %1 across updates: %2 [%3]")
                .arg(roleLabel(role), newEntry["label"].toString(), badge));
        }
    }

    const bool oldSc = b["protectedSettings"].toObject()["filesShortcut"].toBool();
    const bool newSc = a["protectedSettings"].toObject()["filesShortcut"].toBool();
    if (oldSc != newSc) {
        lines.append(newSc
            ? QObject::tr("Preserve Super+Shift+F folder shortcut across updates: Enabled")
            : QObject::tr("Preserve Super+Shift+F folder shortcut across updates: Disabled"));
    }

    QMap<QString, QString> oldPkgs, newPkgs;
    for (const auto &v : b["protectedPackages"].toArray()) {
        const auto o = v.toObject();
        oldPkgs.insert(o["name"].toString(), o["label"].toString());
    }
    for (const auto &v : a["protectedPackages"].toArray()) {
        const auto o = v.toObject();
        newPkgs.insert(o["name"].toString(), o["label"].toString());
    }
    for (auto it = newPkgs.begin(); it != newPkgs.end(); ++it) {
        if (!oldPkgs.contains(it.key()))
            lines.append(QObject::tr("Keep package installed across updates: %1 (%2)").arg(it.value(), it.key()));
    }
    for (auto it = oldPkgs.begin(); it != oldPkgs.end(); ++it) {
        if (!newPkgs.contains(it.key()))
            lines.append(QObject::tr("Stop protecting package across updates: %1 (%2)").arg(it.value(), it.key()));
    }
    return lines;
}
