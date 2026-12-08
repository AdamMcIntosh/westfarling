#include "workspaceprofiles.h"
#include "launcherconfig.h"
#include "workspacescene.h"
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoopLocker>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>
#include <QUuid>

namespace {
QByteArray read(const QString &path) {
  QFile f(path);
  if (!QFileInfo(path).isFile() || !f.open(QIODevice::ReadOnly))
    return {};
  auto bytes = f.read(65537);
  return bytes.size() > 65536 ? QByteArray() : bytes;
}
bool write(const QString &path, const QByteArray &bytes) {
  if (QFileInfo(path).isSymLink())
    return false;
  QSaveFile f(path);
  f.setDirectWriteFallback(false);
  return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size() &&
         f.commit();
}
QVariantMap by(const QVariantList &rows, const QString &key,
               const QVariant &value) {
  for (const auto &row : rows)
    if (row.toMap().value(key) == value)
      return row.toMap();
  return {};
}
QString startupClass(const QString &path) {
  bool group = false;
  for (const auto &line : QString::fromUtf8(read(path)).split('\n')) {
    if (line.startsWith('['))
      group = line.trimmed() == "[Desktop Entry]";
    if (group && line.startsWith("StartupWMClass="))
      return line.mid(15).trimmed();
  }
  return {};
}
QString luaString(const QString &text) {
  QString result = "\"";
  for (unsigned char c : text.toUtf8())
    result += '\\' + QString::number(c).rightJustified(3, '0');
  return result + '"';
}
QVariantMap error(const QString &text) { return {{"error", text}}; }
} // namespace
WorkspaceProfiles::Paths WorkspaceProfiles::paths() {
  Paths p;
  const auto data =
      QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
  p.store = data + "/westfarthing/squirrel";
  p.userApps = data + "/applications";
  for (const auto &root :
       QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation))
    p.appRoots << root + "/applications";
  p.mapping =
      QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) +
      "/omarchy/monitors/workspaces";
  if (!qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE").isEmpty())
    p.events = qEnvironmentVariable("XDG_RUNTIME_DIR") + "/hypr/" +
               qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE") +
               "/.socket2.sock";
  return p;
}
WorkspaceProfiles::WorkspaceProfiles(QObject *parent)
    : WorkspaceProfiles(paths(), run, parent) {}
WorkspaceProfiles::WorkspaceProfiles(Paths paths, Runner runner,
                                     QObject *parent)
    : QObject(parent), m_paths(std::move(paths)), m_runner(std::move(runner)) {
  newProfile();
  listProfiles();
  connect(&m_events, &QLocalSocket::readyRead, this, [this] {
    bool changedWindows = false;
    while (m_events.canReadLine()) {
      const auto line = m_events.readLine();
      if (line.startsWith("openwindow>>") || line.startsWith("closewindow>>") ||
          line.startsWith("monitoradded") || line.startsWith("monitorremoved"))
        changedWindows = true;
    }
    if (changedWindows && !m_busy) {
      clearPlan();
      if (pending())
        m_message = tr("Windows changed. Review placement when the requested "
                       "apps are ready.");
      emit changed();
    }
  });
  connect(&m_events, &QLocalSocket::disconnected, this, [this] {
    if (!m_busy) {
      clearPlan();
      emit changed();
    }
  });
}
void WorkspaceProfiles::clearPlan() {
  m_plan.clear();
  m_review.clear();
  m_kind.clear();
}
QVariantMap WorkspaceProfiles::profile() const {
  return {{"schema", 1}, {"name", m_name}, {"entries", m_entries}};
}
bool WorkspaceProfiles::dirty() const { return profile() != m_saved; }
void WorkspaceProfiles::newProfile() {
  if (m_busy)
    return;
  m_name.clear();
  m_entries.clear();
  m_pending.clear();
  clearPlan();
  m_saved = profile();
  emit changed();
}
void WorkspaceProfiles::setName(const QString &name) {
  if (m_busy)
    return;
  m_name = name;
  clearPlan();
  emit changed();
}
void WorkspaceProfiles::addEntry(const QString &desktop) {
  if (m_busy || pending() || m_entries.size() >= 12)
    return;
  auto app = by(m_catalog, "id", desktop);
  if (app.isEmpty() || !by(m_entries, "desktop", desktop).isEmpty())
    return;
  m_entries << QVariantMap{{"desktop", desktop},
                           {"class", app.value("windowClass", QString())},
                           {"target", QString()}};
  clearPlan();
  emit changed();
}
void WorkspaceProfiles::setEntry(int index, const QString &field,
                                 const QString &value) {
  if (m_busy || pending() || index < 0 || index >= m_entries.size() ||
      !QStringList{"class", "target"}.contains(field))
    return;
  auto entry = m_entries[index].toMap();
  entry[field] = value;
  m_entries[index] = entry;
  clearPlan();
  emit changed();
}
void WorkspaceProfiles::removeEntry(int index) {
  if (m_busy || pending() || index < 0 || index >= m_entries.size())
    return;
  m_entries.removeAt(index);
  clearPlan();
  emit changed();
}
void WorkspaceProfiles::finishSession() {
  if (m_busy)
    return;
  m_pending.clear();
  clearPlan();
  emit changed();
}
void WorkspaceProfiles::cancel() {
  if (m_cancel)
    m_cancel->store(true);
}
void WorkspaceProfiles::work(Job job,
                             std::function<void(const QVariantMap &)> finish) {
  if (m_busy)
    return;
  m_busy = true;
  m_cancel = std::make_shared<std::atomic_bool>(false);
  emit changed();
  auto result = std::make_shared<QVariantMap>();
  auto locker = std::make_shared<QEventLoopLocker>();
  auto *worker = QThread::create(
      [job, result, locker, cancel = m_cancel] { *result = job(cancel); });
  connect(worker, &QThread::finished, this,
          [this, finish, result, locker, worker] {
            m_busy = false;
            m_cancel.reset();
            finish(*result);
            emit changed();
            worker->deleteLater();
          });
  worker->start();
}
WorkspaceProfiles::Reply
WorkspaceProfiles::run(const QString &program, const QStringList &args,
                       const std::shared_ptr<std::atomic_bool> &cancel) {
  if (cancel->load())
    return {false, "Cancelled"};
  QProcess p;
  p.setStandardInputFile(QProcess::nullDevice());
  p.start(program, args);
  if (!p.waitForStarted(3000))
    return {false, p.errorString().toUtf8()};
  QByteArray out, err;
  QElapsedTimer clock;
  clock.start();
  while (p.state() != QProcess::NotRunning && clock.elapsed() < 15000 &&
         !cancel->load() && out.size() + err.size() < 1024 * 1024) {
    p.waitForFinished(100);
    out += p.readAllStandardOutput();
    err += p.readAllStandardError();
  }
  if (p.state() != QProcess::NotRunning) {
    p.kill();
    p.waitForFinished(1000);
    return {false, "Command cancelled, timed out, or exceeded output limit"};
  }
  out += p.readAllStandardOutput();
  err += p.readAllStandardError();
  const bool ok = p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0 &&
                  out.size() + err.size() <= 1024 * 1024;
  return {ok, ok ? out : (out + err).left(1024 * 1024), err.left(1024 * 1024)};
}
QVariantMap
WorkspaceProfiles::inspect(const Paths &paths, const Runner &runner,
                           const std::shared_ptr<std::atomic_bool> &cancel) {
  QVariantMap result;
  for (const auto &command : {"clients", "monitors", "workspaces"}) {
    auto r = runner("hyprctl", {command, "-j"}, cancel);
    auto doc = QJsonDocument::fromJson(r.output);
    if (!r.ok || !doc.isArray())
      return error(tr("Could not read Hyprland %1: %2")
                       .arg(command, QString::fromUtf8(r.output).left(500)));
    result[command] = doc.array().toVariantList();
  }
  result["targets"] =
      WorkspaceScene::targets(read(paths.mapping), result["monitors"].toList());
  QVariantList catalog;
  for (const auto &v : LauncherConfig::list(paths.userApps, paths.appRoots)) {
    auto app = v.toObject().toVariantMap();
    if (!app["shown"].toBool() || !app["available"].toBool() ||
        app["restricted"].toBool() ||
        app["id"] == "westfarthing-squirrel.desktop")
      continue;
    app["windowClass"] = startupClass(app["path"].toString());
    catalog << app;
  }
  result["catalog"] = catalog;
  return result;
}
void WorkspaceProfiles::refresh() {
  if (m_busy)
    return;
  clearPlan();
  if (!m_paths.events.isEmpty() &&
      m_events.state() == QLocalSocket::UnconnectedState)
    m_events.connectToServer(m_paths.events, QIODevice::ReadOnly);
  work([paths = m_paths, runner = m_runner](
           const auto &cancel) { return inspect(paths, runner, cancel); },
       [this](const QVariantMap &r) {
         m_message = r["error"].toString();
         if (m_message.isEmpty()) {
           m_catalog = r["catalog"].toList();
           m_targets = r["targets"].toList();
           m_classes.clear();
           for (const auto &value : r["clients"].toList()) {
             const auto cls = value.toMap()["initialClass"].toString();
             if (!cls.isEmpty() && !m_classes.contains(cls))
               m_classes << cls;
           }
           m_classes.sort();
         }
         listProfiles();
       });
}
void WorkspaceProfiles::listProfiles() {
  m_profiles.clear();
  for (const auto &file :
       QDir(m_paths.store).entryList({"*.json"}, QDir::Files, QDir::Time)) {
    if (m_profiles.size() >= 100)
      break;
    auto p = QJsonDocument::fromJson(read(m_paths.store + '/' + file))
                 .object()
                 .toVariantMap();
    if (WorkspaceScene::validate(p).isEmpty())
      m_profiles << QVariantMap{{"file", file}, {"name", p["name"]}};
  }
}
void WorkspaceProfiles::save() {
  if (m_busy)
    return;
  m_message = WorkspaceScene::validate(profile());
  if (m_message.isEmpty()) {
    if (!QDir().mkpath(m_paths.store) ||
        !write(m_paths.store + '/' +
                   QUuid::createUuid().toString(QUuid::Id128) + ".json",
               QJsonDocument(QJsonObject::fromVariantMap(profile())).toJson()))
      m_message = tr("Cannot save the workspace profile.");
    else {
      m_saved = profile();
      m_message = tr("Workspace profile saved as a new copy.");
    }
  }
  listProfiles();
  emit changed();
}
void WorkspaceProfiles::load(const QString &file) {
  if (m_busy || file.contains('/') || file.contains('\\'))
    return;
  const auto p = QJsonDocument::fromJson(read(m_paths.store + '/' + file))
                     .object()
                     .toVariantMap();
  m_message = WorkspaceScene::validate(p);
  if (m_message.isEmpty()) {
    m_name = p["name"].toString();
    m_entries = p["entries"].toList();
    m_saved = p;
    m_pending.clear();
    clearPlan();
  }
  emit changed();
}
void WorkspaceProfiles::previewLaunch() {
  if (m_busy || pending())
    return;
  clearPlan();
  m_message = WorkspaceScene::validate(profile());
  if (!m_message.isEmpty()) {
    emit changed();
    return;
  }
  work(
      [paths = m_paths, runner = m_runner,
       entries = m_entries](const auto &cancel) {
        auto state = inspect(paths, runner, cancel);
        if (state.contains("error"))
          return state;
        QVariantList rows;
        QStringList lines;
        for (const auto &v : entries) {
          auto row = v.toMap();
          auto app = by(state["catalog"].toList(), "id", row["desktop"]);
          if (app.isEmpty())
            return error(tr("Application is unavailable: %1")
                             .arg(row["desktop"].toString()));
          auto target = WorkspaceScene::target(state["targets"].toList(),
                                               row["target"].toString());
          if (!row["target"].toString().isEmpty() && target.isEmpty())
            return error(tr("A saved target monitor is missing. Refresh and "
                            "choose a connected monitor."));
          auto window = WorkspaceScene::chooseWindow(state["clients"].toList(),
                                                     row["class"].toString());
          row["app"] = app;
          row["targetInfo"] = target;
          row["window"] = window;
          QStringList before;
          for (const auto &w : state["clients"].toList())
            before << w.toMap()["address"].toString();
          row["before"] = before;
          rows << row;
          lines << (window.isEmpty()
                        ? tr("Launch %1").arg(app["name"].toString())
                        : tr("Reuse %1 — %2 [%3]")
                              .arg(app["name"].toString(),
                                   window["title"].toString(),
                                   window["address"].toString()));
          if (!target.isEmpty())
            lines << tr("  Placement after a separate review: %1")
                         .arg(target["label"].toString());
        }
        return QVariantMap{{"rows", rows}, {"review", lines.join('\n')}};
      },
      [this](const QVariantMap &r) {
        m_message = r["error"].toString();
        if (m_message.isEmpty()) {
          m_plan = r["rows"].toList();
          m_review = r["review"].toString();
          m_kind = "launch";
          emit reviewReady();
        }
      });
}
void WorkspaceProfiles::previewPlacement() {
  if (m_busy || !pending())
    return;
  clearPlan();
  work(
      [paths = m_paths, runner = m_runner,
       pending = m_pending](const auto &cancel) {
        auto state = inspect(paths, runner, cancel);
        if (state.contains("error"))
          return state;
        QVariantList rows;
        QStringList lines;
        for (const auto &v : pending) {
          auto row = v.toMap();
          auto target = WorkspaceScene::target(state["targets"].toList(),
                                               row["target"].toString());
          if (target.isEmpty())
            return error(tr("A saved target monitor is missing. Refresh and "
                            "choose a connected monitor."));
          auto expected = row["window"].toMap();
          auto window =
              expected.isEmpty()
                  ? WorkspaceScene::chooseWindow(state["clients"].toList(),
                                                 row["class"].toString(),
                                                 row["before"].toStringList())
                  : by(state["clients"].toList(), "address",
                       expected["address"]);
          if (window.isEmpty() ||
              (!expected.isEmpty() &&
               !WorkspaceScene::sameWindow(expected, window)))
            return error(tr("Waiting for a matching window for %1. Review "
                            "again when it is ready; nothing was moved.")
                             .arg(row["app"].toMap()["name"].toString()));
          if (window["pinned"].toBool() ||
              !window["grouped"].toList().isEmpty())
            return error(
                tr("Unpin or ungroup the selected window before placement."));
          for (const auto &w : state["workspaces"].toList()) {
            auto ws = w.toMap();
            if (ws["id"] == target["workspace"] &&
                ws["monitor"] != target["monitor"])
              return error(tr("A target workspace is on a different monitor. "
                              "Restore it there before placement."));
          }
          row["window"] = window;
          row["targetInfo"] = target;
          rows << row;
          lines << tr("Move %1 [%2] to %3")
                       .arg(window["title"].toString(),
                            window["address"].toString(),
                            target["label"].toString());
        }
        return QVariantMap{{"rows", rows}, {"review", lines.join('\n')}};
      },
      [this](const QVariantMap &r) {
        m_message = r["error"].toString();
        if (m_message.isEmpty()) {
          m_plan = r["rows"].toList();
          m_review = r["review"].toString();
          m_kind = "placement";
          emit reviewReady();
        }
      });
}
QString WorkspaceProfiles::placementCode(const QVariantMap &window,
                                         const QVariantMap &target) {
  const auto move =
      WorkspaceScene::moveExpression(window, target["workspace"].toInt());
  const auto monitor = target["monitor"].toString();
  if (move.isEmpty() ||
      !QRegularExpression("^[A-Za-z0-9_.-]{1,128}$")
           .match(monitor)
           .hasMatch() ||
      window["pid"].toLongLong() < 1)
    return {};
  // All selectors are validated or encoded as Lua decimal byte escapes, never
  // executable input.
  return QString("local w=hl.get_window(%1); local m=hl.get_monitor(%2); if "
                 "not w or not m or w.pid~=%3 then error('Window or monitor "
                 "changed') end; local ws=hl.get_workspace(%4); if ws and "
                 "ws.monitor.name~=%2 then error('Workspace monitor changed') "
                 "end; if not ws then "
                 "hl.dispatch(hl.dsp.window.move({monitor=%2,follow=false,"
                 "window=%1})) end; hl.dispatch(%5)")
      .arg(luaString("address:" + window["address"].toString()),
           luaString(monitor))
      .arg(window["pid"].toLongLong())
      .arg(target["workspace"].toInt())
      .arg(move);
}
void WorkspaceProfiles::confirm() {
  if (m_busy || m_plan.isEmpty())
    return;
  const auto plan = m_plan;
  const auto kind = m_kind;
  clearPlan();
  work(
      [paths = m_paths, runner = m_runner, plan, kind](const auto &cancel) {
        if (!QDir().mkpath(paths.store))
          return error(tr("Cannot create the workspace profile folder."));
        QLockFile lock(paths.store + "/.launch.lock");
        if (!lock.tryLock())
          return error(tr("Another workspace operation is in progress."));
        auto state = inspect(paths, runner, cancel);
        if (state.contains("error"))
          return state;
        for (const auto &v : plan) {
          const auto row = v.toMap();
          auto app = by(state["catalog"].toList(), "id", row["desktop"]);
          if (app["hash"] != row["app"].toMap()["hash"])
            return error(tr(
                "An application launcher changed after review. Review again."));
          auto expected = row["window"].toMap();
          if (kind == "launch" && expected.isEmpty() &&
              !WorkspaceScene::chooseWindow(state["clients"].toList(),
                                            row["class"].toString())
                   .isEmpty())
            return error(tr("An application window appeared after review. "
                            "Review again to reuse it."));
          if (!expected.isEmpty() &&
              !WorkspaceScene::sameWindow(expected,
                                          by(state["clients"].toList(),
                                             "address", expected["address"])))
            return error(tr("A reviewed window changed. Review again."));
          if (!row["target"].toString().isEmpty() &&
              WorkspaceScene::target(state["targets"].toList(),
                                     row["target"].toString()) !=
                  row["targetInfo"].toMap())
            return error(tr("A target monitor changed. Review again."));
        }
        QVariantList pending;
        int completed = 0;
        for (const auto &v : plan) {
          auto row = v.toMap();
          if (cancel->load())
            return QVariantMap{
                {"error", tr("Workspace operation cancelled after %1 actions. "
                             "Already launched apps remain open.")
                              .arg(completed)},
                {"pending", pending}};
          Reply r{true, {}};
          if (kind == "launch") {
            if (row["window"].toMap().isEmpty())
              r = runner("gio",
                         {"launch", row["app"].toMap()["path"].toString()},
                         cancel);
            if (!row["target"].toString().isEmpty())
              pending << row;
          } else {
            auto fresh = inspect(paths, runner, cancel);
            auto window = by(fresh["clients"].toList(), "address",
                             row["window"].toMap()["address"]);
            if (fresh.contains("error") ||
                WorkspaceScene::target(fresh["targets"].toList(),
                                       row["target"].toString()) !=
                    row["targetInfo"].toMap() ||
                !WorkspaceScene::sameWindow(row["window"].toMap(), window) ||
                window["workspace"].toMap() !=
                    row["window"].toMap()["workspace"].toMap())
              return error(tr("Window state changed during placement. Earlier "
                              "moves remain; review again."));
            const auto code = placementCode(window, row["targetInfo"].toMap());
            if (code.isEmpty())
              return error(tr("Invalid placement request."));
            r = runner("hyprctl", {"eval", code}, cancel);
            if (r.ok) {
              auto after = inspect(paths, runner, cancel);
              auto moved =
                  by(after["clients"].toList(), "address", window["address"]);
              auto ws = by(after["workspaces"].toList(), "id",
                           row["targetInfo"].toMap()["workspace"]);
              if (!WorkspaceScene::sameWindow(window, moved) ||
                  moved["workspace"].toMap()["id"] !=
                      row["targetInfo"].toMap()["workspace"] ||
                  ws["monitor"] != row["targetInfo"].toMap()["monitor"])
                r = {false, "The compositor did not confirm the target "
                            "workspace and monitor"};
            }
          }
          if (!r.ok)
            return QVariantMap{
                {"error", tr("Stopped after %1 actions: %2. Earlier launches "
                             "or moves remain.")
                              .arg(completed)
                              .arg(QString::fromUtf8(r.output).left(500))},
                {"pending", pending}};
          ++completed;
        }
        return QVariantMap{
            {"pending", pending},
            {"message", kind == "launch"
                            ? tr("Launch requests finished. Review placement "
                                 "once the app windows are ready.")
                            : tr("Reviewed window placements completed.")}};
      },
      [this, kind, plan](const QVariantMap &r) {
        m_message = r.value("error", r.value("message")).toString();
        if (kind == "launch")
          m_pending = r["pending"].toList();
        else if (!r.contains("error"))
          m_pending.clear();
        else
          m_pending = plan;
      });
}
