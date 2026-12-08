#include "windowpinning.h"
#include "layoutgeometry.h"
#include "workspacescene.h"
#include <QCryptographicHash>
#include <QDir>
#include <QEventLoopLocker>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>

namespace {
QVariantMap failure(const QString &text) { return {{"error", text}}; }
QVariantMap find(const QVariantList &rows, const QString &key,
                 const QVariant &value) {
  for (const auto &v : rows)
    if (v.toMap().value(key) == value)
      return v.toMap();
  return {};
}
QByteArray read(const QString &path) {
  QFile file(path);
  if (!QFileInfo(path).isFile() || !file.open(QIODevice::ReadOnly))
    return {};
  auto bytes = file.read(65537);
  return bytes.size() <= 65536 ? bytes : QByteArray();
}
QString hash(const QByteArray &bytes) {
  return QString::fromLatin1(
      QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}
bool write(const QString &path, const QVariantMap &value) {
  if (QFileInfo(path).isSymLink())
    return false;
  const auto data = QJsonDocument(QJsonObject::fromVariantMap(value)).toJson();
  if (data.size() > 65536)
    return false;
  QSaveFile file(path);
  file.setDirectWriteFallback(false);
  return file.open(QIODevice::WriteOnly) && file.write(data) == data.size() &&
         file.commit();
}
} // namespace
WindowPinning::WindowPinning(QObject *parent)
    : WindowPinning({QStandardPaths::writableLocation(
                         QStandardPaths::GenericDataLocation) +
                         "/westfarthing/porcupine",
                     qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE")},
                    WorkspaceProfiles::run, parent) {}
WindowPinning::WindowPinning(Paths paths, Runner runner, QObject *parent)
    : QObject(parent), m_paths(std::move(paths)), m_runner(std::move(runner)) {
  readRecovery();
}
bool WindowPinning::eligible(QVariantMap w) {
  w["pinned"] = false;
  return LayoutGeometry::eligible(w);
}
void WindowPinning::readRecovery() {
  const auto record =
      QJsonDocument::fromJson(read(m_paths.store + "/previous.json"))
          .object()
          .toVariantMap();
  m_canRestore = !m_paths.session.isEmpty() &&
                 record["session"] == m_paths.session &&
                 eligible(record["window"].toMap());
}
void WindowPinning::cancel() {
  if (m_cancel)
    m_cancel->store(true);
}
void WindowPinning::work(
    std::function<QVariantMap(const std::shared_ptr<std::atomic_bool> &)> job,
    std::function<void(const QVariantMap &)> finish) {
  if (m_busy)
    return;
  m_busy = true;
  m_cancel = std::make_shared<std::atomic_bool>(false);
  emit changed();
  auto result = std::make_shared<QVariantMap>();
  auto locker = std::make_shared<QEventLoopLocker>();
  auto *thread = QThread::create(
      [result, job, locker, cancel = m_cancel] { *result = job(cancel); });
  connect(thread, &QThread::finished, this,
          [this, result, thread, finish, locker] {
            m_busy = false;
            m_cancel.reset();
            finish(*result);
            emit changed();
            thread->deleteLater();
          });
  thread->start();
}
void WindowPinning::refresh() {
  if (m_busy)
    return;
  m_plan.clear();
  m_review.clear();
  work(
      [runner = m_runner](const auto &cancel) {
        return WindowLayouts::inspect(runner, cancel);
      },
      [this](const auto &state) {
        m_message = state["error"].toString();
        m_windows.clear();
        if (m_message.isEmpty())
          for (const auto &v : state["clients"].toList()) {
            auto w = v.toMap();
            if (!eligible(w))
              continue;
            w["label"] =
                tr("%1 · %2 · %3")
                    .arg(w["title"].toString(), w["initialClass"].toString(),
                         w["pinned"].toBool() ? tr("Pinned")
                                              : tr("Not pinned"));
            m_windows << w;
          }
        readRecovery();
      });
}
void WindowPinning::acceptPlan(const QVariantMap &plan) {
  m_message = plan["error"].toString();
  if (m_message.isEmpty()) {
    m_plan = plan;
    m_review = plan["review"].toString();
    emit reviewReady();
  }
}
void WindowPinning::preview(const QString &address, bool pin) {
  if (m_busy)
    return;
  m_plan.clear();
  m_review.clear();
  work(
      [runner = m_runner, address, pin](const auto &cancel) {
        auto state = WindowLayouts::inspect(runner, cancel);
        if (state.contains("error"))
          return state;
        const auto w = find(state["clients"].toList(), "address", address);
        const auto m = find(state["monitors"].toList(), "id", w["monitor"]);
        if (!eligible(w) || m.isEmpty() ||
            m["activeWorkspace"].toMap()["id"].toInt() < 1)
          return failure(tr("Select a normal window on a connected monitor. "
                            "Fullscreen and grouped windows are excluded."));
        if (w["pinned"].toBool() == pin)
          return failure(tr("The window already has the requested pin state."));
        return QVariantMap{
            {"window", w},
            {"monitor", m},
            {"pin", pin},
            {"restore", false},
            {"review",
             tr("%1 [%2] on %3.\n%4\nThe previous state is saved for one "
                "restore; this replaces the last restore record.")
                 .arg(w["title"].toString(), address, m["name"].toString(),
                      pin ? tr("Make this window floating and visible across "
                               "workspaces on its monitor.")
                          : tr("Unpin this window on the monitor's current "
                               "workspace. It remains floating."))}};
      },
      [this](const auto &plan) { acceptPlan(plan); });
}
void WindowPinning::previewRestore() {
  if (m_busy)
    return;
  m_plan.clear();
  m_review.clear();
  work(
      [paths = m_paths, runner = m_runner](const auto &cancel) {
        const auto bytes = read(paths.store + "/previous.json");
        const auto saved =
            QJsonDocument::fromJson(bytes).object().toVariantMap();
        const auto old = saved["window"].toMap();
        if (paths.session.isEmpty() || saved["session"] != paths.session ||
            !eligible(old))
          return failure(tr("No restorable pinning record exists for this "
                            "compositor session."));
        auto state = WindowLayouts::inspect(runner, cancel);
        if (state.contains("error"))
          return state;
        const auto w =
            find(state["clients"].toList(), "address", old["address"]);
        const auto m = find(state["monitors"].toList(), "name",
                            saved["monitor"].toMap()["name"]);
        if (!eligible(w) || !WorkspaceScene::sameWindow(old, w) ||
            m.isEmpty() ||
            LayoutGeometry::monitorState(m) !=
                LayoutGeometry::monitorState(saved["monitor"].toMap()))
          return failure(tr("The saved window or monitor changed. Pinning "
                            "restore is unavailable."));
        return QVariantMap{
            {"window", w},
            {"monitor", m},
            {"old", old},
            {"restore", true},
            {"pin", old["pinned"]},
            {"journalHash", hash(bytes)},
            {"review", tr("Restore %1 [%2] to workspace %3 on %4.\nRestore its "
                          "previous pin state and floating geometry, or return "
                          "it to the current tiling layout.")
                           .arg(w["title"].toString(), w["address"].toString())
                           .arg(old["workspace"].toMap()["id"].toInt())
                           .arg(m["name"].toString())}};
      },
      [this](const auto &plan) { acceptPlan(plan); });
}
QString WindowPinning::command(const QVariantMap &plan) {
  auto w = plan["window"].toMap();
  if (!eligible(w))
    return {};
  const auto selector = "address:" + w["address"].toString();
  QString code =
      QString(
          "hl.dispatch(hl.dsp.window.float({action=\"on\",window=\"%1\"})); ")
          .arg(selector);
  if (plan["restore"].toBool()) {
    const auto old = plan["old"].toMap();
    if (!eligible(old) || !WorkspaceScene::sameWindow(old, w))
      return {};
    code +=
        QString(
            "hl.dispatch(hl.dsp.window.pin({action=\"off\",window=\"%1\"})); ")
            .arg(selector);
    w["pinned"] = false;
    const auto placement = LayoutGeometry::placeCode(
        w, plan["monitor"].toMap()["name"].toString(),
        LayoutGeometry::windowRect(old), old["workspace"].toMap()["id"].toInt(),
        !old["floating"].toBool());
    if (placement.isEmpty())
      return {};
    code += placement;
    if (!old["pinned"].toBool())
      return code;
  }
  code +=
      QString("hl.dispatch(hl.dsp.window.pin({action=\"%1\",window=\"%2\"})); ")
          .arg(plan["pin"].toBool() ? "on" : "off", selector);
  return code;
}
void WindowPinning::apply() {
  if (m_busy || m_plan.isEmpty())
    return;
  const auto plan = m_plan;
  m_plan.clear();
  m_review.clear();
  work(
      [paths = m_paths, runner = m_runner, plan](const auto &cancel) {
        if (paths.session.isEmpty() || !QDir().mkpath(paths.store))
          return failure(
              tr("Cannot create pinning recovery state for this session."));
        QLockFile lock(paths.store + "/.apply.lock");
        if (!lock.tryLock())
          return failure(tr("Another pinning operation is in progress."));
        auto state = WindowLayouts::inspect(runner, cancel);
        if (state.contains("error"))
          return state;
        const auto expected = plan["window"].toMap(),
                   monitor = plan["monitor"].toMap();
        const auto w =
            find(state["clients"].toList(), "address", expected["address"]);
        const auto m =
            find(state["monitors"].toList(), "name", monitor["name"]);
        if (!eligible(w) ||
            LayoutGeometry::windowState(w) !=
                LayoutGeometry::windowState(expected) ||
            LayoutGeometry::monitorState(m) !=
                LayoutGeometry::monitorState(monitor) ||
            m["activeWorkspace"] != monitor["activeWorkspace"])
          return failure(tr("The window, workspace or monitor changed after "
                            "review. Review again."));
        const auto path = paths.store + "/previous.json";
        if (plan["restore"].toBool()) {
          if (hash(read(path)) != plan["journalHash"].toString())
            return failure(tr("The restore record changed after review."));
          const auto old = plan["old"].toMap();
          for (const auto &v : state["workspaces"].toList())
            if (v.toMap()["id"] == old["workspace"].toMap()["id"] &&
                v.toMap()["monitor"] != m["name"])
              return failure(tr("The original workspace moved to another "
                                "monitor. Restore is unavailable."));
        } else if (!write(path, {{"schema", 1},
                                 {"session", paths.session},
                                 {"window", w},
                                 {"monitor", m}}))
          return failure(
              tr("Cannot save pinning recovery state. Nothing was changed."));
        if (cancel->load())
          return failure(tr("Pinning cancelled before changes."));
        const auto code = command(plan);
        if (code.isEmpty())
          return failure(tr("Invalid pinning plan."));
        const auto result = runner("hyprctl", {"eval", code}, cancel);
        if (!result.ok)
          return failure(tr("Pinning was interrupted. Some changes may remain; "
                            "review restore to recover."));
        auto after = WindowLayouts::inspect(runner, cancel);
        const auto actual =
            find(after["clients"].toList(), "address", w["address"]);
        bool ok = WorkspaceScene::sameWindow(w, actual) &&
                  actual["pinned"].toBool() == plan["pin"].toBool() &&
                  actual["monitor"] == m["id"];
        if (plan["restore"].toBool()) {
          const auto old = plan["old"].toMap();
          ok = ok && WindowLayouts::verify(
                         actual, m, LayoutGeometry::windowRect(old),
                         !old["floating"].toBool(),
                         old["pinned"].toBool()
                             ? m["activeWorkspace"].toMap()["id"].toInt()
                             : old["workspace"].toMap()["id"].toInt());
        } else
          ok = ok && actual["floating"].toBool() &&
               actual["workspace"].toMap()["id"] ==
                   m["activeWorkspace"].toMap()["id"];
        if (!ok)
          return failure(tr("The requested pin state could not be verified. "
                            "Review restore if needed."));
        return QVariantMap{
            {"clients", after["clients"]},
            {"message", plan["restore"].toBool()
                            ? tr("Previous pinning state restored.")
                            : tr("Window pin state changed and verified.")}};
      },
      [this](const auto &result) {
        m_message = result.value("error", result.value("message")).toString();
        if (result.contains("clients")) {
          m_windows.clear();
          for (const auto &v : result["clients"].toList()) {
            auto w = v.toMap();
            if (!eligible(w))
              continue;
            w["label"] =
                tr("%1 · %2 · %3")
                    .arg(w["title"].toString(), w["initialClass"].toString(),
                         w["pinned"].toBool() ? tr("Pinned")
                                              : tr("Not pinned"));
            m_windows << w;
          }
        }
        readRecovery();
      });
}
