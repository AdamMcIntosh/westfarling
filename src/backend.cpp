#include "backend.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QUuid>

Backend::Backend(QObject *parent, QString service) : QObject(parent), m_service(std::move(service)) {
    m_expiry.setSingleShot(true);
    m_expiry.setTimerType(Qt::PreciseTimer);
    connect(&m_expiry, &QTimer::timeout, this, &Backend::stop);
}
Backend::~Backend() { stop(); }

void Backend::start(int seconds) {
    if (m_active || m_busy) return;
    if (seconds < 0 || seconds > 86400) {
        m_error = tr("Choose a duration between zero and 24 hours.");
        emit changed();
        return;
    }
    m_error.clear();
    m_busy = true;
    // A private connection scopes the inhibitor to this session. Closing it
    // also releases an Inhibit request that was still pending when stopped.
    m_connection = QUuid::createUuid().toString();
    const QString name = m_connection;
    const auto bus = QDBusConnection::connectToBus(QDBusConnection::SessionBus, name);
    m_watcher = std::make_unique<QDBusServiceWatcher>(m_service, bus, QDBusServiceWatcher::WatchForOwnerChange);
    connect(m_watcher.get(), &QDBusServiceWatcher::serviceOwnerChanged, this,
            [this, name](const QString &, const QString &oldOwner, const QString &) {
        if (m_connection != name || oldOwner.isEmpty()) return;
        stop();
        m_error = tr("The idle service restarted. Start Dúnhere again.");
        emit changed();
    }, Qt::QueuedConnection);
    auto request = QDBusMessage::createMethodCall(m_service, "/org/freedesktop/ScreenSaver",
                                                "org.freedesktop.ScreenSaver", "Inhibit");
    request << QStringLiteral("Westfarthing") << QStringLiteral("Dúnhere session");
    auto *pending = new QDBusPendingCallWatcher(bus.asyncCall(request, 5000), this);
    connect(pending, &QDBusPendingCallWatcher::finished, this, [this, name, seconds](QDBusPendingCallWatcher *call) {
        QDBusPendingReply<uint> reply = *call;
        call->deleteLater();
        if (m_connection != name) return;
        if (reply.isError()) {
            const QString detail = reply.error().message();
            stop();
            m_error = tr("Cannot start Dúnhere: %1").arg(detail);
        } else {
            m_busy = false;
            m_active = true;
            if (seconds > 0) {
                m_endsAt = QDateTime::currentDateTime().addSecs(seconds);
                m_expiry.start(seconds * 1000);
            }
        }
        emit changed();
    });
    emit changed();
}

void Backend::stop() {
    m_expiry.stop();
    m_watcher.reset();
    if (!m_connection.isEmpty()) {
        QDBusConnection::disconnectFromBus(m_connection);
        m_connection.clear();
    }
    m_active = m_busy = false;
    m_endsAt = {};
    emit changed();
}
