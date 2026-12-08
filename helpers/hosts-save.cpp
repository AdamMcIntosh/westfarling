// This executable has one privileged operation and accepts no target paths.
#include "hostsfile.h"
#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTextStream>
#include <unistd.h>

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    if (app.arguments() != QStringList{app.arguments().first(), "--apply"} || ::geteuid() != 0) {
        QTextStream(stderr) << "Use administrator authentication to run westfarthing-hosts-save --apply.\n"; return 2;
    }
    QFile input; input.open(stdin, QIODevice::ReadOnly);
    const auto bytes = input.read(3 * HostsFile::limit + 1);
    const auto request = QJsonDocument::fromJson(bytes).object();
    if (bytes.size() > 3 * HostsFile::limit || request.keys() != QStringList{"content", "expected"}
        || !request["content"].isString() || !request["expected"].isString()) {
        QTextStream(stderr) << "Invalid hosts save request.\n"; return 2;
    }
    const auto reply = HostsFile::replace("/etc/hosts", "/var/lib/westfarthing/hosts",
        request["expected"].toString().toLatin1(), request["content"].toString().toUtf8());
    QTextStream(stdout) << QJsonDocument(QJsonObject{{"ok", reply.ok}, {"error", reply.error}, {"backup", reply.backup}}).toJson(QJsonDocument::Compact) << '\n';
    return reply.ok ? 0 : 1;
}
