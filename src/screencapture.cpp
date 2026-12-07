#include "screencapture.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QUuid>
ScreenCapture::ScreenCapture(QObject *parent, const QString &service)
    : QObject(parent), m_service(service) {
  m_timeout.setSingleShot(true);
  m_timeout.setInterval(120000);
  connect(&m_timeout, &QTimer::timeout, this, [this] {
    clear(true);
    emit failed(tr("Screenshot request timed out."));
  });
  auto *watcher =
      new QDBusServiceWatcher(service, QDBusConnection::sessionBus(),
                              QDBusServiceWatcher::WatchForOwnerChange, this);
  connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this,
          [this](const QString &, const QString &oldOwner, const QString &) {
            if (busy() && !oldOwner.isEmpty()) {
              clear(true);
              emit failed(tr("Screenshot provider restarted. Try again."));
            }
          });
}
ScreenCapture::~ScreenCapture() { clear(true); }
bool ScreenCapture::listen(const QString &path) {
  m_path = path;
  return QDBusConnection::sessionBus().connect(
      m_service, path, "org.freedesktop.portal.Request", "Response", this,
      SLOT(response(uint, QVariantMap)));
}
void ScreenCapture::clear(bool close) {
  m_timeout.stop();
  ++m_generation;
  if (!m_path.isEmpty()) {
    auto bus = QDBusConnection::sessionBus();
    if (close)
      bus.send(QDBusMessage::createMethodCall(
          m_service, m_path, "org.freedesktop.portal.Request", "Close"));
    bus.disconnect(m_service, m_path, "org.freedesktop.portal.Request",
                   "Response", this, SLOT(response(uint, QVariantMap)));
  }
  m_path.clear();
  emit changed();
}
void ScreenCapture::cancel() {
  if (busy()) {
    clear(true);
    emit failed(tr("Screenshot cancelled."));
  }
}
void ScreenCapture::capture() {
  if (busy())
    return;
  auto bus = QDBusConnection::sessionBus();
  QString sender = bus.baseService().mid(1);
  sender.replace('.', '_');
  const auto token =
      "westfarthing_" + QUuid::createUuid().toString(QUuid::Id128);
  if (!listen(QString("/org/freedesktop/portal/desktop/request/%1/%2")
                  .arg(sender, token))) {
    clear(false);
    emit failed(tr("Could not contact the screenshot portal."));
    return;
  }
  const auto generation = ++m_generation;
  m_timeout.start();
  emit changed();
  auto call = QDBusMessage::createMethodCall(
      m_service, "/org/freedesktop/portal/desktop",
      "org.freedesktop.portal.Screenshot", "Screenshot");
  call << QString()
       << QVariantMap{
              {"handle_token", token}, {"interactive", true}, {"modal", true}};
  auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(call, 10000), this);
  connect(
      watcher, &QDBusPendingCallWatcher::finished, this,
      [this, watcher, generation] {
        QDBusPendingReply<QDBusObjectPath> reply = *watcher;
        watcher->deleteLater();
        if (generation != m_generation || !busy())
          return;
        if (reply.isError()) {
          clear(true);
          emit failed(
              tr("Screenshot portal failed: %1").arg(reply.error().message()));
          return;
        }
        if (reply.value().path() != m_path) {
          QDBusConnection::sessionBus().disconnect(
              m_service, m_path, "org.freedesktop.portal.Request", "Response",
              this, SLOT(response(uint, QVariantMap)));
          if (!listen(reply.value().path())) {
            clear(true);
            emit failed(tr("Could not contact the screenshot portal."));
          }
        }
      });
}
void ScreenCapture::response(uint code, const QVariantMap &results) {
  if (!busy())
    return;
  clear(false);
  if (code != 0) {
    emit failed(
        code == 1 ? tr("Screenshot cancelled.")
                  : tr("The screenshot provider could not capture an image."));
    return;
  }
  const QUrl uri(results.value("uri").toString());
  if (!uri.isLocalFile()) {
    emit failed(
        tr("The screenshot provider returned an unsupported image location."));
    return;
  }
  emit captured(uri);
}
