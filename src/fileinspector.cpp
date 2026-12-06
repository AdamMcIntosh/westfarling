#include "fileinspector.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSet>
#include <memory>
#include <algorithm>
#include <QMap>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <dirent.h>
#include <pwd.h>

namespace {
struct Fd {
    int value;
    explicit Fd(int n) : value(n) {}
    ~Fd() { if (value >= 0) ::close(value); }
    Fd(const Fd &) = delete;
    Fd &operator=(const Fd &) = delete;
};
QByteArray readAt(int directory, const char *name, int limit, bool &failed) {
    Fd fd(::openat(directory, name, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK));
    if (fd.value < 0) { failed = true; return {}; }
    QFile file;
    if (!file.open(fd.value, QIODevice::ReadOnly)) { failed = true; return {}; }
    const auto data = file.read(limit + 1);
    if (data.size() > limit || file.error() != QFileDevice::NoError) { failed = true; return {}; }
    return data;
}
QString linkAt(int directory, const QByteArray &name, bool &restricted) {
    QByteArray buffer(8192, '\0');
    const auto count = ::readlinkat(directory, name.constData(), buffer.data(), size_t(buffer.size()));
    if (count < 0) { if (errno != ENOENT && errno != ESRCH) restricted = true; return {}; }
    if (count == buffer.size()) { restricted = true; return {}; }
    buffer.resize(count);
    return QFile::decodeName(buffer);
}
QString startTime(const QByteArray &stat) {
    const auto end = stat.lastIndexOf(')');
    if (end < 0) return {};
    const auto fields = stat.mid(end + 2).simplified().split(' ');
    if (fields.size() <= 19) return {};
    bool ok = false; fields[19].toULongLong(&ok);
    return ok ? QString::fromLatin1(fields[19]) : QString();
}
QString owner(uint uid) {
    struct passwd entry{}, *result = nullptr;
    QByteArray buffer(16384, '\0');
    if (::getpwuid_r(uid, &entry, buffer.data(), size_t(buffer.size()), &result) == 0 && result)
        return QString::fromLocal8Bit(entry.pw_name);
    return QString::number(uid);
}
bool beneath(QString path, const QString &directory) {
    if (path.endsWith(" (deleted)")) path.chop(10);
    return path == directory || path.startsWith(directory == "/" ? directory : directory + "/");
}
}

FileInspector::~FileInspector() { m_cancel = true; if (m_thread) { m_thread->wait(); delete m_thread; } }
void FileInspector::clear() { if (!busy()) { m_rows.clear(); m_summary.clear(); m_message.clear(); emit changed(); } }
void FileInspector::reportError(const QString &error) { m_message = error; emit changed(); }
void FileInspector::inspect(const QUrl &target) {
    if (busy()) return;
    clear(); m_cancel = false;
    auto result = std::make_shared<QJsonObject>();
    auto locker = std::make_shared<QEventLoopLocker>();
    const auto root = m_procRoot;
    m_thread = QThread::create([this, target, root, result, locker] { *result = scan(target, m_cancel, root); });
    connect(m_thread, &QThread::finished, this, [this, result, locker] {
        auto *thread = m_thread; m_thread = nullptr; thread->deleteLater();
        m_rows = result->value("processes").toArray().toVariantList();
        m_message = result->value("error").toString();
        m_summary = result->toVariantMap(); m_summary.remove("processes");
        emit changed();
    });
    m_thread->start(); emit changed();
}

QJsonObject FileInspector::scan(const QUrl &url, const std::atomic_bool &cancel, const QString &procRoot) {
    QJsonObject result{{"processes", QJsonArray{}}, {"error", ""}, {"scanned", 0}, {"unavailable", 0}, {"changed", 0},
                       {"limited", false}, {"cancelled", false}, {"timestamp", QDateTime::currentDateTime().toString(Qt::ISODate)}};
    struct stat target{};
    if (!url.isLocalFile() || ::stat(QFile::encodeName(url.toLocalFile()).constData(), &target) || (!S_ISREG(target.st_mode) && !S_ISDIR(target.st_mode))) {
        result["error"] = tr("Choose an existing local file or folder."); return result;
    }
    const QString path = QFileInfo(url.toLocalFile()).canonicalFilePath();
    const bool directory = S_ISDIR(target.st_mode);
    result["target"] = path; result["directory"] = directory;
    Fd proc(::open(QFile::encodeName(procRoot).constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
    if (proc.value < 0) { result["error"] = tr("Cannot read process information."); return result; }
    DIR *listing = ::fdopendir(::dup(proc.value));
    if (!listing) { result["error"] = tr("Cannot read process information."); return result; }
    bool namespaceUnavailable = false;
    const auto ownNamespace = linkAt(proc.value, "self/ns/mnt", namespaceUnavailable);
    QJsonArray processes;
    int scanned = 0, unavailable = 0, changed = 0, descriptors = 0;
    bool limited = false;
    QMap<uint, QString> owners;
    static const QRegularExpression mapLine("^[0-9a-fA-F]+-[0-9a-fA-F]+\\s+\\S+\\s+[0-9a-fA-F]+\\s+([0-9a-fA-F]+):([0-9a-fA-F]+)\\s+([0-9]+)(?:\\s+(.*))?$");
    for (;;) {
        errno = 0;
        auto *item = ::readdir(listing);
        if (!item) { if (errno) result["error"] = tr("Cannot read process information."); break; }
        if (cancel) break;
        const QByteArray pidName(item->d_name);
        bool numeric = false; const auto pid = pidName.toInt(&numeric);
        if (!numeric || pid <= 0) continue;
        if (scanned >= 100000 || descriptors >= 200000 || processes.size() >= 2000) { limited = true; break; }
        ++scanned;
        Fd process(::openat(proc.value, pidName.constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
        if (process.value < 0) { if (errno == ENOENT || errno == ESRCH) ++changed; else ++unavailable; continue; }
        bool restricted = false;
        const auto before = readAt(process.value, "stat", 65536, restricted);
        const auto identity = startTime(before);
        if (identity.isEmpty()) { if (::faccessat(proc.value, pidName.constData(), F_OK, 0)) ++changed; else ++unavailable; continue; }
        const int beginName = before.indexOf('('), endName = before.lastIndexOf(')');
        const QString name = QString::fromUtf8(before.mid(beginName + 1, endName - beginName - 1));
        struct stat processStat{};
        ::fstat(process.value, &processStat);
        uint uid = processStat.st_uid;
        const auto status = readAt(process.value, "status", 65536, restricted);
        for (const auto &line : status.split('\n')) if (line.startsWith("Uid:")) {
            const auto parts = line.mid(4).simplified().split(' '); bool ok = false;
            const auto value = parts.value(0).toUInt(&ok); if (ok) uid = value;
        }
        if (!owners.contains(uid)) owners[uid] = owner(uid);
        bool sameNamespace = true;
        if (directory) {
            const auto ns = linkAt(process.value, "ns/mnt", restricted);
            sameNamespace = !ownNamespace.isEmpty() && ns == ownNamespace;
            if (!sameNamespace) restricted = true;
        }
        QJsonArray uses;
        QSet<QString> seen;
        auto add = [&](const QString &kind, const QString &entryPath, const QString &handle) {
            const QString key = kind + '\n' + entryPath + '\n' + handle;
            if (seen.contains(key)) return;
            seen.insert(key);
            if (uses.size() >= 64) { limited = true; return; }
            uses.append(QJsonObject{{"kind", kind}, {"path", entryPath}, {"handle", handle}});
        };
        auto inspectLink = [&](int base, const QByteArray &entry, const QString &kind, const QString &handle) {
            struct stat st{};
            if (::fstatat(base, entry.constData(), &st, 0)) {
                if (errno != ENOENT && errno != ESRCH) restricted = true;
                return;
            }
            const auto entryPath = linkAt(base, entry, restricted);
            struct stat check{};
            if (::fstatat(base, entry.constData(), &check, 0) || check.st_dev != st.st_dev || check.st_ino != st.st_ino) {
                restricted = true; return;
            }
            if ((st.st_dev == target.st_dev && st.st_ino == target.st_ino) ||
                (directory && sameNamespace && entryPath.startsWith('/') && beneath(entryPath, path)))
                add(kind, entryPath, handle);
        };
        Fd fds(::openat(process.value, "fd", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
        DIR *fdList = fds.value >= 0 ? ::fdopendir(::dup(fds.value)) : nullptr;
        if (!fdList) restricted = true;
        else {
            int count = 0;
            for (;;) {
                errno = 0;
                auto *fd = ::readdir(fdList);
                if (!fd) { if (errno) restricted = true; break; }
                if (cancel) break;
                const QByteArray number(fd->d_name); bool valid = false; number.toInt(&valid);
                if (!valid) continue;
                if (++count > 4096 || ++descriptors > 200000) { limited = true; break; }
                inspectLink(fds.value, number, "fd", QString::fromLatin1(number));
            }
            ::closedir(fdList);
        }
        inspectLink(process.value, "cwd", "cwd", "");
        inspectLink(process.value, "exe", "exe", "");
        const auto maps = readAt(process.value, "maps", 4 * 1024 * 1024, restricted);
        for (const auto &line : maps.split('\n')) {
            if (cancel) break;
            if (line.isEmpty()) continue;
            const auto match = mapLine.match(QString::fromUtf8(line));
            if (!match.hasMatch()) { restricted = true; continue; }
            bool valid = false;
            const auto inode = match.captured(3).toULongLong(&valid);
            if (!valid || inode == 0) continue;
            const auto device = ::makedev(match.captured(1).toUInt(nullptr, 16), match.captured(2).toUInt(nullptr, 16));
            auto mappedPath = match.captured(4); mappedPath.replace("\\012", "\n");
            if ((device == target.st_dev && inode == target.st_ino) ||
                (directory && sameNamespace && mappedPath.startsWith('/') && beneath(mappedPath, path)))
                add("map", mappedPath, "");
        }
        bool gone = false;
        const auto after = readAt(process.value, "stat", 65536, gone);
        if (gone || startTime(after) != identity) { ++changed; continue; }
        if (restricted) ++unavailable;
        if (!uses.isEmpty()) processes.append(QJsonObject{{"pid", pid}, {"name", name}, {"uid", double(uid)},
            {"owner", owners[uid]}, {"startTime", identity}, {"partial", restricted}, {"uses", uses}});
    }
    ::closedir(listing);
    struct stat finalTarget{};
    if (::stat(QFile::encodeName(url.toLocalFile()).constData(), &finalTarget) || finalTarget.st_dev != target.st_dev || finalTarget.st_ino != target.st_ino) {
        result["error"] = tr("The selected path changed during inspection. Select it again and refresh."); processes = {};
    }
    // Stable ordering makes refreshes easy to compare.
    auto sorted = processes.toVariantList();
    std::sort(sorted.begin(), sorted.end(), [](const QVariant &a, const QVariant &b) { return a.toMap()["pid"].toInt() < b.toMap()["pid"].toInt(); });
    result["processes"] = QJsonArray::fromVariantList(sorted);
    result["scanned"] = scanned; result["unavailable"] = unavailable; result["changed"] = changed;
    result["limited"] = limited; result["cancelled"] = bool(cancel);
    result["timestamp"] = QDateTime::currentDateTime().toString(Qt::ISODate);
    return result;
}
