#include "windowlayouts.h"
#include "layoutgeometry.h"
#include "workspacescene.h"
#include <QCryptographicHash>
#include <QDir>
#include <QEventLoopLocker>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>
#include <QUuid>

namespace {
QByteArray read(const QString &path) {
  QFile f(path);
  if (!QFileInfo(path).isFile() || !f.open(QIODevice::ReadOnly))
    return {};
  auto b = f.read(65537);
  return b.size() > 65536 ? QByteArray() : b;
}
bool write(const QString &path, const QByteArray &data) {
  if (QFileInfo(path).isSymLink())
    return false;
  QSaveFile f(path);
  f.setDirectWriteFallback(false);
  return f.open(QIODevice::WriteOnly) && f.write(data) == data.size() &&
         f.commit();
}
QVariantMap by(const QVariantList &rows, const QString &key,
               const QVariant &value) {
  for (const auto &v : rows)
    if (v.toMap().value(key) == value)
      return v.toMap();
  return {};
}
QVariantMap error(const QString &s) { return {{"error", s}}; }
QString hash(const QByteArray &b) {
  return QString::fromLatin1(
      QCryptographicHash::hash(b, QCryptographicHash::Sha256).toHex());
}
QRect rect(const QVariantMap &v) {
  return {v["x"].toInt(), v["y"].toInt(), v["width"].toInt(),
          v["height"].toInt()};
}
} // namespace
WindowLayouts::WindowLayouts(QObject *parent)
    : WindowLayouts({QStandardPaths::writableLocation(
                         QStandardPaths::GenericDataLocation) +
                         "/westfarthing/hermit-crab",
                     qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE")},
                    WorkspaceProfiles::run, parent) {}
WindowLayouts::WindowLayouts(Paths paths, Runner runner, QObject *parent)
    : QObject(parent), m_paths(std::move(paths)), m_runner(std::move(runner)) {
  preset(2, 1);
  m_saved = m_layout;
  m_history.clear();
  listProfiles();
}
void WindowLayouts::edit(const QVariantMap &layout) {
  if (m_busy || layout == m_layout)
    return;
  m_history << m_layout;
  if (m_history.size() > 32)
    m_history.removeFirst();
  m_layout = layout;
  m_plan.clear();
  m_review.clear();
  emit changed();
}
void WindowLayouts::preset(int columns, int rows) {
  if (m_busy || columns < 1 || columns > 4 || rows < 1 || rows > 4)
    return;
  QVariantList zones;
  for (int y = 0; y < rows; ++y)
    for (int x = 0; x < columns; ++x) {
      int left = qRound(x * 10000.0 / columns),
          top = qRound(y * 10000.0 / rows),
          right = qRound((x + 1) * 10000.0 / columns),
          bottom = qRound((y + 1) * 10000.0 / rows);
      zones << QVariantMap{{"name", tr("Zone %1").arg(zones.size() + 1)},
                           {"x", left},
                           {"y", top},
                           {"width", right - left},
                           {"height", bottom - top}};
    }
  edit({{"schema", 1},
        {"name", tr("My layout")},
        {"gap", 12},
        {"zones", zones}});
}
void WindowLayouts::setName(const QString &name) {
  auto p = m_layout;
  p["name"] = name;
  edit(p);
}
void WindowLayouts::setGap(int gap) {
  if (gap < 0 || gap > 64)
    return;
  auto p = m_layout;
  p["gap"] = gap;
  edit(p);
}
void WindowLayouts::setZoneName(int index, const QString &name) {
  auto p = m_layout;
  auto zones = p["zones"].toList();
  if (index < 0 || index >= zones.size())
    return;
  auto z = zones[index].toMap();
  z["name"] = name;
  zones[index] = z;
  p["zones"] = zones;
  edit(p);
}
void WindowLayouts::setZoneRect(int index, int x, int y, int width,
                                int height) {
  auto p = m_layout;
  auto zones = p["zones"].toList();
  if (index < 0 || index >= zones.size())
    return;
  auto z = zones[index].toMap();
  z["x"] = x;
  z["y"] = y;
  z["width"] = width;
  z["height"] = height;
  zones[index] = z;
  p["zones"] = zones;
  auto validation = p;
  validation["name"] = "Layout";
  if (!LayoutGeometry::validate(validation).isEmpty())
    return;
  edit(p);
}
void WindowLayouts::addZone() {
  auto p = m_layout;
  auto zones = p["zones"].toList();
  if (zones.size() >= 20)
    return;
  zones << QVariantMap{{"name", tr("Zone %1").arg(zones.size() + 1)},
                       {"x", 2500},
                       {"y", 2500},
                       {"width", 5000},
                       {"height", 5000}};
  p["zones"] = zones;
  edit(p);
}
void WindowLayouts::removeZone(int index) {
  auto p = m_layout;
  auto zones = p["zones"].toList();
  if (zones.size() < 2 || index < 0 || index >= zones.size())
    return;
  zones.removeAt(index);
  p["zones"] = zones;
  edit(p);
}
void WindowLayouts::undoEdit() {
  if (m_busy || m_history.isEmpty())
    return;
  m_layout = m_history.takeLast();
  m_plan.clear();
  m_review.clear();
  emit changed();
}
void WindowLayouts::listProfiles() {
  m_profiles.clear();
  for (const auto &file :
       QDir(m_paths.store)
           .entryList({"layout-*.json"}, QDir::Files, QDir::Time)) {
    if (m_profiles.size() >= 100)
      break;
    auto p = QJsonDocument::fromJson(read(m_paths.store + '/' + file))
                 .object()
                 .toVariantMap();
    if (LayoutGeometry::validate(p).isEmpty())
      m_profiles << QVariantMap{{"file", file}, {"name", p["name"]}};
  }
  auto previous =
      QJsonDocument::fromJson(read(m_paths.store + "/previous.json"))
          .object()
          .toVariantMap();
  m_canRestore = !m_paths.session.isEmpty() &&
                 previous["session"].toString() == m_paths.session &&
                 LayoutGeometry::eligible(previous["window"].toMap());
}
void WindowLayouts::save() {
  if (m_busy)
    return;
  m_message = LayoutGeometry::validate(m_layout);
  if (m_message.isEmpty()) {
    if (!QDir().mkpath(m_paths.store) ||
        !write(m_paths.store + "/layout-" +
                   QUuid::createUuid().toString(QUuid::Id128) + ".json",
               QJsonDocument(QJsonObject::fromVariantMap(m_layout)).toJson()))
      m_message = tr("Cannot save the window layout.");
    else {
      m_saved = m_layout;
      m_message = tr("Window layout saved as a new copy.");
    }
  }
  listProfiles();
  emit changed();
}
void WindowLayouts::load(const QString &file) {
  if (m_busy || file.contains('/') || file.contains('\\'))
    return;
  auto p = QJsonDocument::fromJson(read(m_paths.store + '/' + file))
               .object()
               .toVariantMap();
  m_message = LayoutGeometry::validate(p);
  if (m_message.isEmpty()) {
    edit(p);
    m_saved = p;
  }
  emit changed();
}
void WindowLayouts::cancel() {
  if (m_cancel)
    m_cancel->store(true);
}
void WindowLayouts::work(
    std::function<QVariantMap(const std::shared_ptr<std::atomic_bool> &)> job,
    std::function<void(const QVariantMap &)> finish) {
  if (m_busy)
    return;
  m_busy = true;
  m_cancel = std::make_shared<std::atomic_bool>(false);
  emit changed();
  auto r = std::make_shared<QVariantMap>();
  auto locker = std::make_shared<QEventLoopLocker>();
  auto *worker = QThread::create(
      [r, job, locker, cancel = m_cancel] { *r = job(cancel); });
  connect(worker, &QThread::finished, this, [this, r, finish, locker, worker] {
    m_busy = false;
    m_cancel.reset();
    finish(*r);
    emit changed();
    worker->deleteLater();
  });
  worker->start();
}
QVariantMap
WindowLayouts::inspect(const Runner &runner,
                       const std::shared_ptr<std::atomic_bool> &cancel) {
  QVariantMap state;
  for (const auto &cmd : {"clients", "monitors", "workspaces"}) {
    auto result = runner("hyprctl", {cmd, "-j"}, cancel);
    auto doc = QJsonDocument::fromJson(result.output);
    if (!result.ok || !doc.isArray())
      return error(tr("Could not read the window layout state: %1")
                       .arg(QString::fromUtf8(result.output).left(500)));
    state[cmd] = doc.array().toVariantList();
  }
  return state;
}
void WindowLayouts::refresh() {
  if (m_busy)
    return;
  m_plan.clear();
  m_review.clear();
  work([runner =
            m_runner](const auto &cancel) { return inspect(runner, cancel); },
       [this](const QVariantMap &r) {
         m_message = r["error"].toString();
         if (m_message.isEmpty()) {
           m_windows.clear();
           m_monitors.clear();
           for (const auto &v : r["clients"].toList()) {
             auto w = v.toMap();
             if (!LayoutGeometry::eligible(w))
               continue;
             w["label"] =
                 w["title"].toString() + " · " + w["initialClass"].toString();
             m_windows << w;
           }
           for (const auto &v : r["monitors"].toList()) {
             auto m = v.toMap();
             auto area = LayoutGeometry::workArea(m);
             if (area.isEmpty() || m["disabled"].toBool())
               continue;
             m["area"] = LayoutGeometry::rectangle(area);
             m_monitors << m;
           }
         }
         listProfiles();
       });
}
void WindowLayouts::preview(const QString &address, const QString &monitor,
                            int index) {
  if (m_busy)
    return;
  m_plan.clear();
  m_review.clear();
  m_message = LayoutGeometry::validate(m_layout);
  const auto zones = m_layout["zones"].toList();
  if (!m_message.isEmpty() || index < 0 || index >= zones.size()) {
    emit changed();
    return;
  }
  work(
      [runner = m_runner, address, monitor, zone = zones[index].toMap(),
       gap = m_layout["gap"].toInt()](const auto &cancel) {
        auto state = inspect(runner, cancel);
        if (state.contains("error"))
          return state;
        auto w = by(state["clients"].toList(), "address", address),
             m = by(state["monitors"].toList(), "name", monitor);
        if (!LayoutGeometry::eligible(w) || m.isEmpty() ||
            m["disabled"].toBool())
          return error(tr("Select a normal, unpinned, ungrouped window and a "
                          "connected monitor."));
        auto rectangle =
            LayoutGeometry::zoneRect(LayoutGeometry::workArea(m), zone, gap);
        if (rectangle.isEmpty())
          return error(tr("The selected zone is too small on this monitor."));
        auto source = by(state["monitors"].toList(), "id", w["monitor"]);
        int workspace = w["monitor"] == m["id"]
                            ? w["workspace"].toMap()["id"].toInt()
                            : m["activeWorkspace"].toMap()["id"].toInt();
        if (workspace < 1)
          return error(tr("Choose a monitor with a normal active workspace."));
        return QVariantMap{
            {"window", w},
            {"sourceMonitor", source},
            {"monitor", m},
            {"rect", LayoutGeometry::rectangle(rectangle)},
            {"workspace", workspace},
            {"tiled", false},
            {"restore", false},
            {"review",
             tr("Place %1 [%2] in %3 on %4, workspace %5.\nPosition: %6, %7 · "
                "size: %8 × %9 logical pixels.\nThe window will be floating; "
                "its previous state is saved for restore.")
                 .arg(w["title"].toString(), address, zone["name"].toString(),
                      monitor)
                 .arg(workspace)
                 .arg(rectangle.x())
                 .arg(rectangle.y())
                 .arg(rectangle.width())
                 .arg(rectangle.height())}};
      },
      [this](const QVariantMap &r) {
        m_message = r["error"].toString();
        if (m_message.isEmpty()) {
          m_plan = r;
          m_review = r["review"].toString();
          emit reviewReady();
        }
      });
}
void WindowLayouts::previewRestore() {
  if (m_busy)
    return;
  m_plan.clear();
  m_review.clear();
  work(
      [paths = m_paths, runner = m_runner](const auto &cancel) {
        auto bytes = read(paths.store + "/previous.json");
        auto saved = QJsonDocument::fromJson(bytes).object().toVariantMap();
        auto old = saved["window"].toMap();
        if (paths.session.isEmpty() || saved["session"] != paths.session ||
            !LayoutGeometry::eligible(old))
          return error(tr("No restorable window record exists for this "
                          "compositor session."));
        auto state = inspect(runner, cancel);
        if (state.contains("error"))
          return state;
        auto w = by(state["clients"].toList(), "address", old["address"]),
             m = by(state["monitors"].toList(), "name",
                    saved["monitor"].toMap()["name"]);
        if (!WorkspaceScene::sameWindow(old, w) || !LayoutGeometry::eligible(w))
          return error(tr("The previous window has closed or its state is no "
                          "longer supported."));
        if (m.isEmpty() ||
            LayoutGeometry::monitorState(m) !=
                LayoutGeometry::monitorState(saved["monitor"].toMap()))
          return error(tr("The original monitor configuration changed. Restore "
                          "is unavailable."));
        const auto rectangle = LayoutGeometry::windowRect(old);
        return QVariantMap{
            {"window", w},
            {"monitor", m},
            {"rect", LayoutGeometry::rectangle(rectangle)},
            {"workspace", old["workspace"].toMap()["id"]},
            {"tiled", !old["floating"].toBool()},
            {"restore", true},
            {"journalHash", hash(bytes)},
            {"review",
             tr("Restore %1 [%2] to workspace %3 on %4.\nPrevious position: "
                "%5, %6 · size: %7 × %8.\nPrevious mode: %9. Retiling follows "
                "the compositor's current layout.")
                 .arg(w["title"].toString(), w["address"].toString())
                 .arg(old["workspace"].toMap()["id"].toInt())
                 .arg(m["name"].toString())
                 .arg(rectangle.x())
                 .arg(rectangle.y())
                 .arg(rectangle.width())
                 .arg(rectangle.height())
                 .arg(old["floating"].toBool() ? tr("Floating")
                                               : tr("Tiled"))}};
      },
      [this](const QVariantMap &r) {
        m_message = r["error"].toString();
        if (m_message.isEmpty()) {
          m_plan = r;
          m_review = r["review"].toString();
          emit reviewReady();
        }
      });
}
bool WindowLayouts::verify(const QVariantMap &w, const QVariantMap &m,
                           const QRect &r, bool tiled, int workspace) {
  if (w.isEmpty() || w["monitor"] != m["id"] ||
      w["workspace"].toMap()["id"].toInt() != workspace ||
      w["floating"].toBool() == tiled)
    return false;
  if (tiled)
    return true;
  const auto actual = LayoutGeometry::windowRect(w);
  return qAbs(actual.x() - r.x()) <= 2 && qAbs(actual.y() - r.y()) <= 2 &&
         qAbs(actual.width() - r.width()) <= 2 &&
         qAbs(actual.height() - r.height()) <= 2;
}
void WindowLayouts::apply() {
  if (m_busy || m_plan.isEmpty())
    return;
  const auto plan = m_plan;
  m_plan.clear();
  m_review.clear();
  work(
      [paths = m_paths, runner = m_runner, plan](const auto &cancel) {
        if (paths.session.isEmpty())
          return error(
              tr("A Hyprland session is required for window placement."));
        if (!QDir().mkpath(paths.store))
          return error(tr("Cannot create the layout state folder."));
        QLockFile lock(paths.store + "/.apply.lock");
        if (!lock.tryLock())
          return error(tr("Another layout operation is in progress."));
        auto state = inspect(runner, cancel);
        if (state.contains("error"))
          return state;
        const auto expected = plan["window"].toMap(),
                   target = plan["monitor"].toMap();
        auto w = by(state["clients"].toList(), "address", expected["address"]),
             m = by(state["monitors"].toList(), "name", target["name"]);
        if (!LayoutGeometry::eligible(w) ||
            LayoutGeometry::windowState(w) !=
                LayoutGeometry::windowState(expected) ||
            LayoutGeometry::monitorState(m) !=
                LayoutGeometry::monitorState(target))
          return error(tr("Window or monitor geometry changed after review. "
                          "Review again."));
        const int workspace = plan["workspace"].toInt();
        for (const auto &v : state["workspaces"].toList()) {
          auto ws = v.toMap();
          if (ws["id"].toInt() == workspace && ws["monitor"] != m["name"])
            return error(tr("The target workspace moved to another monitor. "
                            "Review again."));
        }
        const auto journal = paths.store + "/previous.json";
        if (plan["restore"].toBool()) {
          if (hash(read(journal)) != plan["journalHash"].toString())
            return error(tr("The restore record changed after review."));
        } else {
          const auto original =
              by(state["monitors"].toList(), "id", w["monitor"]);
          if (original.isEmpty() ||
              !write(journal, QJsonDocument(QJsonObject::fromVariantMap(
                                                {{"schema", 1},
                                                 {"session", paths.session},
                                                 {"window", w},
                                                 {"monitor", original}}))
                                  .toJson()))
            return error(tr(
                "Cannot save the previous window state; nothing was moved."));
        }
        if (cancel->load())
          return error(tr("Layout operation cancelled before placement."));
        const auto rectangle = rect(plan["rect"].toMap());
        const auto code =
            LayoutGeometry::placeCode(w, m["name"].toString(), rectangle,
                                      workspace, plan["tiled"].toBool());
        if (code.isEmpty())
          return error(tr("Invalid window placement plan."));
        auto result = runner("hyprctl", {"eval", code}, cancel);
        if (!result.ok)
          return error(tr("Placement interrupted: %1. Some changes may remain; "
                          "review restore to recover.")
                           .arg(QString::fromUtf8(result.output).left(500)));
        auto after = inspect(runner, cancel);
        auto actual = by(after["clients"].toList(), "address", w["address"]);
        if (!WorkspaceScene::sameWindow(w, actual) ||
            !verify(actual, m, rectangle, plan["tiled"].toBool(), workspace))
          return error(tr("The window did not confirm the requested geometry. "
                          "App size limits or compositor rules may apply. "
                          "Review restore if needed."));
        return QVariantMap{
            {"message", plan["restore"].toBool()
                            ? tr("Previous window state restored.")
                            : tr("Window placed and verified.")}};
      },
      [this](const QVariantMap &r) {
        m_message = r.value("error", r.value("message")).toString();
        listProfiles();
      });
}
