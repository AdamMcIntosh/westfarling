#pragma once
#include <QString>
#include <QVariantList>
#include <QVariantMap>

// Pure planning functions: no applications are launched and no windows are
// moved.
namespace WorkspaceScene {
QString validate(const QVariantMap &profile);
QVariantList targets(const QByteArray &mapping, const QVariantList &monitors);
QVariantMap target(const QVariantList &targets, const QString &key);
QVariantMap chooseWindow(const QVariantList &windows,
                         const QString &windowClass,
                         const QStringList &excluded = {});
bool sameWindow(const QVariantMap &expected, const QVariantMap &actual);
QString moveExpression(const QVariantMap &window, int workspace);
QString check(const QString &path);
} // namespace WorkspaceScene
