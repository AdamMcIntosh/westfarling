// Adapted from omacom/omacut, Copyright David Heinemeier Hansson, MIT.
#include "portalfilepicker.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QUuid>

PortalFilePicker::PortalFilePicker(QObject *parent, const QString &service) : FilePicker(parent), m_service(service) {
    auto *watcher = new QDBusServiceWatcher(m_service, QDBusConnection::sessionBus(), QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [this] {
        if (!m_pendingPath.isEmpty()) {
            clearPending();
            emit failed(tr("The file chooser restarted. Please select files again."));
        }
    });
}
PortalFilePicker::~PortalFilePicker() { closePendingRequest(); }
void PortalFilePicker::openFiles() { request(tr("Select files to rename"), false); }
void PortalFilePicker::openImages() { request(tr("Select images to resize"), false); }
void PortalFilePicker::openFolder() { request(tr("Select output folder"), true); }
void PortalFilePicker::openDirectory() { request(tr("Select a folder"), true); }
void PortalFilePicker::openFile() { request(tr("Select a file"), false, false); }
void PortalFilePicker::request(const QString &title, bool directory, bool multiple) {
    closePendingRequest();
    clearPending();
    auto bus = QDBusConnection::sessionBus();
    const QString token = "westfarthing_" + QUuid::createUuid().toString(QUuid::Id128);
    QString sender = bus.baseService().mid(1);
    sender.replace('.', '_');
    const QString path = QStringLiteral("/org/freedesktop/portal/desktop/request/%1/%2").arg(sender, token);
    if (!connectToRequestPath(path)) {
        clearPending();
        emit failed(tr("Could not listen for the portal file picker response."));
        return;
    }
    const int generation = ++m_pendingGeneration;
    auto call = QDBusMessage::createMethodCall(m_service, "/org/freedesktop/portal/desktop", "org.freedesktop.portal.FileChooser", "OpenFile");
    call << QString() << title << QVariantMap{{"multiple", !directory && multiple}, {"directory", directory}, {"modal", true}, {"handle_token", token}};
    auto *watcher = new QDBusPendingCallWatcher(bus.asyncCall(call, 10000), this);
    m_pendingWatcher = watcher;
    connect(watcher, &QDBusPendingCallWatcher::finished, this, [this, watcher, generation] {
        QDBusPendingReply<QDBusObjectPath> reply = *watcher;
        watcher->deleteLater();
        if (m_pendingWatcher == watcher) m_pendingWatcher = nullptr;
        if (generation != m_pendingGeneration || m_pendingPath.isEmpty()) return;
        if (reply.isError()) {
            closePendingRequest(); clearPending();
            emit failed(tr("The portal file picker failed: %1").arg(reply.error().message()));
            return;
        }
        if (reply.value().path() != m_pendingPath) {
            QDBusConnection::sessionBus().disconnect(m_service, m_pendingPath,
                "org.freedesktop.portal.Request", "Response", this, SLOT(handleResponse(uint,QVariantMap)));
            if (!connectToRequestPath(reply.value().path())) {
                closePendingRequest(); clearPending();
                emit failed(tr("Could not listen for the portal file picker response."));
            }
        }
    });
}
void PortalFilePicker::handleResponse(uint response, const QVariantMap &results) {
    clearPending();
    if (response == 1) return;
    if (response != 0) { emit failed(tr("The file chooser could not select files.")); return; }
    QList<QUrl> urls;
    for (const auto &uri : results.value("uris").toStringList()) urls.append(QUrl(uri));
    if (!urls.isEmpty()) emit selected(urls);
}
bool PortalFilePicker::connectToRequestPath(const QString &path) {
    m_pendingPath = path;
    return QDBusConnection::sessionBus().connect(
        m_service, m_pendingPath,
        QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Response"),
        this, SLOT(handleResponse(uint,QVariantMap)));
}

void PortalFilePicker::closePendingRequest() {
    if (m_pendingPath.isEmpty())
        return;
    // Send directly rather than through QDBusInterface, whose constructor
    // blocks on synchronous Introspect and could stall shutdown if the portal hung.
    QDBusConnection::sessionBus().send(QDBusMessage::createMethodCall(
        m_service, m_pendingPath,
        QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Close")));
}

void PortalFilePicker::clearPending() {
    // A caller that never gets its reply must not outlive the request it
    // belonged to (repeated stuck requests would otherwise pile them up).
    if (m_pendingWatcher) {
        m_pendingWatcher->deleteLater();
        m_pendingWatcher = nullptr;
    }
    if (!m_pendingPath.isEmpty()) {
        QDBusConnection::sessionBus().disconnect(
            m_service, m_pendingPath,
            QStringLiteral("org.freedesktop.portal.Request"), QStringLiteral("Response"),
            this, SLOT(handleResponse(uint,QVariantMap)));
    }

    m_pendingPath.clear();
    ++m_pendingGeneration;
}
