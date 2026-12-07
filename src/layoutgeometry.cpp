#include "layoutgeometry.h"
#include "workspacescene.h"
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QRegularExpression>
#include <cmath>

namespace {
bool integer(const QVariant &v, int low, int high) {
  return v.metaType().id() != QMetaType::QString &&
         v.metaType().id() != QMetaType::Bool && v.canConvert<double>() &&
         std::isfinite(v.toDouble()) && v.toDouble() == v.toInt() &&
         v.toInt() >= low && v.toInt() <= high;
}
bool text(const QVariant &v, int limit) {
  return v.metaType().id() == QMetaType::QString &&
         !v.toString().trimmed().isEmpty() && v.toString().size() <= limit &&
         !v.toString().contains(QRegularExpression("[\\x00-\\x1f\\x7f]"));
}
} // namespace
QRect LayoutGeometry::workArea(const QVariantMap &m) {
  if (!integer(m["width"], 1, 65535) || !integer(m["height"], 1, 65535) ||
      !integer(m["x"], -1000000, 1000000) ||
      !integer(m["y"], -1000000, 1000000) || !integer(m["transform"], 0, 7))
    return {};
  const double scale = m["scale"].toDouble();
  if (!std::isfinite(scale) || scale < 0.25 || scale > 8)
    return {};
  int width = m["width"].toInt(), height = m["height"].toInt();
  if (m["transform"].toInt() % 2)
    std::swap(width, height);
  width = qRound(width / scale);
  height = qRound(height / scale);
  const auto reserved = m["reserved"].toList();
  if (reserved.size() != 4)
    return {};
  for (const auto &v : reserved)
    if (!integer(v, 0, 65535))
      return {};
  const int left = reserved[0].toInt(), top = reserved[1].toInt(),
            right = reserved[2].toInt(), bottom = reserved[3].toInt();
  if (width - left - right < 80 || height - top - bottom < 60)
    return {};
  return {m["x"].toInt() + left, m["y"].toInt() + top, width - left - right,
          height - top - bottom};
}
QRect LayoutGeometry::zoneRect(const QRect &area, const QVariantMap &z,
                               int gap) {
  if (area.isEmpty() || gap < 0 || gap > 64)
    return {};
  const int x = area.x() + qRound(z["x"].toDouble() * area.width() / 10000.0),
            y = area.y() + qRound(z["y"].toDouble() * area.height() / 10000.0);
  const int right =
                area.x() + qRound((z["x"].toDouble() + z["width"].toDouble()) *
                                  area.width() / 10000.0),
            bottom =
                area.y() + qRound((z["y"].toDouble() + z["height"].toDouble()) *
                                  area.height() / 10000.0);
  const int inset = gap / 2;
  QRect rect(x + inset, y + inset, right - x - gap, bottom - y - gap);
  return rect.width() >= 80 && rect.height() >= 60 ? rect : QRect();
}
QString LayoutGeometry::validate(const QVariantMap &layout) {
  if (layout.keys() != QStringList{"gap", "name", "schema", "zones"} ||
      !integer(layout["schema"], 1, 1) || !text(layout["name"], 80) ||
      !integer(layout["gap"], 0, 64) ||
      layout["zones"].metaType().id() != QMetaType::QVariantList)
    return QObject::tr("Invalid window layout format.");
  const auto zones = layout["zones"].toList();
  if (zones.isEmpty() || zones.size() > 20)
    return QObject::tr("A layout needs one to twenty zones.");
  for (const auto &v : zones) {
    const auto z = v.toMap();
    if (z.keys() != QStringList{"height", "name", "width", "x", "y"} ||
        !text(z["name"], 60) || !integer(z["x"], 0, 9800) ||
        !integer(z["y"], 0, 9800) || !integer(z["width"], 200, 10000) ||
        !integer(z["height"], 200, 10000) ||
        z["x"].toInt() + z["width"].toInt() > 10000 ||
        z["y"].toInt() + z["height"].toInt() > 10000)
      return QObject::tr("Zones must fit within the monitor and be at least "
                         "two percent wide and tall.");
  }
  return {};
}
QString LayoutGeometry::check(const QString &path) {
  QFile f(path);
  if (!QFileInfo(path).isFile() || !f.open(QIODevice::ReadOnly))
    return QObject::tr("Cannot read the window layout.");
  auto bytes = f.read(65537);
  if (bytes.size() > 65536)
    return QObject::tr("Window layout exceeds 64 KiB.");
  return validate(QJsonDocument::fromJson(bytes).object().toVariantMap());
}
QVariantMap LayoutGeometry::rectangle(const QRect &r) {
  return {
      {"x", r.x()}, {"y", r.y()}, {"width", r.width()}, {"height", r.height()}};
}
QRect LayoutGeometry::windowRect(const QVariantMap &w) {
  const auto at = w["at"].toList(), size = w["size"].toList();
  if (at.size() != 2 || size.size() != 2 ||
      !integer(at[0], -1000000, 1000000) ||
      !integer(at[1], -1000000, 1000000) || !integer(size[0], 1, 100000) ||
      !integer(size[1], 1, 100000))
    return {};
  return {at[0].toInt(), at[1].toInt(), size[0].toInt(), size[1].toInt()};
}
bool LayoutGeometry::eligible(const QVariantMap &w) {
  return WorkspaceScene::sameWindow(w, w) && !w["pinned"].toBool() &&
         w["fullscreen"].toInt() == 0 && w["grouped"].toList().isEmpty() &&
         !windowRect(w).isEmpty() &&
         integer(w["workspace"].toMap()["id"], 1, 1000000);
}
QVariantMap LayoutGeometry::windowState(const QVariantMap &w) {
  QVariantMap state;
  for (const auto &key : {"address", "pid", "initialClass", "mapped", "hidden",
                          "floating", "pinned", "fullscreen", "grouped", "at",
                          "size", "monitor", "workspace"})
    if (w.contains(key) && w.value(key).isValid() && !w.value(key).isNull())
      state[key] = w.value(key);
  return state;
}
QVariantMap LayoutGeometry::monitorState(const QVariantMap &m) {
  QVariantMap state;
  for (const auto &key :
       {"name", "make", "model", "serial", "width", "height", "x", "y", "scale",
        "transform", "reserved", "disabled"})
    if (m.contains(key) && m.value(key).isValid() && !m.value(key).isNull())
      state[key] = m.value(key);
  return state;
}
QString LayoutGeometry::placeCode(const QVariantMap &window,
                                  const QString &monitor, const QRect &rect,
                                  int workspace, bool tiled) {
  if (!eligible(window) ||
      !QRegularExpression("^[A-Za-z0-9_.-]{1,128}$")
           .match(monitor)
           .hasMatch() ||
      rect.isEmpty() || qAbs(qint64(rect.x())) > 1000000 ||
      qAbs(qint64(rect.y())) > 1000000 || rect.width() > 100000 ||
      rect.height() > 100000 || workspace < 0 || workspace > 1000000)
    return {};
  const auto addr = window["address"].toString();
  const auto selector = "address:" + addr;
  QString code =
      QString("local w=hl.get_window(\"%1\"); local m=hl.get_monitor(\"%2\"); "
              "if not w or not m or w.pid~=%3 then error('Window or monitor "
              "changed') end; ")
          .arg(selector, monitor)
          .arg(window["pid"].toLongLong());
  code +=
      QString("hl.dispatch(hl.dsp.window.float({action=\"on\",window=\"%1\"}));"
              " hl.dispatch(hl.dsp.window.move({monitor=\"%2\",follow=false,"
              "window=\"%1\"})); ")
          .arg(selector, monitor);
  if (workspace > 0)
    code += "hl.dispatch(" + WorkspaceScene::moveExpression(window, workspace) +
            "); ";
  code += QString("hl.dispatch(hl.dsp.window.resize({x=%1,y=%2,relative=false,"
                  "window=\"%3\"})); "
                  "hl.dispatch(hl.dsp.window.move({x=%4,y=%5,relative=false,"
                  "window=\"%3\"})); ")
              .arg(rect.width())
              .arg(rect.height())
              .arg(selector)
              .arg(rect.x())
              .arg(rect.y());
  if (tiled)
    code +=
        QString(
            "hl.dispatch(hl.dsp.window.float({action=\"off\",window=\"%1\"}));")
            .arg(selector);
  return code;
}
