#pragma once
#include <QRect>
#include <QVariantMap>

namespace LayoutGeometry {
QRect workArea(const QVariantMap &monitor);
QRect zoneRect(const QRect &area, const QVariantMap &zone, int gap);
QString validate(const QVariantMap &layout);
QString check(const QString &path);
QVariantMap rectangle(const QRect &rect);
QRect windowRect(const QVariantMap &window);
bool eligible(const QVariantMap &window);
QVariantMap windowState(const QVariantMap &window);
QVariantMap monitorState(const QVariantMap &monitor);
QString placeCode(const QVariantMap &window, const QString &monitor,
                  const QRect &rect, int workspace = 0, bool tiled = false);
} // namespace LayoutGeometry
