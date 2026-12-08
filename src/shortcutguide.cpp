#include "shortcutguide.h"
#include "suiteregistry.h"
#include <QDir>
#include <QEventLoopLocker>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QMap>
#include <QProcess>
#include <QStandardPaths>
#include <QThread>

ShortcutCommandResult ShortcutGuide::defaultRun(const QString &program,
                                                const QStringList &args) {
  ShortcutCommandResult out;
  const QString exe = QStandardPaths::findExecutable(program);
  if (exe.isEmpty()) {
    out.error = QStringLiteral("Missing executable: %1").arg(program);
    return out;
  }
  QProcess proc;
  proc.start(exe, args);
  if (!proc.waitForFinished(4000)) {
    proc.kill();
    proc.waitForFinished(500);
    out.error = QStringLiteral("%1 timed out.").arg(program);
    return out;
  }
  out.exitCode =
      proc.exitStatus() == QProcess::NormalExit ? proc.exitCode() : -1;
  out.stdOut = proc.readAllStandardOutput().left(2 * 1024 * 1024);
  return out;
}

QString ShortcutGuide::formatChord(int modmask, const QString &rawKey,
                                   int keycode) {
  QStringList parts;
  if (modmask & 64)
    parts << QStringLiteral("Super");
  if (modmask & 4)
    parts << QStringLiteral("Ctrl");
  if (modmask & 8)
    parts << QStringLiteral("Alt");
  if (modmask & 1)
    parts << QStringLiteral("Shift");

  // Lua binds in Hyprland can include "SUPER + code:20" in key; strip prefix
  // modifiers since modmask already carries them.
  QString key = rawKey.trimmed();
  const int plusIdx = key.lastIndexOf(" + ");
  if (plusIdx >= 0)
    key = key.mid(plusIdx + 3).trimmed();

  static const QMap<int, QString> codeFallbacks{
      {10, "1"},     {11, "2"},      {12, "3"},     {13, "4"},
      {14, "5"},     {15, "6"},      {16, "7"},     {17, "8"},
      {18, "9"},     {19, "0"},      {20, "-"},     {21, "="},
      {34, "["},     {35, "]"},      {49, "`"},     {59, ","},
      {60, "."},     {61, "/"},      {272, "Left mouse drag"},
      {273, "Right mouse drag"}, {274, "Middle mouse"},
  };

  if (key.startsWith("code:")) {
    const int c = key.mid(5).toInt();
    key = codeFallbacks.value(c, key);
  } else if (key.startsWith("mouse:")) {
    const int c = key.mid(6).toInt();
    key = codeFallbacks.value(c, key);
  } else if (key.isEmpty() && keycode > 0) {
    key = codeFallbacks.value(keycode, QString("code:%1").arg(keycode));
  } else if (key == "mouse_down") {
    key = QStringLiteral("Scroll down");
  } else if (key == "mouse_up") {
    key = QStringLiteral("Scroll up");
  }

  if (!key.isEmpty())
    parts << key;
  return parts.join(" + ");
}

QVariantList ShortcutGuide::parseHyprctlBinds(const QByteArray &text) {
  QVariantList list;
  const auto lines = QString::fromUtf8(text).split('\n');
  QMap<QString, QString> fields;
  bool seen = false;

  auto flush = [&] {
    if (!seen)
      return;
    seen = false;
    const int modmask = fields.value("modmask").trimmed().toInt();
    const QString rawKey = fields.value("key").trimmed();
    const int keycode = fields.value("keycode").trimmed().toInt();
    const bool isMouse = fields.value("mouse").trimmed() == "1" ||
                         rawKey.startsWith("mouse:") ||
                         (keycode >= 272 && keycode <= 276);
    const QString desc = fields.value("description").trimmed();
    const QString dispatcher = fields.value("dispatcher").trimmed();
    const QString arg = fields.value("arg").trimmed();
    fields.clear();

    if (rawKey.startsWith("switch:"))
      return;
    const QString chord = formatChord(modmask, rawKey, keycode);
    if (chord.isEmpty())
      return;

    QString action = desc;
    if (action.isEmpty()) {
      action = arg.isEmpty() ? dispatcher : (dispatcher + " " + arg).trimmed();
    }
    if (action.isEmpty())
      return;

    const QString lowerAction = action.toLower();
    const QString lowerDisp = dispatcher.toLower();
    const bool isMove =
        (isMouse && (lowerDisp == "movewindow" ||
                     lowerAction.contains("move window"))) ||
        lowerDisp == "movewindow";
    const bool isResize =
        (isMouse && (lowerDisp == "resizewindow" ||
                     lowerAction.contains("resize window"))) ||
        lowerDisp == "resizewindow";
    const bool isZoom = lowerAction.contains("zoom");

    list.append(QVariantMap{
        {"source", QStringLiteral("desktop")},
        {"group", QStringLiteral("Hyprland / Omarchy")},
        {"keys", chord},
        {"action", action},
        {"detail", dispatcher},
        {"mouse", isMouse},
        {"isMoveDrag", isMouse && isMove},
        {"isResizeDrag", isMouse && isResize},
        {"isZoom", isZoom},
    });
  };

  for (const auto &rawLine : lines) {
    if (rawLine.startsWith("bind")) {
      flush();
      seen = true;
      continue;
    }
    if (seen && rawLine.startsWith('\t')) {
      const int colon = rawLine.indexOf(": ");
      if (colon > 1) {
        fields.insert(rawLine.mid(1, colon - 1).trimmed(),
                      rawLine.mid(colon + 2));
      }
    }
  }
  flush();
  return list;
}

double ShortcutGuide::parseZoomFactor(const QByteArray &jsonText) {
  const auto doc = QJsonDocument::fromJson(jsonText);
  if (!doc.isObject())
    return 1.0;
  const auto obj = doc.object();
  if (obj.contains("float")) {
    const double val = obj["float"].toDouble(1.0);
    return val > 0.0 ? val : 1.0;
  }
  return 1.0;
}

QVariantList ShortcutGuide::westfarthingShortcuts() {
  QVariantList out;
  for (const auto &tool : SuiteRegistry::definitions()) {
    if (tool.cliFlag.isEmpty() && tool.headlessCommands.isEmpty())
      continue;
    const QString title = SuiteRegistry::toolTitle(tool.id);
    const QString summary = SuiteRegistry::toolSummary(tool.id);
    const QString invoke =
        !tool.cliFlag.isEmpty()
            ? QString("westfarthing %1").arg(tool.cliFlag)
            : QString("westfarthing %1").arg(tool.headlessCommands.first());
    out.append(QVariantMap{
        {"source", QStringLiteral("westfarthing")},
        {"group", QStringLiteral("Westfarthing")},
        {"keys", invoke},
        {"action", title + QStringLiteral(" — ") + summary},
        {"detail", SuiteRegistry::categoryTitle(tool.categoryId)},
        {"mouse", false},
        {"isMoveDrag", false},
        {"isResizeDrag", false},
        {"isZoom", false},
    });
  }
  return out;
}

QVariantList ShortcutGuide::loadManifests(const QString &dirPath,
                                          QStringList *warnings) {
  QVariantList out;
  QDir dir(dirPath);
  if (dirPath.isEmpty() || !dir.exists())
    return out;
  const auto files =
      dir.entryInfoList({"*.json"}, QDir::Files | QDir::Readable, QDir::Name);
  int count = 0;
  for (const auto &info : files) {
    if (++count > 64)
      break;
    if (info.size() > 131072) {
      if (warnings)
        warnings->append(info.fileName());
      continue;
    }
    QFile f(info.filePath());
    if (!f.open(QIODevice::ReadOnly))
      continue;
    QJsonParseError err;
    const auto doc = QJsonDocument::fromJson(f.read(131072), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
      if (warnings)
        warnings->append(info.fileName());
      continue;
    }
    const auto root = doc.object();
    const QString appName = root["app"].toString().trimmed();
    const auto items = root["shortcuts"].toArray();
    if (appName.isEmpty() || items.isEmpty()) {
      if (warnings)
        warnings->append(info.fileName());
      continue;
    }
    int added = 0;
    for (const auto &v : items) {
      if (++added > 200)
        break;
      const auto item = v.toObject();
      const QString keys = item["keys"].toString().trimmed();
      const QString action = item["action"].toString().trimmed();
      if (keys.isEmpty() || action.isEmpty())
        continue;
      out.append(QVariantMap{
          {"source", QStringLiteral("manifests")},
          {"group", appName},
          {"keys", keys},
          {"action", action},
          {"detail", info.fileName()},
          {"mouse", false},
          {"isMoveDrag", false},
          {"isResizeDrag", false},
          {"isZoom", false},
      });
    }
  }
  return out;
}

QJsonObject ShortcutGuide::collectSnapshot(Runner runner,
                                           const QString &manifestDir,
                                           const QString &query) {
  if (!runner)
    runner = defaultRun;
  const QString resolvedDir =
      manifestDir.isEmpty()
          ? QStandardPaths::writableLocation(
                QStandardPaths::GenericConfigLocation) +
                "/westfarthing/shortcuts"
          : manifestDir;

  const auto bindsRes = runner("hyprctl", {"binds"});
  const bool hyprOk = bindsRes.error.isEmpty() && bindsRes.exitCode == 0;
  const QVariantList desktop =
      hyprOk ? parseHyprctlBinds(bindsRes.stdOut) : QVariantList();

  double zoomFactor = 1.0;
  if (hyprOk) {
    const auto zoomRes =
        runner("hyprctl", {"-j", "getoption", "cursor:zoom_factor"});
    if (zoomRes.error.isEmpty() && zoomRes.exitCode == 0)
      zoomFactor = parseZoomFactor(zoomRes.stdOut);
  }

  QStringList moveChords, resizeChords, zoomChords;
  for (const auto &v : desktop) {
    const auto m = v.toMap();
    if (m["isMoveDrag"].toBool() && !moveChords.contains(m["keys"].toString()))
      moveChords << m["keys"].toString();
    if (m["isResizeDrag"].toBool() &&
        !resizeChords.contains(m["keys"].toString()))
      resizeChords << m["keys"].toString();
    if (m["isZoom"].toBool()) {
      const QString entry =
          m["keys"].toString() + " (" + m["action"].toString() + ")";
      if (!zoomChords.contains(entry))
        zoomChords << entry;
    }
  }

  QStringList manifestWarnings;
  const QVariantList manifests = loadManifests(resolvedDir, &manifestWarnings);
  const QVariantList suite = westfarthingShortcuts();

  QVariantList combined;
  combined.append(desktop);
  combined.append(suite);
  combined.append(manifests);

  const QString q = query.trimmed().toLower();
  QJsonArray entriesJson;
  for (const auto &v : combined) {
    const auto m = v.toMap();
    if (!q.isEmpty()) {
      const bool hit = m["keys"].toString().toLower().contains(q) ||
                       m["action"].toString().toLower().contains(q) ||
                       m["group"].toString().toLower().contains(q);
      if (!hit)
        continue;
    }
    entriesJson.append(QJsonObject::fromVariantMap(m));
  }

  return {
      {"hyprlandAvailable", hyprOk},
      {"moveDragBindings", QJsonArray::fromStringList(moveChords)},
      {"resizeDragBindings", QJsonArray::fromStringList(resizeChords)},
      {"zoomBindings", QJsonArray::fromStringList(zoomChords)},
      {"zoomFactor", zoomFactor},
      {"manifestWarnings", QJsonArray::fromStringList(manifestWarnings)},
      {"entries", entriesJson},
  };
}

ShortcutGuide::ShortcutGuide(QObject *parent, Runner runner,
                             const QString &manifestDir)
    : QObject(parent),
      m_runner(runner ? std::move(runner) : Runner(defaultRun)),
      m_manifestDir(
          manifestDir.isEmpty()
              ? QStandardPaths::writableLocation(
                    QStandardPaths::GenericConfigLocation) +
                    "/westfarthing/shortcuts"
              : manifestDir) {
  m_canLaunchMenu = !QStandardPaths::findExecutable("omarchy").isEmpty();
}

void ShortcutGuide::setQuery(const QString &query) {
  if (m_query == query)
    return;
  m_query = query;
  applyFilter();
  emit filterChanged();
}

void ShortcutGuide::setSourceFilter(const QString &filter) {
  static const QStringList allowed{"all", "desktop", "westfarthing",
                                   "manifests"};
  if (!allowed.contains(filter) || m_sourceFilter == filter)
    return;
  m_sourceFilter = filter;
  applyFilter();
  emit filterChanged();
}

void ShortcutGuide::applyFilter() {
  const QString q = m_query.trimmed().toLower();
  QVariantList out;
  for (const auto &v : m_allEntries) {
    const auto m = v.toMap();
    if (m_sourceFilter != "all" && m["source"].toString() != m_sourceFilter)
      continue;
    if (!q.isEmpty()) {
      const bool hit = m["keys"].toString().toLower().contains(q) ||
                       m["action"].toString().toLower().contains(q) ||
                       m["group"].toString().toLower().contains(q);
      if (!hit)
        continue;
    }
    out.append(m);
  }
  m_filtered = out;
}

void ShortcutGuide::refresh() {
  if (m_busy)
    return;
  m_busy = true;
  m_canLaunchMenu = !QStandardPaths::findExecutable("omarchy").isEmpty();
  emit changed();

  const auto runner = m_runner;
  const QString manifestDir = m_manifestDir;
  auto snapshot = std::make_shared<QJsonObject>();
  auto locker = std::make_shared<QEventLoopLocker>();
  auto *worker = QThread::create([runner, manifestDir, snapshot, locker] {
    *snapshot = collectSnapshot(runner, manifestDir);
  });
  connect(worker, &QThread::finished, this, [this, snapshot, locker] {
    m_busy = false;
    const auto obj = *snapshot;
    const bool hyprOk = obj["hyprlandAvailable"].toBool();

    QStringList moves, resizes, zooms, warns;
    for (const auto &v : obj["moveDragBindings"].toArray())
      moves << v.toString();
    for (const auto &v : obj["resizeDragBindings"].toArray())
      resizes << v.toString();
    for (const auto &v : obj["zoomBindings"].toArray())
      zooms << v.toString();
    for (const auto &v : obj["manifestWarnings"].toArray())
      warns << v.toString();

    m_moveSummary =
        !hyprOk ? tr("Hyprland session unavailable")
                : (moves.isEmpty() ? tr("No mouse move binding configured")
                                   : moves.join(", "));
    m_resizeSummary =
        !hyprOk ? tr("Hyprland session unavailable")
                : (resizes.isEmpty() ? tr("No mouse resize binding configured")
                                     : resizes.join(", "));
    const QString factorStr =
        QString::number(obj["zoomFactor"].toDouble(1.0), 'f', 1) + "×";
    m_zoomSummary =
        !hyprOk
            ? tr("Hyprland session unavailable")
            : (zooms.isEmpty()
                   ? tr("Current zoom %1 (no zoom shortcut detected)")
                         .arg(factorStr)
                   : tr("%1 · Current zoom %2").arg(zooms.join(" · "), factorStr));

    QVariantList entries;
    for (const auto &v : obj["entries"].toArray())
      entries.append(v.toObject().toVariantMap());
    m_allEntries = entries;
    applyFilter();

    if (!warns.isEmpty()) {
      m_message = tr("Skipped invalid shortcut manifest files: %1")
                      .arg(warns.join(", "));
    } else if (!hyprOk) {
      m_message = tr(
          "Showing Westfarthing commands and local manifests. Start inside Hyprland to inspect live desktop bindings.");
    } else {
      m_message = tr("Loaded live Hyprland bindings, Westfarthing commands, and local manifests.");
    }
    emit changed();
    emit filterChanged();
  });
  connect(worker, &QThread::finished, worker, &QObject::deleteLater);
  worker->start();
}

void ShortcutGuide::openOmarchyMenu() {
  if (m_launchingMenu)
    return;
  const QString omarchyExe = QStandardPaths::findExecutable("omarchy");
  if (omarchyExe.isEmpty()) {
    m_message = tr("Omarchy keybindings menu command is unavailable.");
    emit changed();
    return;
  }
  auto *proc = new QProcess(this);
  proc->setStandardInputFile(QProcess::nullDevice());
  proc->setStandardOutputFile(QProcess::nullDevice());
  proc->setStandardErrorFile(QProcess::nullDevice());
  m_launchingMenu = true;
  connect(proc, &QProcess::errorOccurred, this,
          [this, proc](QProcess::ProcessError err) {
            if (err == QProcess::FailedToStart) {
              m_launchingMenu = false;
              proc->deleteLater();
              m_message = tr("Could not launch Omarchy keybindings menu.");
              emit changed();
            }
          });
  connect(proc, &QProcess::finished, this,
          [this, proc](int code, QProcess::ExitStatus status) {
            m_launchingMenu = false;
            proc->deleteLater();
            if (status != QProcess::NormalExit || code != 0) {
              m_message =
                  tr("Omarchy keybindings menu exited with code %1.").arg(code);
              emit changed();
            }
          });
  proc->start(omarchyExe, {"menu", "keybindings"});
}
