#pragma once
#include <QByteArray>
#include <QString>
#include <QStringList>

namespace HostsFile {
constexpr int limit = 1024 * 1024;
struct Check { QString error; QStringList warnings; int entries = 0; };
struct Reply { bool ok = false; QString error; QString backup; };
Check validate(const QByteArray &bytes);
QByteArray digest(const QByteArray &bytes);
QByteArray read(const QString &path, QString *error);
QString diff(const QByteArray &before, const QByteArray &after);
// Tests use isolated paths. The privileged executable exposes no path options.
Reply replace(const QString &path, const QString &backupDirectory,
              const QByteArray &expectedHash, const QByteArray &content);
}
