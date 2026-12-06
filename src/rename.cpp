#include "rename.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QUuid>
#include <QEventLoopLocker>
#include <memory>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <linux/fs.h>

namespace {
QString fingerprint(const QString &path, bool directory = false) {
    struct stat s{};
    if (::lstat(QFile::encodeName(path).constData(), &s) != 0) return {};
    if (directory) return S_ISDIR(s.st_mode) ? QString::number(s.st_dev) + ":" + QString::number(s.st_ino) : QString();
    // Reject hard links so recovery cannot mistake a second name for our file.
    if (!S_ISREG(s.st_mode) || s.st_nlink != 1) return {};
    return QString::number(s.st_dev) + ":" + QString::number(s.st_ino) + ":" + QString::number(s.st_size)
        + ":" + QString::number(s.st_mtim.tv_sec) + ":" + QString::number(s.st_mtim.tv_nsec);
}
bool exists(const QString &path) {
    struct stat s{};
    return ::lstat(QFile::encodeName(path).constData(), &s) == 0 || errno != ENOENT;
}
bool syncDirectory(const QString &path) {
    const int fd = ::open(QFile::encodeName(path).constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0) return false;
    const bool ok = ::fsync(fd) == 0;
    ::close(fd);
    return ok;
}
QJsonObject readJournal(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}
bool saveJournal(const QString &path, const QJsonArray &entries, bool completed) {
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    const auto data = QJsonDocument(QJsonObject{{"version", 1}, {"completed", completed}, {"entries", entries}}).toJson();
    if (!file.open(QIODevice::WriteOnly)) return false;
    file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    return file.write(data) == data.size() && ::fsync(file.handle()) == 0 && file.commit()
        && syncDirectory(QFileInfo(path).absolutePath());
}
// Never use QFile::rename: its copy fallback would change recovery identities.
QString move(const QJsonObject &entry, const QString &from, const QString &to) {
    const QString parent = QFileInfo(from).absolutePath();
    const int fd = ::open(QFile::encodeName(parent).constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
    if (fd < 0) return Rename::tr("Cannot open folder: %1").arg(parent);
    struct stat s{}, file{};
    const QString name = QFileInfo(from).fileName();
    bool valid = ::fstat(fd, &s) == 0
        && QString::number(s.st_dev) + ":" + QString::number(s.st_ino) == entry["parentId"].toString()
        && ::fstatat(fd, QFile::encodeName(name).constData(), &file, AT_SYMLINK_NOFOLLOW) == 0
        && fingerprint(from) == entry["identity"].toString();
    int result = -1;
    if (valid) result = ::syscall(SYS_renameat2, fd, QFile::encodeName(name).constData(),
        fd, QFile::encodeName(QFileInfo(to).fileName()).constData(), RENAME_NOREPLACE);
    const QString detail = QString::fromLocal8Bit(strerror(errno));
    const bool synced = result == 0 && ::fsync(fd) == 0;
    ::close(fd);
    if (!valid) return Rename::tr("File or folder changed: %1").arg(from);
    if (result != 0) return Rename::tr("Cannot rename %1: %2").arg(from, detail);
    if (!synced) return Rename::tr("Could not sync folder: %1. Keep the recovery record.").arg(parent);
    return {};
}
}

Rename::Rename(const QString &journal, QObject *parent) : QObject(parent),
    m_journal(journal.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/rename/journal.json" : journal) {
    m_rows = readJournal(m_journal)["entries"].toArray().toVariantList();
}
Rename::~Rename() {
    m_cancel = true;
    if (m_thread) { m_thread->wait(); delete m_thread; }
}
bool Rename::hasJournal() const { return exists(m_journal); }
bool Rename::completed() const { return readJournal(m_journal)["completed"].toBool(); }
void Rename::reportError(const QString &message) { m_message = message; emit changed(); }
void Rename::invalidate() { if (!busy()) { m_valid = false; m_rows.clear(); m_plan = {}; emit changed(); } }
void Rename::work(std::function<void()> task, std::function<void()> done) {
    m_cancel = false;
    auto locker = std::make_shared<QEventLoopLocker>();
    m_thread = QThread::create([task, locker] { task(); });
    connect(m_thread, &QThread::finished, this, [this, done, locker] {
        auto *thread = m_thread;
        m_thread = nullptr;
        thread->deleteLater();
        done();
        emit changed();
    });
    m_thread->start();
    emit changed();
}
QJsonArray Rename::plan(const QList<QUrl> &urls, const QString &find, const QString &replacement,
                      bool regex, bool matchCase, bool extension, QString &error, const std::atomic_bool *cancel) {
    error.clear();
    QJsonArray entries;
    if (urls.isEmpty() || find.isEmpty()) { error = tr("Select files and enter text to find."); return entries; }
    QRegularExpression expression(find, matchCase ? QRegularExpression::NoPatternOption : QRegularExpression::CaseInsensitiveOption);
    if (regex && !expression.isValid()) { error = tr("Invalid regular expression: %1").arg(expression.errorString()); return entries; }
    QSet<QString> sources, targets;
    for (const auto &url : urls) {
        if (cancel && *cancel) { error = tr("Preview canceled."); return {}; }
        if (!url.isLocalFile()) { error = tr("Only local regular files are supported."); return {}; }
        QFileInfo info(url.toLocalFile());
        const QString parent = info.dir().canonicalPath();
        const QString from = parent + "/" + info.fileName();
        const QString identity = fingerprint(from);
        if (parent.isEmpty() || identity.isEmpty()) { error = tr("Not a regular file, or has hard links: %1").arg(url.toLocalFile()); return {}; }
        if (sources.contains(from)) continue;
        sources.insert(from);
        QString name = info.fileName(), suffix;
        const auto dot = name.lastIndexOf('.');
        if (!extension && dot > 0) { suffix = name.mid(dot); name.truncate(dot); }
        if (regex) name.replace(expression, replacement);
        else name.replace(find, replacement, matchCase ? Qt::CaseSensitive : Qt::CaseInsensitive);
        name += suffix;
        QString issue;
        if (name.isEmpty() || name == "." || name == ".." || name.contains('/') || name.contains(QChar(0))
            || QFile::encodeName(name).size() > 255) issue = tr("Invalid filename");
        const QString to = parent + "/" + name;
        if (targets.contains(to)) issue = tr("Duplicate destination");
        targets.insert(to);
        entries.append(QJsonObject{{"from", from}, {"to", to}, {"identity", identity},
            {"parentId", fingerprint(parent, true)}, {"issue", issue}});
    }
    int changed = 0;
    for (int i = 0; i < entries.size(); ++i) {
        auto entry = entries[i].toObject();
        const QString to = entry["to"].toString();
        if (entry["from"] != entry["to"]) {
            ++changed;
            if (exists(to) && !sources.contains(to)) entry["issue"] = tr("Destination already exists");
        }
        if (!entry["issue"].toString().isEmpty()) error = tr("Resolve all conflicts before renaming.");
        entries[i] = entry;
    }
    if (!changed && error.isEmpty()) error = tr("No filenames would change.");
    return entries;
}
void Rename::preview(const QList<QUrl> &urls, const QString &find, const QString &replacement,
                     bool regex, bool matchCase, bool extension) {
    if (busy()) return;
    invalidate();
    auto result = std::make_shared<QJsonArray>();
    auto error = std::make_shared<QString>();
    work([=] { *result = plan(urls, find, replacement, regex, matchCase, extension, *error, &m_cancel); }, [=, this] {
        if (m_cancel) { *result = {}; *error = tr("Preview canceled."); }
        m_plan = *result;
        m_rows = result->toVariantList();
        m_message = *error;
        m_valid = error->isEmpty() && !result->isEmpty();
    });
}
QString Rename::execute(QJsonArray entries, const QString &journal, bool recovery, std::atomic_bool &cancel) {
    const QString folder = QFileInfo(journal).absolutePath();
    if (!QDir().mkpath(folder)) return tr("Cannot create recovery folder.");
    QLockFile lock(journal + ".lock");
    if (!lock.tryLock(0)) return tr("Another rename operation is using the recovery record.");
    if (recovery) {
        const auto saved = readJournal(journal);
        if (saved["version"].toInt() != 1 || !saved["entries"].isArray() || saved["entries"].toArray().isEmpty())
            return tr("Recovery record is unreadable. Keep it for manual recovery.");
        entries = saved["entries"].toArray();
    } else {
        if (exists(journal)) return tr("Undo or forget the previous batch before renaming again.");
        QJsonArray changed;
        for (auto value : entries) {
            auto entry = value.toObject();
            if (!entry["issue"].toString().isEmpty()) return tr("Resolve all conflicts before renaming.");
            if (entry["from"] == entry["to"]) continue;
            entry["temp"] = QFileInfo(entry["from"].toString()).absolutePath() + "/.westfarthing-" + QUuid::createUuid().toString(QUuid::Id128);
            changed.append(entry);
        }
        entries = changed;
        if (entries.isEmpty()) return tr("No filenames would change.");
    }
    // Preflight the entire batch before the first move. Retain identities and
    // recheck them at every move; never overwrite an unrelated destination.
    QStringList locations;
    QSet<QString> occupied;
    for (auto value : entries) {
        const auto entry = value.toObject();
        const QString from = entry["from"].toString(), to = entry["to"].toString(), temp = entry["temp"].toString();
        const QString parent = QFileInfo(from).absolutePath();
        if (!QDir::isAbsolutePath(from) || !QDir::isAbsolutePath(to) || !QDir::isAbsolutePath(temp)
            || QFileInfo(to).absolutePath() != parent || QFileInfo(temp).absolutePath() != parent
            || !QFileInfo(temp).fileName().startsWith(".westfarthing-") || from == to || from == temp || to == temp
            || fingerprint(parent, true) != entry["parentId"].toString() || entry["identity"].toString().isEmpty())
            return tr("Recovery paths or folders are invalid or changed.");
        QStringList found;
        for (const auto &path : (recovery ? QStringList{from, temp, to} : QStringList{from}))
            if (fingerprint(path) == entry["identity"].toString()) found.append(path);
        if (found.size() != 1 || occupied.contains(found.value(0))) return tr("File changed or missing: %1. No recovery files were overwritten.").arg(from);
        locations.append(found.first());
        occupied.insert(found.first());
    }
    QSet<QString> destinations, temps;
    for (auto value : entries) {
        const auto e = value.toObject();
        const QString dest = e[recovery ? "from" : "to"].toString(), temp = e["temp"].toString();
        if (destinations.contains(dest) || temps.contains(temp) || (exists(dest) && !occupied.contains(dest))
            || (exists(temp) && !occupied.contains(temp))) return tr("A destination is occupied. No files were overwritten.");
        destinations.insert(dest); temps.insert(temp);
    }
    if (!saveJournal(journal, entries, false)) return tr("Cannot save the recovery record. No further files were renamed.");
    for (int phase = 0; phase < 2; ++phase) {
        for (int i = 0; i < entries.size(); ++i) {
            if (cancel) return tr("Stopped. Use Undo / Recover to restore the batch.");
            const auto e = entries[i].toObject();
            const QString dest = e[phase == 0 ? "temp" : recovery ? "from" : "to"].toString();
            if (locations[i] == dest) continue;
            const QString error = move(e, locations[i], dest);
            if (!error.isEmpty()) return error;
            locations[i] = dest;
        }
    }
    if (recovery) {
        if (!QFile::remove(journal) || !syncDirectory(folder)) return tr("Files restored, but the recovery record could not be cleared.");
    } else if (!saveJournal(journal, entries, true)) return tr("Renamed, but final journal update failed. Keep the recovery record.");
    return {};
}
void Rename::apply() {
    if (!canApply()) return;
    auto error = std::make_shared<QString>();
    const auto entries = m_plan;
    m_valid = false;
    work([=, this] { *error = execute(entries, m_journal, false, m_cancel); }, [=, this] {
        m_message = error->isEmpty() ? tr("Renamed. Undo is available until you forget this batch.") : *error;
    });
}
void Rename::recover() {
    if (busy() || !hasJournal()) return;
    auto error = std::make_shared<QString>();
    m_valid = false;
    work([=, this] { *error = execute({}, m_journal, true, m_cancel); }, [=, this] {
        m_message = error->isEmpty() ? tr("Original names restored.") : *error;
        if (error->isEmpty()) { m_rows.clear(); m_plan = {}; }
    });
}
void Rename::forget() {
    if (busy()) return;
    QLockFile lock(m_journal + ".lock");
    if (!lock.tryLock(0) || !completed() || !QFile::remove(m_journal)) {
        reportError(tr("Cannot forget this batch. Recover unfinished work first.")); return;
    }
    syncDirectory(QFileInfo(m_journal).absolutePath());
    invalidate();
    reportError(tr("Undo record removed. Select files for a new batch."));
}
