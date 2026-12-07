#include "windowswitcher.h"
#include "workspacescene.h"
#include <QCoreApplication>
#include <QEventLoopLocker>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QThread>
#include <algorithm>

namespace {
QVariantMap failure(const QString &message) { return {{"error", message}}; }
QVariantMap find(const QVariantList &rows, const QString &address) {
  for (const auto &v : rows)
    if (v.toMap()["address"].toString() == address)
      return v.toMap();
  return {};
}
} // namespace
WindowSwitcher::WindowSwitcher(QObject *parent)
    : WindowSwitcher(WorkspaceProfiles::run, WorkspaceProfiles::paths().events,
                     parent) {}
WindowSwitcher::WindowSwitcher(Runner runner, QString events, QObject *parent)
    : QObject(parent), m_runner(std::move(runner)),
      m_eventPath(std::move(events)) {
  m_debounce.setSingleShot(true);
  m_debounce.setInterval(100);
  connect(&m_debounce, &QTimer::timeout, this, &WindowSwitcher::refresh);
  connect(&m_events, &QLocalSocket::readyRead, this, [this] {
    bool relevant = false;
    while (m_events.canReadLine()) {
      const auto line = m_events.readLine();
      for (const auto &event : {"openwindow>>", "closewindow>>", "movewindow",
                                "windowtitle", "monitoradded", "monitorremoved",
                                "changefloatingmode", "togglegroup", "pin>>"})
        if (line.startsWith(event))
          relevant = true;
    }
    if (relevant) {
      if (m_busy)
        m_refreshPending = true;
      else
        m_debounce.start();
    }
  });
  connect(&m_events, &QLocalSocket::disconnected, this, [this] {
    m_message = tr("Window events disconnected. Refresh to reconnect.");
    emit changed();
  });
}
bool WindowSwitcher::eligible(const QVariantMap &w) {
  return WorkspaceScene::sameWindow(w, w) &&
         !w["initialClass"].toString().isEmpty() &&
         w["pid"].toLongLong() != QCoreApplication::applicationPid() &&
         w["workspace"].toMap()["id"].toInt() > 0 &&
         w["grouped"].toList().isEmpty();
}
QVariantMap
WindowSwitcher::inspect(const Runner &runner,
                        const std::shared_ptr<std::atomic_bool> &cancel) {
  auto clients = runner("hyprctl", {"clients", "-j"}, cancel);
  auto active = runner("hyprctl", {"activewindow", "-j"}, cancel);
  auto list = QJsonDocument::fromJson(clients.output),
       current = QJsonDocument::fromJson(active.output);
  if (!clients.ok || !active.ok || !list.isArray() || !current.isObject())
    return failure(tr("Cannot read Hyprland windows. Refresh after the "
                      "compositor is available."));
  return {{"clients", list.array().toVariantList()},
          {"active", current.object().toVariantMap()}};
}
QVariantList WindowSwitcher::candidates(const QVariantList &clients,
                                        const QString &application,
                                        const QVariantMap &origin, int scope) {
  QVariantList rows;
  for (const auto &v : clients) {
    const auto w = v.toMap();
    if (!eligible(w) || w["initialClass"].toString() != application)
      continue;
    if (scope == 1 &&
        w["workspace"].toMap()["id"] != origin["workspace"].toMap()["id"])
      continue;
    if (scope == 2 && w["monitor"] != origin["monitor"])
      continue;
    rows << w;
  }
  std::sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) {
    return a.toMap()["address"].toString() < b.toMap()["address"].toString();
  });
  return rows;
}
QVariantMap
WindowSwitcher::activate(const Runner &runner, const QVariantMap &expected,
                         const std::shared_ptr<std::atomic_bool> &cancel) {
  auto state = inspect(runner, cancel);
  if (state.contains("error"))
    return state;
  const auto current =
      find(state["clients"].toList(), expected["address"].toString());
  if (!eligible(current) || !WorkspaceScene::sameWindow(expected, current) ||
      expected["workspace"] != current["workspace"] ||
      expected["monitor"] != current["monitor"])
    return failure(tr(
        "The selected window changed or closed. Refresh and select it again."));
  if (cancel->load())
    return failure(tr("Window switching cancelled."));
  const auto address = current["address"].toString();
  auto result =
      runner("hyprctl",
             {"eval", "hl.dispatch(hl.dsp.focus({window=\"address:" + address +
                          "\"}))"},
             cancel);
  if (!result.ok)
    return failure(tr("Hyprland could not focus the selected window."));
  auto after = runner("hyprctl", {"activewindow", "-j"}, cancel);
  const auto actual =
      QJsonDocument::fromJson(after.output).object().toVariantMap();
  if (!after.ok || !WorkspaceScene::sameWindow(current, actual))
    return failure(tr("Focus was requested but could not be verified. Refresh "
                      "before retrying."));
  return {{"focused", address}};
}
QVariantMap WindowSwitcher::cycle(const Runner &runner, int direction,
                                  int scope) {
  auto cancel = std::make_shared<std::atomic_bool>(false);
  auto state = inspect(runner, cancel);
  if (state.contains("error"))
    return state;
  const auto active = state["active"].toMap();
  if (!eligible(active))
    return failure(tr(
        "The active window is not supported for same-application switching."));
  const auto rows =
      candidates(state["clients"].toList(), active["initialClass"].toString(),
                 active, scope);
  int current = -1;
  for (int i = 0; i < rows.size(); ++i)
    if (WorkspaceScene::sameWindow(active, rows[i].toMap()))
      current = i;
  if (current < 0 || rows.size() < 2)
    return failure(tr("No other matching window is available in this scope."));
  const int next =
      (current + (direction < 0 ? -1 : 1) + rows.size()) % rows.size();
  return activate(runner, rows[next].toMap(), cancel);
}
void WindowSwitcher::work(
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
          [this, thread, result, locker, finish] {
            m_busy = false;
            m_cancel.reset();
            finish(*result);
            emit changed();
            thread->deleteLater();
            if (m_refreshPending) {
              m_refreshPending = false;
              m_debounce.start();
            }
          });
  thread->start();
}
void WindowSwitcher::filter() {
  m_windows = candidates(m_clients, m_application, m_origin, m_scope);
  emit changed();
}
void WindowSwitcher::setApplication(const QString &value) {
  if (m_busy || !m_applications.contains(value))
    return;
  m_application = value;
  filter();
}
void WindowSwitcher::setScope(int scope) {
  if (!m_busy && scope >= 0 && scope <= 2) {
    m_scope = scope;
    filter();
  }
}
void WindowSwitcher::cancel() {
  if (m_cancel)
    m_cancel->store(true);
}
void WindowSwitcher::refresh() {
  if (m_busy) {
    m_refreshPending = true;
    return;
  }
  if (!m_eventPath.isEmpty() &&
      m_events.state() == QLocalSocket::UnconnectedState)
    m_events.connectToServer(m_eventPath, QIODevice::ReadOnly);
  work([runner =
            m_runner](const auto &cancel) { return inspect(runner, cancel); },
       [this](const auto &state) {
         m_message = state["error"].toString();
         m_clients.clear();
         m_applications.clear();
         if (m_message.isEmpty()) {
           m_clients = state["clients"].toList();
           if (m_origin.isEmpty()) {
             m_origin = state["active"].toMap();
             if (!eligible(m_origin)) {
               m_origin.clear();
               int rank = 2147483647;
               for (const auto &v : m_clients) {
                 const auto w = v.toMap();
                 const int order = w["focusHistoryID"].toInt();
                 if (eligible(w) && order >= 0 && order < rank) {
                   m_origin = w;
                   rank = order;
                 }
               }
             }
           }
           for (const auto &v : m_clients)
             if (eligible(v.toMap()))
               m_applications << v.toMap()["initialClass"].toString();
           m_applications.removeDuplicates();
           m_applications.sort(Qt::CaseInsensitive);
           if (!m_applications.contains(m_application))
             m_application =
                 m_applications.contains(m_origin["initialClass"].toString())
                     ? m_origin["initialClass"].toString()
                     : m_applications.value(0);
         }
         filter();
       });
}
void WindowSwitcher::focus(const QString &address) {
  if (m_busy)
    return;
  const auto expected = find(m_windows, address);
  if (expected.isEmpty())
    return;
  work([runner = m_runner, expected](
           const auto &cancel) { return activate(runner, expected, cancel); },
       [this](const auto &result) {
         m_message = result["error"].toString();
         if (result.contains("focused"))
           emit focused();
       });
}
