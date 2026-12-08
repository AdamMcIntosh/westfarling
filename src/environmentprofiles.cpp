#include "environmentprofiles.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QProcess>
#include <QRegularExpression>
#include <QSet>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryFile>
#include <QUuid>
#include <unistd.h>

namespace {
constexpr int maxBytes = 65536;
bool validName(const QString &name) {
    return QRegularExpression(QStringLiteral("^[a-z0-9][a-z0-9-]{0,63}$")).match(name).hasMatch();
}
QByteArray readProfile(const QString &path) {
    if (!QFileInfo(path).isFile()) return {};
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > maxBytes) return {};
    return file.read(maxBytes + 1);
}
QVariantMap decode(const QByteArray &bytes) {
    const auto doc = QJsonDocument::fromJson(bytes);
    return doc.isObject() ? doc.object().toVariantMap() : QVariantMap();
}
bool writeNew(const QString &path, const QByteArray &bytes) {
    // Link a fully written private temporary file, so export never replaces a file.
    QTemporaryFile temp(QFileInfo(path).absolutePath() + "/.gecko-XXXXXX");
    if (!temp.open() || temp.write(bytes) != bytes.size() || !temp.flush()) return false;
    return ::link(QFile::encodeName(temp.fileName()).constData(), QFile::encodeName(path).constData()) == 0;
}
QStringList lines(const QString &value) { return value.split('\n'); }
}

EnvironmentProfiles::EnvironmentProfiles(QString store, QObject *parent) : QObject(parent), m_store(std::move(store)) {
    if (m_store.isEmpty()) m_store = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/westfarthing/gecko/profiles";
    newProfile();
    refresh();
}
void EnvironmentProfiles::refresh() {
    m_profiles.clear();
    const auto files = QDir(m_store).entryInfoList({"*.json"}, QDir::Files | QDir::NoSymLinks, QDir::Name);
    for (const auto &file : files) if (validName(file.completeBaseName())) m_profiles.append(file.completeBaseName());
}
bool EnvironmentProfiles::fail(const QString &message) { m_message = message; emit changed(); return false; }
void EnvironmentProfiles::reportError(const QString &message) { fail(message); }
void EnvironmentProfiles::setField(const QString &key, const QString &value) {
    if (key == "schema" || !m_draft.contains(key) || m_draft.value(key).toString() == value) return;
    m_draft[key] = value;
    m_prepared = false; m_review.clear(); m_message.clear(); emit changed();
}
void EnvironmentProfiles::newProfile() {
    m_draft = {{"schema", 1}, {"name", ""}, {"variables", ""}, {"program", ""}, {"arguments", ""}, {"directory", ""}};
    m_saved = m_draft; m_loadedName.clear(); m_loadedBytes.clear(); m_prepared = false; m_review.clear(); m_message.clear(); emit changed();
}
QString EnvironmentProfiles::validate(const QVariantMap &p) {
    const QStringList keys{"arguments", "directory", "name", "program", "schema", "variables"};
    if (p.keys() != keys || p.value("schema").toDouble() != 1 || (p.value("schema").metaType().id() != QMetaType::Int && p.value("schema").metaType().id() != QMetaType::LongLong && p.value("schema").metaType().id() != QMetaType::Double))
        return tr("Unsupported Gecko profile format.");
    for (const auto &key : keys) {
        if (key == "schema") continue;
        if (p.value(key).metaType().id() != QMetaType::QString || p.value(key).toString().contains(QChar::Null))
            return tr("Profile fields must be text without NUL characters.");
    }
    if (!validName(p.value("name").toString())) return tr("Use a profile name of 1–64 lowercase letters, digits, or hyphens.");
    if (QJsonDocument::fromVariant(p).toJson().size() > maxBytes) return tr("Profile exceeds the 64 KiB limit.");
    const QString program = p.value("program").toString();
    if (program.isEmpty() || program.contains('\n') || program.contains('\r')) return tr("Enter an executable name or absolute path.");
    const QString directory = p.value("directory").toString();
    if (!directory.isEmpty() && !QDir::isAbsolutePath(directory)) return tr("The working folder must be an absolute path.");
    QSet<QString> seen;
    for (const auto &line : lines(p.value("variables").toString())) {
        if (line.isEmpty()) continue;
        const bool unset = line.startsWith("unset ");
        const int equals = line.indexOf('=');
        const QString name = unset ? line.mid(6) : line.left(equals);
        if ((!unset && equals < 1) || !QRegularExpression("^[A-Za-z_][A-Za-z0-9_]*$").match(name).hasMatch())
            return tr("Use NAME=value or unset NAME, one variable per line.");
        if (seen.contains(name)) return tr("Each variable may appear only once: %1").arg(name);
        seen.insert(name);
    }
    if (seen.size() > 128 || lines(p.value("arguments").toString()).size() > 256) return tr("Use at most 128 variables and 256 argument lines.");
    return {};
}
QString EnvironmentProfiles::checkFile(const QString &path) {
    const auto bytes = readProfile(path);
    if (bytes.isEmpty()) return tr("Cannot read profile, or it exceeds 64 KiB.");
    return validate(decode(bytes));
}
bool EnvironmentProfiles::load(const QString &name) {
    if (!validName(name)) return fail(tr("Invalid profile name."));
    const QString path = m_store + '/' + name + ".json";
    if (QFileInfo(path).isSymLink()) return fail(tr("Profile links are not supported."));
    const auto bytes = readProfile(path); const auto profile = decode(bytes);
    const auto error = validate(profile);
    if (!error.isEmpty()) return fail(error);
    if (profile.value("name").toString() != name) return fail(tr("Profile name does not match its filename."));
    m_draft = profile; m_saved = profile; m_loadedBytes = bytes; m_loadedName = name;
    m_prepared = false; m_review.clear(); m_message.clear(); emit changed(); return true;
}
bool EnvironmentProfiles::save(const QString &name) {
    auto profile = m_draft; profile["name"] = name;
    const auto error = validate(profile); if (!error.isEmpty()) return fail(error);
    if (!QDir().mkpath(m_store)) return fail(tr("Cannot create the profile folder."));
    QLockFile lock(m_store + "/.lock"); if (!lock.tryLock(0)) return fail(tr("Another Gecko window is saving profiles."));
    const QString path = m_store + '/' + name + ".json";
    const QByteArray bytes = QJsonDocument::fromVariant(profile).toJson();
    if (name == m_loadedName) {
        if (QFileInfo(path).isSymLink() || readProfile(path) != m_loadedBytes) return fail(tr("Profile changed on disk. Reload it before saving."));
        QSaveFile file(path); file.setDirectWriteFallback(false);
        if (!file.open(QIODevice::WriteOnly) || !file.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
            || file.write(bytes) != bytes.size() || !file.commit()) return fail(tr("Cannot save profile."));
    } else if (!writeNew(path, bytes)) return fail(tr("Cannot create profile; that name may already exist."));
    m_draft = profile; m_saved = profile; m_loadedName = name; m_loadedBytes = bytes;
    m_prepared = false; m_review.clear(); refresh(); m_message = tr("Profile saved."); emit changed(); return true;
}
bool EnvironmentProfiles::saveCopy(const QString &name) {
    if (name == m_loadedName) return fail(tr("Cannot create profile; that name may already exist."));
    return save(name);
}
bool EnvironmentProfiles::remove(const QString &name) {
    if (!validName(name) || name != m_loadedName) return fail(tr("Load the saved profile before deleting it."));
    QLockFile lock(m_store + "/.lock"); if (!lock.tryLock(0)) return fail(tr("Another Gecko window is saving profiles."));
    const auto path = m_store + '/' + name + ".json";
    if (QFileInfo(path).isSymLink() || readProfile(path) != m_loadedBytes) return fail(tr("Profile changed on disk. Reload it before saving."));
    if (!QFile::remove(path)) return fail(tr("Cannot delete profile."));
    newProfile(); refresh(); m_message = tr("Profile deleted."); emit changed(); return true;
}
bool EnvironmentProfiles::importProfile(const QUrl &url) {
    if (!url.isLocalFile()) return fail(tr("Choose a local profile file."));
    const auto profile = decode(readProfile(url.toLocalFile())); const auto error = validate(profile);
    if (!error.isEmpty()) return fail(error);
    newProfile(); m_draft = profile; m_message = tr("Imported as a draft. Review it before saving or launching."); emit changed(); return true;
}
bool EnvironmentProfiles::exportProfile(const QUrl &folder) {
    const auto error = validate(m_draft); if (!error.isEmpty()) return fail(error);
    if (!folder.isLocalFile() || !QFileInfo(folder.toLocalFile()).isDir()) return fail(tr("Choose a local destination folder."));
    const auto path = QDir(folder.toLocalFile()).filePath(m_draft.value("name").toString() + "-" + QUuid::createUuid().toString(QUuid::Id128) + ".json");
    if (!writeNew(path, QJsonDocument::fromVariant(m_draft).toJson())) return fail(tr("Cannot export profile."));
    m_message = tr("Exported to %1").arg(path); emit changed(); return true;
}
bool EnvironmentProfiles::prepare(const QVariantMap &p, const QProcessEnvironment &base, QString *program,
                                  QStringList *arguments, QProcessEnvironment *environment, QString *error) {
    *error = validate(p); if (!error->isEmpty()) return false;
    *environment = base;
    for (const auto &line : lines(p.value("variables").toString())) {
        if (line.isEmpty()) continue;
        if (line.startsWith("unset ")) environment->remove(line.mid(6));
        else { const int split = line.indexOf('='); environment->insert(line.left(split), line.mid(split + 1)); }
    }
    const auto input = p.value("program").toString();
    *program = {};
    if (QDir::isAbsolutePath(input)) *program = input;
    else if (!input.contains('/')) {
        // Never search the current directory or relative PATH entries implicitly.
        for (const auto &dir : environment->value("PATH").split(':')) {
            if (!QDir::isAbsolutePath(dir)) continue;
            const QString candidate = QDir(dir).filePath(input);
            if (QFileInfo(candidate).isFile() && QFileInfo(candidate).isExecutable()) { *program = candidate; break; }
        }
    }
    if (program->isEmpty() || !QFileInfo(*program).isFile() || !QFileInfo(*program).isExecutable()) {
        *error = tr("Executable was not found in the profile's PATH. Use an installed executable or absolute path."); return false;
    }
    const auto directory = p.value("directory").toString();
    if (!directory.isEmpty() && !QFileInfo(directory).isDir()) { *error = tr("The working folder does not exist."); return false; }
    *arguments = p.value("arguments").toString().isEmpty() ? QStringList() : lines(p.value("arguments").toString());
    return true;
}
bool EnvironmentProfiles::preview() {
    m_prepared = false; m_review.clear(); QString error;
    if (!prepare(m_draft, QProcessEnvironment::systemEnvironment(), &m_program, &m_arguments, &m_environment, &error)) return fail(error);
    m_directory = m_draft.value("directory").toString();
    if (m_directory.isEmpty()) m_directory = QDir::homePath();
    // JSON quoting keeps spaces, newlines, empty values and literal shell syntax unambiguous.
    auto quoted = [](const QVariant &value) { const auto json = QString::fromUtf8(QJsonDocument::fromVariant(QVariantList{value}).toJson(QJsonDocument::Compact)); return json.mid(1, json.size() - 2); };
    QStringList changes;
    const auto base = QProcessEnvironment::systemEnvironment();
    for (const auto &line : lines(m_draft.value("variables").toString())) {
        if (line.isEmpty()) continue;
        if (line.startsWith("unset ")) changes << tr("Remove %1").arg(line.mid(6));
        else {
            const int split = line.indexOf('=');
            const auto name = line.left(split);
            changes << (base.contains(name) ? tr("Replace %1 with %2") : tr("Set %1 to %2")).arg(name, quoted(line.mid(split + 1)));
        }
    }
    m_review = tr("Executable: %1\nFolder: %2\nArguments: %3\n\nEnvironment changes:\n%4")
        .arg(quoted(m_program), quoted(m_directory), QString::fromUtf8(QJsonDocument::fromVariant(m_arguments).toJson(QJsonDocument::Compact)),
             changes.isEmpty() ? tr("No overrides; inherit Gecko's environment.") : changes.join('\n'));
    m_prepared = true; m_message.clear(); emit changed(); return true;
}
bool EnvironmentProfiles::launch() {
    if (!m_prepared) return fail(tr("Preview the launch again before continuing."));
    m_prepared = false;
    QProcess process;
    process.setProgram(m_program); process.setArguments(m_arguments); process.setWorkingDirectory(m_directory);
    process.setProcessEnvironment(m_environment);
    process.setStandardInputFile(QProcess::nullDevice()); process.setStandardOutputFile(QProcess::nullDevice()); process.setStandardErrorFile(QProcess::nullDevice());
    qint64 pid = 0;
    if (!process.startDetached(&pid)) return fail(tr("Could not start the process: %1").arg(process.errorString()));
    m_review.clear(); m_message = tr("Started process %1. Existing app windows may keep their original environment.").arg(pid); emit changed(); return true;
}
void EnvironmentProfiles::useTerminal() { setField("program", "xdg-terminal-exec"); setField("arguments", ""); }

void EnvironmentProfiles::setFolder(const QUrl &url) { if (url.isLocalFile()) setField("directory", url.toLocalFile()); else fail(tr("Choose a local destination folder.")); }
