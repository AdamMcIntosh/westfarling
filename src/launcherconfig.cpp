#include "launcherconfig.h"
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QUuid>
#include <QObject>
#include <algorithm>

namespace {
bool idValid(const QString &id) { return QRegularExpression("^[A-Za-z0-9_.-]{1,240}\\.desktop\\z").match(id).hasMatch(); }
bool protectedId(const QString &id) { return QStringList{"westfarthing.desktop", "westfarthing-ost-in-edhil.desktop", "westfarthing-strata.desktop"}.contains(id); }
QByteArray bytes(const QString &path) {
    QFile f(path); if (!f.open(QIODevice::ReadOnly) || f.size() > 1024 * 1024) return {}; return f.readAll();
}
QString hash(const QByteArray &b) { return QString::fromLatin1(QCryptographicHash::hash(b, QCryptographicHash::Sha256).toHex()); }
QMap<QString,QString> fields(const QByteArray &b) {
    QMap<QString,QString> out; bool group = false;
    for (const auto &line : QString::fromUtf8(b).split('\n')) {
        if (line.trimmed().startsWith('[')) { group = line.trimmed() == "[Desktop Entry]"; continue; }
        if (!group || line.trimmed().startsWith('#')) continue;
        const auto equals = line.indexOf('='); if (equals > 0) out[line.left(equals).trimmed()] = line.mid(equals + 1).trimmed();
    }
    return out;
}
QByteArray visibilityBytes(const QByteArray &original, bool shown) {
    QByteArray result; bool group = false;
    for (const auto &line : original.split('\n')) {
        if (line.trimmed().startsWith('[')) {
            group = line.trimmed() == "[Desktop Entry]";
            result += line + '\n';
            if (group) result += QByteArray("NoDisplay=") + (shown ? "false\nHidden=false\n" : "true\n") + "X-Westfarthing-Visibility=true\n";
            continue;
        }
        const auto key = line.left(line.indexOf('=')).trimmed();
        if (group && (key == "NoDisplay" || key == "Hidden" || key == "X-Westfarthing-Visibility")) continue;
        result += line + '\n';
    }
    return result;
}
bool save(const QString &path, const QByteArray &data, QString &error) {
    if (QFileInfo(path).isSymLink()) { error = QObject::tr("Refusing to replace a symlinked launcher."); return false; }
    QSaveFile f(path); f.setDirectWriteFallback(false);
    if (!QDir().mkpath(QFileInfo(path).absolutePath()) || !f.open(QIODevice::WriteOnly) || f.write(data) != data.size() || !f.commit()) {
        error = QObject::tr("Could not save launcher %1.").arg(path); return false;
    }
    return true;
}
QString quoted(QString value) {
    value.replace('%', "%%");
    value.replace('\\', "\\\\"); value.replace('"', "\\\""); value.replace('`', "\\`"); value.replace('$', "\\$");
    value = '"' + value + '"';
    value.replace('\\', "\\\\");
    return value;
}
}
QJsonArray LauncherConfig::list(const QString &userApps, const QStringList &roots) {
    QJsonArray result; QSet<QString> seen; auto directories = roots; directories.prepend(userApps);
    int count = 0;
    for (const auto &root : directories) {
        QDirIterator it(root, {"*.desktop"}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext() && ++count < 10000) {
            const auto path = it.next(); auto id = QDir(root).relativeFilePath(path); id.replace('/', '-');
            if (!idValid(id) || seen.contains(id)) continue;
            seen.insert(id);
            const auto data = bytes(path); const auto f = fields(data);
            if (f.value("Type") != "Application" || (f.value("Exec").isEmpty() && f.value("DBusActivatable") != "true")) continue;
            const bool shown = f.value("NoDisplay") != "true" && f.value("Hidden") != "true";
            const bool available = f.value("TryExec").isEmpty() || !QStandardPaths::findExecutable(f.value("TryExec")).isEmpty();
            result.append(QJsonObject{{"id", id}, {"name", f.value("Name", id)}, {"path", path}, {"shown", shown},
                {"available", available}, {"protected", protectedId(id)}, {"restricted", !f.value("OnlyShowIn").isEmpty() || !f.value("NotShowIn").isEmpty()}, {"hash", hash(data)}});
        }
    }
    QList<QJsonObject> sorted;
    for (const auto &value : result) sorted.append(value.toObject());
    std::sort(sorted.begin(), sorted.end(), [](const auto &a, const auto &b) { return a["name"].toString().toCaseFolded() < b["name"].toString().toCaseFolded(); });
    result = {}; for (const auto &item : sorted) result.append(item);
    return result;
}
QJsonArray LauncherConfig::plan(const QString &userApps, const QStringList &roots, const QJsonObject &visibility, QString &error) {
    QJsonArray result; const auto catalog = list(userApps, roots);
    if (visibility.size() > 10000) { error = QObject::tr("Too many launcher changes."); return {}; }
    for (auto i = visibility.begin(); i != visibility.end(); ++i) {
        if (!idValid(i.key()) || !i.value().isBool() || protectedId(i.key())) { error = QObject::tr("Invalid or protected launcher: %1.").arg(i.key()); return {}; }
        QJsonObject item;
        for (const auto &v : catalog) if (v.toObject()["id"] == i.key()) { item = v.toObject(); break; }
        if (item.isEmpty()) { error = QObject::tr("Launcher is not installed: %1.").arg(i.key()); return {}; }
        if (item["shown"] == i.value()) continue;
        const auto path = userApps + "/" + i.key();
        if (QFileInfo(path).isSymLink()) { error = QObject::tr("Refusing to replace a symlinked launcher."); return {}; }
        const auto source = item["path"].toString();
        result.append(QJsonObject{{"id", i.key()}, {"shown", i.value()}, {"existed", QFileInfo::exists(path)},
            {"before", QString::fromLatin1(bytes(path).toBase64())}, {"source", source}, {"sourceHash", item["hash"]},
            {"after", QString::fromLatin1(visibilityBytes(bytes(source), i.value().toBool()).toBase64())}});
    }
    return result;
}
bool LauncherConfig::matches(const QString &userApps, const QJsonArray &plan, bool after) {
    for (const auto &v : plan) {
        const auto o = v.toObject(); const auto id = o["id"].toString(); if (!idValid(id)) return false;
        const auto path = userApps + "/" + id;
        if (QFileInfo(path).isSymLink()) return false;
        const bool exists = after || o["existed"].toBool();
        if (QFileInfo::exists(path) != exists || (exists && bytes(path) != QByteArray::fromBase64(o[after ? "after" : "before"].toString().toLatin1()))) return false;
        if (!after && hash(bytes(o["source"].toString())) != o["sourceHash"].toString()) return false;
    }
    return true;
}
bool LauncherConfig::apply(const QString &userApps, const QJsonArray &plan, bool restore, QString &error) {
    // Preflight the whole batch before the first write; allow a failed partial apply
    // to restore entries that still equal either their before or after bytes.
    for (const auto &v : plan) {
        const auto o = v.toObject(); const auto id = o["id"].toString();
        if (!idValid(id) || protectedId(id)) { error = QObject::tr("Invalid or protected launcher: %1.").arg(id); return false; }
        if (!matches(userApps, QJsonArray{o}, false) && (!restore || !matches(userApps, QJsonArray{o}, true))) {
            error = QObject::tr("Launcher changed since review: %1.").arg(id); return false;
        }
    }
    for (const auto &v : plan) {
        const auto o = v.toObject(); const auto path = userApps + "/" + o["id"].toString();
        if (restore && !o["existed"].toBool()) {
            if (QFileInfo::exists(path) && !QFile::remove(path)) { error = QObject::tr("Could not remove the launcher override."); return false; }
        } else if (!save(path, QByteArray::fromBase64(o[restore ? "before" : "after"].toString().toLatin1()), error)) return false;
    }
    return true;
}
bool LauncherConfig::create(const QString &userApps, const QString &name, const QString &program, const QString &arguments, bool terminal, QString &error) {
    const auto control = QRegularExpression("[\\x00-\\x1f\\x7f]");
    if (name.trimmed().isEmpty() || name.size() > 120 || control.match(name).hasMatch() || program.contains('=') || control.match(program).hasMatch() || arguments.size() > 4096 || control.match(arguments).hasMatch()) {
        error = QObject::tr("Use a name and a valid executable without control characters."); return false;
    }
    const auto executable = QStandardPaths::findExecutable(program);
    if (executable.isEmpty()) { error = QObject::tr("The executable was not found. Install the application first."); return false; }
    QStringList command{quoted(executable)};
    for (const auto &arg : QProcess::splitCommand(arguments)) command.append(quoted(arg));
    auto escapedName = name.trimmed(); escapedName.replace('\\', "\\\\");
    const auto data = QString("[Desktop Entry]\nType=Application\nName=%1\nExec=%2\nIcon=application-x-executable\nTerminal=%3\nCategories=Utility;\nX-Westfarthing-Custom=true\n").arg(escapedName, command.join(' '), terminal ? "true" : "false").toUtf8();
    return save(userApps + "/westfarthing-custom-" + QUuid::createUuid().toString(QUuid::WithoutBraces) + ".desktop", data, error);
}
