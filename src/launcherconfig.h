#pragma once
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>

// Only user-level desktop entries are written. Package files remain read-only.
namespace LauncherConfig {
QJsonArray list(const QString &userApps, const QStringList &roots);
QJsonArray plan(const QString &userApps, const QStringList &roots, const QJsonObject &visibility, QString &error);
bool apply(const QString &userApps, const QJsonArray &plan, bool restore, QString &error);
bool matches(const QString &userApps, const QJsonArray &plan, bool after);
bool create(const QString &userApps, const QString &name, const QString &program, const QString &arguments, bool terminal, QString &error);
}
