#include "hostsfile.h"
#include <QObject>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStringDecoder>
#include <QTemporaryFile>
#include <QUuid>
#include <QSet>
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/xattr.h>
#include <unistd.h>

namespace {
struct Descriptor { int value = -1; ~Descriptor() { if (value >= 0) ::close(value); } };
QByteArray readFd(int fd) {
    if (::lseek(fd, 0, SEEK_SET) < 0) return {};
    QFile f; if (!f.open(fd, QIODevice::ReadOnly, QFileDevice::DontCloseHandle)) return {};
    return f.read(HostsFile::limit + 1);
}
bool sameFile(const struct stat &a, const struct stat &b) {
    return a.st_dev == b.st_dev && a.st_ino == b.st_ino && a.st_uid == b.st_uid && a.st_gid == b.st_gid
        && a.st_mode == b.st_mode && a.st_nlink == b.st_nlink;
}
bool attributes(int from, int to) {
    const auto size = ::flistxattr(from, nullptr, 0);
    if (size < 0) return errno == ENOTSUP;
    if (size > 65536) return false;
    QByteArray names(size, '\0');
    if (::flistxattr(from, names.data(), names.size()) != size) return false;
    for (const auto &name : names.split('\0')) {
        if (name.isEmpty()) continue;
        const auto length = ::fgetxattr(from, name.constData(), nullptr, 0);
        if (length < 0 || length > 65536) return false;
        QByteArray value(length, '\0');
        if (::fgetxattr(from, name.constData(), value.data(), value.size()) != length
            || ::fsetxattr(to, name.constData(), value.constData(), value.size(), 0) != 0) return false;
    }
    return true;
}
}

QByteArray HostsFile::digest(const QByteArray &bytes) { return QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex(); }
HostsFile::Check HostsFile::validate(const QByteArray &bytes) {
    Check result;
    if (bytes.size() > limit) { result.error = QObject::tr("Hosts files are limited to 1 MiB."); return result; }
    QStringDecoder decoder(QStringDecoder::Utf8); QString text = decoder(bytes);
    if (decoder.hasError() || text.contains(QChar::Null)) { result.error = QObject::tr("The hosts file must be valid UTF-8 without NUL characters."); return result; }
    for (const auto c : text) if ((c.unicode() < 32 && c != '\n' && c != '\r' && c != '\t') || c.unicode() == 127) {
        result.error = QObject::tr("The hosts file contains unsupported control characters."); return result;
    }
    text.replace("\r\n", "\n");
    if (text.contains('\r')) { result.error = QObject::tr("Unsupported line endings in the hosts file."); return result; }
    const auto lines = text.split('\n'); QSet<QString> pairs; bool localhost = false;
    const QRegularExpression label("^[A-Za-z0-9](?:[A-Za-z0-9-]{0,61}[A-Za-z0-9])?$");
    for (int i = 0; i < lines.size(); ++i) {
        if (lines[i].size() > 8192) { result.error = QObject::tr("Line %1 is too long.").arg(i + 1); return result; }
        const auto body = lines[i].section('#', 0, 0).trimmed();
        if (body.isEmpty()) continue;
        const auto parts = body.split(QRegularExpression("[ \\t]+"), Qt::SkipEmptyParts);
        unsigned char address[16];
        if (parts.size() < 2 || (::inet_pton(AF_INET, parts[0].toLatin1().constData(), address) != 1
            && ::inet_pton(AF_INET6, parts[0].toLatin1().constData(), address) != 1)) {
            result.error = QObject::tr("Line %1 needs an IPv4 or IPv6 address followed by a hostname.").arg(i + 1); return result;
        }
        for (int j = 1; j < parts.size(); ++j) {
            QString name = parts[j].toLower(); if (name.endsWith('.')) name.chop(1);
            bool valid = !name.isEmpty() && name.size() <= 253;
            for (const auto &part : name.split('.')) if (!label.match(part).hasMatch()) valid = false;
            if (!valid) { result.error = QObject::tr("Invalid hostname on line %1: %2").arg(i + 1).arg(parts[j]); return result; }
            const QString pair = parts[0] + ' ' + name;
            if (pairs.contains(pair) && result.warnings.size() < 20) result.warnings << QObject::tr("Repeated mapping on line %1: %2").arg(i + 1).arg(pair);
            pairs.insert(pair);
            if (name == "localhost" && (parts[0] == "127.0.0.1" || parts[0] == "::1")) localhost = true;
        }
        ++result.entries;
    }
    if (!localhost) result.warnings << QObject::tr("No standard localhost loopback mapping is present.");
    return result;
}
QByteArray HostsFile::read(const QString &path, QString *error) {
    Descriptor fd{::open(QFile::encodeName(path).constData(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC)};
    struct stat info{};
    if (fd.value < 0 || ::fstat(fd.value, &info) != 0 || !S_ISREG(info.st_mode) || info.st_nlink != 1 || info.st_size > limit) {
        *error = QObject::tr("Cannot read a regular hosts file without links within the size limit."); return {};
    }
    const auto bytes = readFd(fd.value);
    if (bytes.size() != info.st_size) { *error = QObject::tr("The hosts file changed while it was being read."); return {}; }
    error->clear(); return bytes;
}
QString HostsFile::diff(const QByteArray &before, const QByteArray &after) {
    auto oldLines = QString::fromUtf8(before).split('\n'), newLines = QString::fromUtf8(after).split('\n');
    int start = 0, end = 0;
    while (start < oldLines.size() && start < newLines.size() && oldLines[start] == newLines[start]) ++start;
    while (end < oldLines.size() - start && end < newLines.size() - start && oldLines[oldLines.size() - 1 - end] == newLines[newLines.size() - 1 - end]) ++end;
    QStringList result{QStringLiteral("--- /etc/hosts (before)"), QStringLiteral("+++ /etc/hosts (after)"),
        QString("@@ -%1,%2 +%1,%3 @@").arg(start + 1).arg(oldLines.size() - start - end).arg(newLines.size() - start - end)};
    for (int i = start; i < oldLines.size() - end; ++i) result << '-' + oldLines[i];
    for (int i = start; i < newLines.size() - end; ++i) result << '+' + newLines[i];
    return result.join('\n');
}
HostsFile::Reply HostsFile::replace(const QString &path, const QString &backupDirectory, const QByteArray &expectedHash, const QByteArray &content) {
    auto fail = [](const QString &error) { return Reply{false, error, {}}; };
    const auto check = validate(content); if (!check.error.isEmpty()) return fail(check.error);
    if (!QRegularExpression("^[0-9a-f]{64}$").match(QString::fromLatin1(expectedHash)).hasMatch()) return fail(QObject::tr("Invalid expected hosts fingerprint."));
    // The nearest existing parent must belong to this identity and must not
    // be a symlink or writable by another identity. This protects privileged backup publication.
    QString parent = QDir::cleanPath(backupDirectory);
    QStringList missing;
    while (!QFileInfo::exists(parent)) { missing.prepend(parent); const auto up = QFileInfo(parent).absolutePath(); if (up == parent) break; parent = up; }
    struct stat parentInfo{};
    if (::lstat(QFile::encodeName(parent).constData(), &parentInfo) != 0 || !S_ISDIR(parentInfo.st_mode)
        || parentInfo.st_uid != ::geteuid() || (parentInfo.st_mode & 0022)) return fail(QObject::tr("The backup folder is not safely owned."));
    for (const auto &dir : missing) if (::mkdir(QFile::encodeName(dir).constData(), 0700) != 0) return fail(QObject::tr("Cannot create the backup folder."));
    Descriptor backupDir{::open(QFile::encodeName(backupDirectory).constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)};
    Descriptor lock{backupDir.value < 0 ? -1 : ::openat(backupDir.value, ".lock", O_WRONLY | O_CREAT | O_NOFOLLOW | O_CLOEXEC, 0600)};
    if (lock.value < 0 || ::flock(lock.value, LOCK_EX | LOCK_NB) != 0) return fail(QObject::tr("Another hosts save is in progress."));
    Descriptor source{::open(QFile::encodeName(path).constData(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC)};
    struct stat initial{};
    if (source.value < 0 || ::fstat(source.value, &initial) != 0 || !S_ISREG(initial.st_mode) || initial.st_nlink != 1
        || initial.st_uid != ::geteuid() || initial.st_size > limit) return fail(QObject::tr("The hosts file must be a regular file owned by the saving user, without links."));
    const auto before = readFd(source.value);
    if (before.size() != initial.st_size || digest(before) != expectedHash) return fail(QObject::tr("The hosts file changed. Reload it and review again."));
    if (before == content) return fail(QObject::tr("There are no changes to save."));
    const QString backupName = "hosts-" + QUuid::createUuid().toString(QUuid::Id128) + ".backup";
    Descriptor backup{::openat(backupDir.value, backupName.toLatin1().constData(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600)};
    QFile backupFile;
    if (backup.value < 0 || !backupFile.open(backup.value, QIODevice::WriteOnly, QFileDevice::DontCloseHandle)
        || backupFile.write(before) != before.size() || !backupFile.flush() || ::fsync(backup.value) != 0 || ::fsync(backupDir.value) != 0)
        return fail(QObject::tr("Cannot create a durable hosts backup."));
    QTemporaryFile temporary(QFileInfo(path).absolutePath() + "/.westfarthing-hosts-XXXXXX");
    if (!temporary.open() || temporary.write(content) != content.size() || !temporary.flush()
        || ::fchown(temporary.handle(), initial.st_uid, initial.st_gid) != 0
        || ::fchmod(temporary.handle(), initial.st_mode & 07777) != 0
        || !attributes(source.value, temporary.handle()) || ::fsync(temporary.handle()) != 0)
        return fail(QObject::tr("Cannot prepare the replacement while preserving hosts metadata."));
    struct stat current{};
    if (::lstat(QFile::encodeName(path).constData(), &current) != 0 || !sameFile(initial, current) || digest(readFd(source.value)) != expectedHash)
        return fail(QObject::tr("The hosts file changed. Reload it and review again."));
    if (::rename(QFile::encodeName(temporary.fileName()).constData(), QFile::encodeName(path).constData()) != 0)
        return fail(QObject::tr("Cannot atomically replace the hosts file."));
    Descriptor directory{::open(QFile::encodeName(QFileInfo(path).absolutePath()).constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC)};
    if (directory.value < 0 || ::fsync(directory.value) != 0)
        return {false, QObject::tr("Hosts were replaced, but directory synchronization failed. Reload before continuing."), backupDirectory + '/' + backupName};
    return {true, {}, backupDirectory + '/' + backupName};
}
