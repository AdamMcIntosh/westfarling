#pragma once
#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <atomic>

namespace RegistryFile {
constexpr int maxBytes = 4 * 1024 * 1024;
struct Document {
    QString error, text, encoding;
    QJsonArray sections;
    QStringList warnings;
    int values = 0, deletions = 0;
    QJsonObject json() const;
};
Document parse(const QByteArray &bytes, const std::atomic_bool *cancelled = nullptr);
QByteArray read(const QString &path, QString *error);
}
