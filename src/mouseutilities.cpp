#include "mouseutilities.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStringDecoder>
#include <QThread>
#include <cmath>
#include <limits>

namespace {
QByteArray readBounded(const QString &path, bool *okOut = nullptr,
                       qint64 limit = 262144) {
  QFileInfo info(path);
  if (info.isSymLink()) {
    if (okOut)
      *okOut = false;
    return {};
  }
  if (!info.exists()) {
    if (okOut)
      *okOut = true;
    return {};
  }
  QFile f(path);
  if (!info.isFile() || !f.open(QIODevice::ReadOnly)) {
    if (okOut)
      *okOut = false;
    return {};
  }
  const QByteArray data = f.read(limit + 1);
  const bool valid = data.size() <= limit;
  if (okOut)
    *okOut = valid;
  return valid ? data : QByteArray();
}

bool writeAtomic(const QString &path, const QByteArray &bytes) {
  QFileInfo info(path);
  if (info.isSymLink() || !QDir().mkpath(info.absolutePath()))
    return false;
  QSaveFile out(path);
  out.setDirectWriteFallback(false);
  return out.open(QIODevice::WriteOnly) &&
         out.write(bytes) == bytes.size() && out.commit();
}

QString sha256Hex(const QByteArray &bytes) {
  return QString::fromLatin1(
      QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

bool isStrictInt(const QVariant &v, int low, int high) {
  return v.metaType().id() != QMetaType::QString &&
         v.metaType().id() != QMetaType::Bool && v.canConvert<double>() &&
         std::isfinite(v.toDouble()) && v.toDouble() == v.toInt() &&
         v.toInt() >= low && v.toInt() <= high;
}

QVariantMap defaultCursorMap() {
  return {
      {"inactive_timeout", 0},
      {"hide_on_key_press", true},
      {"no_warps", false},
      {"warp_on_change_workspace", 1},
  };
}
} // namespace

QString MouseUtilities::validateSettings(const QVariantMap &s) {
  const QStringList expected{"hide_on_key_press", "inactive_timeout",
                             "no_warps", "warp_on_change_workspace"};
  auto keys = s.keys();
  keys.sort();
  if (keys != expected)
    return tr("Invalid cursor settings fields.");
  if (!isStrictInt(s["inactive_timeout"], 0, 60))
    return tr("Auto-hide timeout must be between 0 and 60 seconds.");
  if (s["hide_on_key_press"].metaType().id() != QMetaType::Bool ||
      s["no_warps"].metaType().id() != QMetaType::Bool)
    return tr("Cursor boolean options must be true or false.");
  if (!isStrictInt(s["warp_on_change_workspace"], 0, 2))
    return tr("Workspace warp policy must be 0 (off), 1 (on), or 2 (force).");
  return {};
}

QString MouseUtilities::luaConfig(const QVariantMap &s) {
  if (!validateSettings(s).isEmpty())
    return {};
  return QString("hl.config({cursor={inactive_timeout=%1,hide_on_key_press=%2,"
                 "no_warps=%3,warp_on_change_workspace=%4}})")
      .arg(s["inactive_timeout"].toInt())
      .arg(s["hide_on_key_press"].toBool() ? "true" : "false")
      .arg(s["no_warps"].toBool() ? "true" : "false")
      .arg(s["warp_on_change_workspace"].toInt());
}

QByteArray MouseUtilities::mergeInputLua(const QByteArray &original,
                                         const QVariantMap &settings,
                                         QString &error) {
  error = validateSettings(settings);
  if (!error.isEmpty())
    return {};
  QStringDecoder decoder(QStringDecoder::Utf8);
  decoder(original);
  if (original.size() > 262144 || decoder.hasError() ||
      original.contains('\0')) {
    error = tr("input.lua must be UTF-8 text, up to 256 KiB.");
    return {};
  }
  const QByteArray begin = "-- BEGIN WESTFARTHING JERBOA\n",
                   end = "-- END WESTFARTHING JERBOA\n";
  const int start = original.indexOf(begin), stop = original.indexOf(end);
  if (original.count("-- BEGIN WESTFARTHING JERBOA") != original.count(begin) ||
      original.count("-- END WESTFARTHING JERBOA") != original.count(end) ||
      (start < 0) != (stop < 0) ||
      (start >= 0 &&
       (stop < start || original.indexOf(begin, start + 1) >= 0 ||
        original.indexOf(end, stop + 1) >= 0 ||
        (start > 0 && original[start - 1] != '\n')))) {
    error = tr("The Jerboa configuration markers in input.lua are damaged.");
    return {};
  }
  const QByteArray block = begin + luaConfig(settings).toUtf8() + '\n' + end;
  const QByteArray result =
      start >= 0
          ? original.left(start) + block + original.mid(stop + end.size())
          : original +
                (original.isEmpty() || original.endsWith('\n')
                     ? QByteArray()
                     : QByteArray("\n")) +
                block;
  if (result.size() > 262144) {
    error = tr("input.lua must be UTF-8 text, up to 256 KiB.");
    return {};
  }
  return result;
}

QVariantList MouseUtilities::parseMonitors(const QByteArray &jsonBytes,
                                           QRect *boundsOut) {
  QVariantList out;
  const auto doc = QJsonDocument::fromJson(jsonBytes);
  if (!doc.isArray()) {
    if (boundsOut)
      *boundsOut = {};
    return out;
  }
  int minX = std::numeric_limits<int>::max();
  int minY = std::numeric_limits<int>::max();
  int maxRight = std::numeric_limits<int>::min();
  int maxBottom = std::numeric_limits<int>::min();

  for (const auto &v : doc.array()) {
    const auto obj = v.toObject();
    const QString name = obj["name"].toString().trimmed();
    int w = obj["width"].toInt();
    int h = obj["height"].toInt();
    const int x = obj["x"].toInt();
    const int y = obj["y"].toInt();
    const int transform = obj["transform"].toInt();
    double scale = obj["scale"].toDouble(1.0);
    if (name.isEmpty() || w <= 0 || h <= 0)
      continue;
    if (!std::isfinite(scale) || scale < 0.25 || scale > 8.0)
      scale = 1.0;
    if (transform % 2 != 0)
      std::swap(w, h);
    const int logicalW = std::max(1, qRound(w / scale));
    const int logicalH = std::max(1, qRound(h / scale));

    minX = std::min(minX, x);
    minY = std::min(minY, y);
    maxRight = std::max(maxRight, x + logicalW);
    maxBottom = std::max(maxBottom, y + logicalH);

    out.append(QVariantMap{
        {"name", name},
        {"description", obj["description"].toString()},
        {"x", x},
        {"y", y},
        {"width", logicalW},
        {"height", logicalH},
        {"scale", scale},
        {"focused", obj["focused"].toBool()},
    });
  }
  if (boundsOut) {
    *boundsOut = out.isEmpty()
                     ? QRect()
                     : QRect(minX, minY, std::max(1, maxRight - minX),
                             std::max(1, maxBottom - minY));
  }
  return out;
}

bool MouseUtilities::parseCursorPos(const QByteArray &jsonBytes,
                                    QPoint *posOut) {
  const auto doc = QJsonDocument::fromJson(jsonBytes);
  if (!doc.isObject())
    return false;
  const auto obj = doc.object();
  if (!obj.contains("x") || !obj.contains("y"))
    return false;
  if (posOut)
    *posOut = QPoint(qRound(obj["x"].toDouble()), qRound(obj["y"].toDouble()));
  return true;
}

QPoint MouseUtilities::clampToNearestMonitor(const QVariantList &monitors,
                                             int x, int y,
                                             QString *monitorOut) {
  if (monitors.isEmpty()) {
    if (monitorOut)
      monitorOut->clear();
    return {x, y};
  }
  QPoint best(x, y);
  QString bestName;
  qint64 bestDistSq = std::numeric_limits<qint64>::max();

  for (const auto &v : monitors) {
    const auto m = v.toMap();
    const int mx = m["x"].toInt();
    const int my = m["y"].toInt();
    const int mw = std::max(1, m["width"].toInt());
    const int mh = std::max(1, m["height"].toInt());
    const int cx = qBound(mx, x, mx + mw - 1);
    const int cy = qBound(my, y, my + mh - 1);
    const qint64 dx = qint64(x) - cx;
    const qint64 dy = qint64(y) - cy;
    const qint64 distSq = dx * dx + dy * dy;
    if (distSq < bestDistSq) {
      bestDistSq = distSq;
      best = QPoint(cx, cy);
      bestName = m["name"].toString();
    }
  }
  if (monitorOut)
    *monitorOut = bestName;
  return best;
}

QPoint MouseUtilities::computeEdgeWrap(const QVariantList &monitors,
                                       const QPoint &current,
                                       const QString &direction) {
  if (monitors.isEmpty())
    return current;
  int minX = std::numeric_limits<int>::max();
  int minY = std::numeric_limits<int>::max();
  int maxRight = std::numeric_limits<int>::min();
  int maxBottom = std::numeric_limits<int>::min();
  for (const auto &v : monitors) {
    const auto m = v.toMap();
    minX = std::min(minX, m["x"].toInt());
    minY = std::min(minY, m["y"].toInt());
    maxRight = std::max(maxRight, m["x"].toInt() + m["width"].toInt());
    maxBottom = std::max(maxBottom, m["y"].toInt() + m["height"].toInt());
  }
  QPoint target = current;
  if (direction == "left")
    target.setX(maxRight - 2);
  else if (direction == "right")
    target.setX(minX + 1);
  else if (direction == "up")
    target.setY(maxBottom - 2);
  else if (direction == "down")
    target.setY(minY + 1);
  return clampToNearestMonitor(monitors, target.x(), target.y());
}

QVariantMap MouseUtilities::inspectCursorSettings(
    const Runner &runner, const std::shared_ptr<std::atomic_bool> &cancel) {
  QVariantMap out;
  auto readInt = [&](const QString &opt, int *dest) -> bool {
    const auto r = runner("hyprctl", {"-j", "getoption", "cursor:" + opt}, cancel);
    const auto obj = QJsonDocument::fromJson(r.output).object();
    if (!r.ok || (!obj.contains("int") && !obj.contains("float")))
      return false;
    *dest = obj.contains("int") ? int(obj["int"].toInteger())
                                : qRound(obj["float"].toDouble());
    return true;
  };
  int timeout = 0, hideKey = 1, noWarps = 0, warpWs = 1;
  if (!readInt("inactive_timeout", &timeout) ||
      !readInt("hide_on_key_press", &hideKey) ||
      !readInt("no_warps", &noWarps) ||
      !readInt("warp_on_change_workspace", &warpWs)) {
    return {{"error", tr("Cannot read active Hyprland cursor settings.")}};
  }
  out["inactive_timeout"] = qBound(0, timeout, 60);
  out["hide_on_key_press"] = (hideKey != 0);
  out["no_warps"] = (noWarps != 0);
  out["warp_on_change_workspace"] = qBound(0, warpWs, 2);
  return out;
}

QVariantList MouseUtilities::capabilityMatrix() {
  return {
      QVariantMap{
          {"id", "auto-hide-cursor"},
          {"name", tr("Auto Hide Cursor")},
          {"status", "supported"},
          {"statusLabel", tr("Supported")},
          {"detail",
           tr("Configures Hyprland cursor:inactive_timeout (0–60 s) and hide_on_key_press with 30-second trials, persistent Keep, and restore.")},
      },
      QVariantMap{
          {"id", "mouse-jump"},
          {"name", tr("Mouse Jump")},
          {"status", "supported"},
          {"statusLabel", tr("Supported")},
          {"detail",
           tr("Displays a scaled multi-monitor map with click/keyboard pointer relocation via hyprctl dispatch movecursor and headless mouse-jump.")},
      },
      QVariantMap{
          {"id", "cursor-wrap"},
          {"name", tr("CursorWrap")},
          {"status", "partial"},
          {"statusLabel", tr("Partial")},
          {"detail",
           tr("Configures Hyprland focus/workspace warp policy and provides explicit opposite-edge wrap commands; passive continuous edge wrapping requires a compositor plugin.")},
      },
      QVariantMap{
          {"id", "find-my-mouse"},
          {"name", tr("Find My Mouse")},
          {"status", "partial"},
          {"statusLabel", tr("Partial")},
          {"detail",
           tr("Locates the active monitor and coordinates on demand and pulses compositor cursor zoom reversibly; background shake-to-find polling is omitted.")},
      },
      QVariantMap{
          {"id", "mouse-pointer-crosshairs"},
          {"name", tr("Mouse Pointer Crosshairs")},
          {"status", "unsupported"},
          {"statusLabel", tr("Wayland-restricted")},
          {"detail",
           tr("Full-screen pointer-following crosshair guides are not built into Hyprland 0.57 and Wayland isolates background clients from global pointer motion.")},
      },
      QVariantMap{
          {"id", "mouse-highlighter"},
          {"name", tr("Mouse Highlighter")},
          {"status", "unsupported"},
          {"statusLabel", tr("Wayland-restricted")},
          {"detail",
           tr("Live click indicators across other Wayland windows require privileged /dev/input capture and a click-through layer-shell daemon.")},
      },
      QVariantMap{
          {"id", "mouse-button-lock"},
          {"name", tr("Mouse Button Lock")},
          {"status", "unsupported"},
          {"statusLabel", tr("Wayland-restricted")},
          {"detail",
           tr("Synthesizing held mouse drags across Wayland clients requires a virtual-pointer daemon; physical mouse button lock is not emulated here.")},
      },
  };
}

QJsonObject MouseUtilities::statusSnapshot(const Runner &runner) {
  const auto cancel = std::make_shared<std::atomic_bool>(false);
  const auto monRes = runner("hyprctl", {"-j", "monitors"}, cancel);
  const auto posRes = runner("hyprctl", {"-j", "cursorpos"}, cancel);
  QRect bounds;
  const QVariantList mons =
      monRes.ok ? parseMonitors(monRes.output, &bounds) : QVariantList();
  QPoint pos(0, 0);
  const bool posOk = posRes.ok && parseCursorPos(posRes.output, &pos);
  QString monName;
  if (posOk && !mons.isEmpty())
    clampToNearestMonitor(mons, pos.x(), pos.y(), &monName);
  const QVariantMap curSettings = inspectCursorSettings(runner, cancel);
  const bool hyprOk = monRes.ok && posOk && !curSettings.contains("error");

  QJsonArray capsJson, monsJson;
  for (const auto &c : capabilityMatrix())
    capsJson.append(QJsonObject::fromVariantMap(c.toMap()));
  for (const auto &m : mons)
    monsJson.append(QJsonObject::fromVariantMap(m.toMap()));

  return {
      {"hyprlandAvailable", hyprOk},
      {"cursor", QJsonObject{{"x", pos.x()}, {"y", pos.y()}, {"monitor", monName}}},
      {"monitors", monsJson},
      {"settings", hyprOk ? QJsonObject::fromVariantMap(curSettings)
                          : QJsonObject()},
      {"capabilities", capsJson},
  };
}

QJsonObject MouseUtilities::jumpCommand(const Runner &runner,
                                        const QString &monitor,
                                        const QString &edge, bool hasCoords,
                                        int x, int y) {
  const auto cancel = std::make_shared<std::atomic_bool>(false);
  const auto monRes = runner("hyprctl", {"-j", "monitors"}, cancel);
  const auto mons = monRes.ok ? parseMonitors(monRes.output) : QVariantList();
  if (!monRes.ok || mons.isEmpty()) {
    return {{"ok", false},
            {"error", tr("Hyprland monitors are unavailable.")}};
  }
  QPoint target(0, 0);
  QString targetMon;
  if (!monitor.isEmpty()) {
    bool found = false;
    for (const auto &v : mons) {
      const auto m = v.toMap();
      if (m["name"].toString() == monitor) {
        target = QPoint(m["x"].toInt() + m["width"].toInt() / 2,
                        m["y"].toInt() + m["height"].toInt() / 2);
        targetMon = monitor;
        found = true;
        break;
      }
    }
    if (!found)
      return {{"ok", false},
              {"error", tr("Monitor %1 was not found.").arg(monitor)}};
  } else if (!edge.isEmpty()) {
    const auto posRes = runner("hyprctl", {"-j", "cursorpos"}, cancel);
    QPoint cur(0, 0);
    if (!posRes.ok || !parseCursorPos(posRes.output, &cur))
      return {{"ok", false},
              {"error", tr("Could not read current pointer position.")}};
    target = computeEdgeWrap(mons, cur, edge);
    clampToNearestMonitor(mons, target.x(), target.y(), &targetMon);
  } else if (hasCoords) {
    target = clampToNearestMonitor(mons, x, y, &targetMon);
  } else {
    return {{"ok", false}, {"error", tr("Specify --monitor, --edge, or --x/--y.")}};
  }

  const auto moveRes = runner(
      "hyprctl",
      {"dispatch", "movecursor", QString::number(target.x()),
       QString::number(target.y())},
      cancel);
  if (!moveRes.ok) {
    return {{"ok", false}, {"error", tr("Could not move the pointer.")}};
  }
  return {
      {"ok", true},
      {"x", target.x()},
      {"y", target.y()},
      {"monitor", targetMon},
  };
}

MouseUtilities::MouseUtilities(QObject *parent)
    : MouseUtilities(
          {QStandardPaths::writableLocation(
               QStandardPaths::GenericDataLocation) +
               "/westfarthing/jerboa",
           QStandardPaths::writableLocation(
               QStandardPaths::GenericConfigLocation) +
               "/hypr/input.lua"},
          WorkspaceProfiles::run, parent) {}

MouseUtilities::MouseUtilities(Paths paths, Runner runner, QObject *parent)
    : QObject(parent), m_paths(std::move(paths)), m_runner(std::move(runner)),
      m_settings(defaultCursorMap()), m_baseline(defaultCursorMap()) {
  m_trialTimer.setSingleShot(true);
  m_trialTimer.setInterval(30000);
  connect(&m_trialTimer, &QTimer::timeout, this, &MouseUtilities::revertTrial);

  m_locateTimer.setSingleShot(true);
  m_locateTimer.setInterval(900);
  connect(&m_locateTimer, &QTimer::timeout, this, [this] {
    const auto cancel = std::make_shared<std::atomic_bool>(false);
    m_runner("hyprctl",
             {"keyword", "cursor:zoom_factor",
              QString::number(m_savedZoom, 'f', 2)},
             cancel);
    m_locating = false;
    m_locateLocker.reset();
    m_message = tr("Restored compositor zoom after locating pointer.");
    emit changed();
  });
  updateCanRestore();
}

MouseUtilities::~MouseUtilities() {
  const auto cancel = std::make_shared<std::atomic_bool>(false);
  if (m_locating) {
    m_locateTimer.stop();
    m_runner("hyprctl",
             {"keyword", "cursor:zoom_factor",
              QString::number(m_savedZoom, 'f', 2)},
             cancel);
  }
  if (m_trial && m_hyprlandReady) {
    m_trialTimer.stop();
    const QString code = luaConfig(m_baseline);
    if (!code.isEmpty())
      m_runner("hyprctl", {"eval", code}, cancel);
  }
}

QVariantMap MouseUtilities::desktopBounds() const {
  return {
      {"x", m_bounds.x()},
      {"y", m_bounds.y()},
      {"width", std::max(1, m_bounds.width())},
      {"height", std::max(1, m_bounds.height())},
  };
}

void MouseUtilities::updateCanRestore() {
  bool ok = false;
  const QByteArray bytes =
      readBounded(m_paths.storeDir + "/recovery.json", &ok);
  const auto obj = QJsonDocument::fromJson(bytes).object();
  m_canRestore = ok && !bytes.isEmpty() && obj.contains("writtenHash");
}

void MouseUtilities::runAsync(
    std::function<QVariantMap(const std::shared_ptr<std::atomic_bool> &)> job,
    std::function<void(const QVariantMap &)> done) {
  if (m_busy)
    return;
  m_busy = true;
  emit changed();
  auto result = std::make_shared<QVariantMap>();
  auto locker = std::make_shared<QEventLoopLocker>();
  auto *worker = QThread::create([job, result, locker] {
    *result = job(std::make_shared<std::atomic_bool>(false));
  });
  connect(worker, &QThread::finished, this, [this, result, done, locker] {
    m_busy = false;
    updateCanRestore();
    done(*result);
    emit changed();
  });
  connect(worker, &QThread::finished, worker, &QObject::deleteLater);
  worker->start();
}

void MouseUtilities::refresh() {
  if (m_trial)
    return;
  const auto runner = m_runner;
  runAsync(
      [runner](const std::shared_ptr<std::atomic_bool> &cancel) {
        const auto monRes = runner("hyprctl", {"-j", "monitors"}, cancel);
        const auto posRes = runner("hyprctl", {"-j", "cursorpos"}, cancel);
        const auto cur = inspectCursorSettings(runner, cancel);
        QRect bounds;
        const auto mons =
            monRes.ok ? parseMonitors(monRes.output, &bounds) : QVariantList();
        QPoint pos(0, 0);
        const bool posOk = posRes.ok && parseCursorPos(posRes.output, &pos);
        if (!monRes.ok || !posOk || cur.contains("error") || mons.isEmpty()) {
          return QVariantMap{{"ok", false}};
        }
        QString monName;
        clampToNearestMonitor(mons, pos.x(), pos.y(), &monName);
        return QVariantMap{
            {"ok", true},
            {"monitors", mons},
            {"bounds", QVariantMap{{"x", bounds.x()},
                                   {"y", bounds.y()},
                                   {"w", bounds.width()},
                                   {"h", bounds.height()}}},
            {"x", pos.x()},
            {"y", pos.y()},
            {"monitor", monName},
            {"settings", cur},
        };
      },
      [this](const QVariantMap &res) {
        if (!res["ok"].toBool()) {
          m_hyprlandReady = false;
          m_monitors.clear();
          m_bounds = {};
          m_cursorMonitor.clear();
          m_message = tr(
              "Hyprland session unavailable. Capability status is shown below; start inside Hyprland for live pointer tools.");
          return;
        }
        m_hyprlandReady = true;
        m_monitors = res["monitors"].toList();
        const auto b = res["bounds"].toMap();
        m_bounds = QRect(b["x"].toInt(), b["y"].toInt(), b["w"].toInt(),
                         b["h"].toInt());
        m_cursor = QPoint(res["x"].toInt(), res["y"].toInt());
        m_cursorMonitor = res["monitor"].toString();
        m_settings = res["settings"].toMap();
        m_baseline = m_settings;
        m_message =
            tr("Pointer at %1, %2 on %3.")
                .arg(m_cursor.x())
                .arg(m_cursor.y())
                .arg(m_cursorMonitor.isEmpty() ? QStringLiteral("—")
                                               : m_cursorMonitor);
      });
}

void MouseUtilities::setSetting(const QString &key, const QVariant &value) {
  if (!m_settings.contains(key) || m_trial)
    return;
  QVariantMap candidate = m_settings;
  candidate[key] = value;
  const QString err = validateSettings(candidate);
  if (!err.isEmpty()) {
    m_message = err;
    emit changed();
    return;
  }
  m_settings = candidate;
  emit changed();
}

void MouseUtilities::startTrial() {
  if (!m_hyprlandReady || m_trial)
    return;
  const QString err = validateSettings(m_settings);
  if (!err.isEmpty()) {
    m_message = err;
    emit changed();
    return;
  }
  const auto runner = m_runner;
  const QVariantMap target = m_settings;
  runAsync(
      [runner, target](const std::shared_ptr<std::atomic_bool> &cancel) {
        const QString code = luaConfig(target);
        if (code.isEmpty() || !runner("hyprctl", {"eval", code}, cancel).ok) {
          return QVariantMap{
              {"error", tr("Could not apply temporary cursor settings.")}};
        }
        const auto verify = inspectCursorSettings(runner, cancel);
        if (verify != target) {
          return QVariantMap{
              {"error", tr("Hyprland did not confirm the cursor settings.")}};
        }
        return QVariantMap{{"ok", true}};
      },
      [this](const QVariantMap &res) {
        if (!res["ok"].toBool()) {
          m_message = res["error"].toString();
          return;
        }
        m_trial = true;
        m_trialLocker = std::make_shared<QEventLoopLocker>();
        m_trialTimer.start();
        m_message = tr(
            "Testing cursor settings for 30 seconds. Choose Keep to save or Revert to restore immediately.");
      });
}

void MouseUtilities::revertTrial() {
  if (!m_trial)
    return;
  m_trialTimer.stop();
  const auto runner = m_runner;
  const QVariantMap base = m_baseline;
  runAsync(
      [runner, base](const std::shared_ptr<std::atomic_bool> &cancel) {
        const QString code = luaConfig(base);
        const bool ok =
            !code.isEmpty() && runner("hyprctl", {"eval", code}, cancel).ok;
        return QVariantMap{{"ok", ok}};
      },
      [this](const QVariantMap &res) {
        m_trial = false;
        m_trialLocker.reset();
        m_settings = m_baseline;
        m_message = res["ok"].toBool()
                        ? tr("Reverted temporary cursor settings.")
                        : tr("Could not confirm cursor settings revert.");
      });
}

void MouseUtilities::keepSettings() {
  if (!m_trial || !m_hyprlandReady)
    return;
  m_trialTimer.stop();
  const auto runner = m_runner;
  const Paths paths = m_paths;
  const QVariantMap target = m_settings;
  const QVariantMap previousRuntime = m_baseline;
  runAsync(
      [runner, paths, target,
       previousRuntime](const std::shared_ptr<std::atomic_bool> &cancel) {
        bool readOk = false;
        const bool existed = QFileInfo::exists(paths.inputLua);
        const QByteArray original = readBounded(paths.inputLua, &readOk);
        if (!readOk) {
          return QVariantMap{
              {"error", tr("Cannot read ~/.config/hypr/input.lua safely.")}};
        }
        QString mergeErr;
        const QByteArray merged = mergeInputLua(original, target, mergeErr);
        if (!mergeErr.isEmpty())
          return QVariantMap{{"error", mergeErr}};

        const QJsonObject recovery{
            {"existed", existed},
            {"originalBase64", QString::fromLatin1(original.toBase64())},
            {"writtenHash", sha256Hex(merged)},
            {"previousSettings", QJsonObject::fromVariantMap(previousRuntime)},
        };
        if (!writeAtomic(paths.storeDir + "/recovery.json",
                         QJsonDocument(recovery).toJson())) {
          return QVariantMap{
              {"error", tr("Could not write Jerboa recovery backup.")}};
        }
        if (!writeAtomic(paths.inputLua, merged)) {
          return QVariantMap{
              {"error", tr("Could not save ~/.config/hypr/input.lua.")}};
        }
        const QString code = luaConfig(target);
        if (!runner("hyprctl", {"eval", code}, cancel).ok) {
          return QVariantMap{
              {"error", tr("Saved input.lua, but live Hyprland apply failed.")}};
        }
        return QVariantMap{{"ok", true}};
      },
      [this](const QVariantMap &res) {
        if (!res["ok"].toBool()) {
          m_message = res["error"].toString();
          return;
        }
        m_trial = false;
        m_trialLocker.reset();
        m_baseline = m_settings;
        m_message = tr("Saved cursor policy to ~/.config/hypr/input.lua.");
      });
}

void MouseUtilities::restorePrevious() {
  if (m_trial || !m_canRestore)
    return;
  const auto runner = m_runner;
  const Paths paths = m_paths;
  runAsync(
      [runner, paths](const std::shared_ptr<std::atomic_bool> &cancel) {
        bool recOk = false;
        const QByteArray recBytes =
            readBounded(paths.storeDir + "/recovery.json", &recOk);
        if (!recOk || recBytes.isEmpty())
          return QVariantMap{{"error", tr("No recovery record is available.")}};
        const auto rec = QJsonDocument::fromJson(recBytes).object();
        bool curOk = false;
        const QByteArray current = readBounded(paths.inputLua, &curOk);
        if (!curOk || sha256Hex(current) != rec["writtenHash"].toString()) {
          return QVariantMap{
              {"error",
               tr("input.lua was modified externally since Jerboa saved it; refusing to overwrite your edits.")}};
        }
        const bool existed = rec["existed"].toBool();
        const QByteArray orig =
            QByteArray::fromBase64(rec["originalBase64"].toString().toLatin1());
        if (existed) {
          if (!writeAtomic(paths.inputLua, orig))
            return QVariantMap{
                {"error", tr("Could not restore ~/.config/hypr/input.lua.")}};
        } else {
          QFile::remove(paths.inputLua);
        }
        const QVariantMap prevSettings =
            rec["previousSettings"].toObject().toVariantMap();
        if (!validateSettings(prevSettings).isEmpty() ||
            !runner("hyprctl", {"eval", luaConfig(prevSettings)}, cancel).ok) {
          return QVariantMap{
              {"error", tr("Restored input.lua, but live Hyprland apply failed.")}};
        }
        QFile::remove(paths.storeDir + "/recovery.json");
        return QVariantMap{{"ok", true}, {"settings", prevSettings}};
      },
      [this](const QVariantMap &res) {
        if (!res["ok"].toBool()) {
          m_message = res["error"].toString();
          return;
        }
        m_settings = res["settings"].toMap();
        m_baseline = m_settings;
        m_message = tr("Restored previous cursor configuration.");
      });
}

void MouseUtilities::jumpTo(double x, double y) {
  if (!m_hyprlandReady || m_monitors.isEmpty() || !std::isfinite(x) ||
      !std::isfinite(y))
    return;
  QString monName;
  const QPoint target =
      clampToNearestMonitor(m_monitors, qRound(x), qRound(y), &monName);
  const auto runner = m_runner;
  runAsync(
      [runner, target](const std::shared_ptr<std::atomic_bool> &cancel) {
        const auto r = runner(
            "hyprctl",
            {"dispatch", "movecursor", QString::number(target.x()),
             QString::number(target.y())},
            cancel);
        if (!r.ok)
          return QVariantMap{{"error", tr("Could not move the pointer.")}};
        const auto posRes = runner("hyprctl", {"-j", "cursorpos"}, cancel);
        QPoint actual = target;
        if (posRes.ok)
          parseCursorPos(posRes.output, &actual);
        return QVariantMap{
            {"ok", true}, {"x", actual.x()}, {"y", actual.y()}};
      },
      [this](const QVariantMap &res) {
        if (!res["ok"].toBool()) {
          m_message = res["error"].toString();
          return;
        }
        m_cursor = QPoint(res["x"].toInt(), res["y"].toInt());
        clampToNearestMonitor(m_monitors, m_cursor.x(), m_cursor.y(),
                              &m_cursorMonitor);
        m_message = tr("Moved pointer to %1, %2 on %3.")
                        .arg(m_cursor.x())
                        .arg(m_cursor.y())
                        .arg(m_cursorMonitor);
      });
}

void MouseUtilities::jumpToMonitor(const QString &name) {
  for (const auto &v : m_monitors) {
    const auto m = v.toMap();
    if (m["name"].toString() == name) {
      jumpTo(m["x"].toInt() + m["width"].toInt() / 2.0,
             m["y"].toInt() + m["height"].toInt() / 2.0);
      return;
    }
  }
}

void MouseUtilities::wrapEdge(const QString &direction) {
  if (!m_hyprlandReady || m_monitors.isEmpty())
    return;
  const QPoint target = computeEdgeWrap(m_monitors, m_cursor, direction);
  jumpTo(target.x(), target.y());
}

void MouseUtilities::locatePointer() {
  if (!m_hyprlandReady)
    return;
  const auto cancel = std::make_shared<std::atomic_bool>(false);
  const auto posRes = m_runner("hyprctl", {"-j", "cursorpos"}, cancel);
  QPoint pos = m_cursor;
  if (posRes.ok && parseCursorPos(posRes.output, &pos)) {
    m_cursor = pos;
    clampToNearestMonitor(m_monitors, m_cursor.x(), m_cursor.y(),
                          &m_cursorMonitor);
  }
  if (!m_locating) {
    const auto zoomRes =
        m_runner("hyprctl", {"-j", "getoption", "cursor:zoom_factor"}, cancel);
    const auto obj = QJsonDocument::fromJson(zoomRes.output).object();
    const double z = obj["float"].toDouble(1.0);
    m_savedZoom = (std::isfinite(z) && z >= 1.0) ? z : 1.0;
  }
  const double pulse = std::min(4.0, std::max(2.0, m_savedZoom + 1.0));
  if (m_runner("hyprctl",
               {"keyword", "cursor:zoom_factor", QString::number(pulse, 'f', 2)},
               cancel)
          .ok) {
    m_locating = true;
    if (!m_locateLocker)
      m_locateLocker = std::make_shared<QEventLoopLocker>();
    m_locateTimer.start();
    m_message = tr("Locating pointer at %1, %2 on %3 (zoom pulse active)…")
                    .arg(m_cursor.x())
                    .arg(m_cursor.y())
                    .arg(m_cursorMonitor);
  } else {
    m_message = tr("Could not trigger compositor zoom pulse.");
  }
  emit changed();
}

void MouseUtilities::resetZoom() {
  m_locateTimer.stop();
  m_locating = false;
  m_locateLocker.reset();
  m_savedZoom = 1.0;
  const auto cancel = std::make_shared<std::atomic_bool>(false);
  if (m_runner("hyprctl", {"keyword", "cursor:zoom_factor", "1.0"}, cancel).ok)
    m_message = tr("Reset compositor cursor zoom to 1.0×.");
  else
    m_message = tr("Could not reset compositor cursor zoom.");
  emit changed();
}
