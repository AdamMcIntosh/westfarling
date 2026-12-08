#include "quickpreview.h"
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QFileInfo>
#include <QDir>
#include <QSet>
#include <QStandardPaths>
#include <QTimer>
#include <memory>

namespace {
const QString objectPath = "/org/gnome/NautilusPreviewer";
const QString interface = "org.gnome.NautilusPreviewer2";
const QString sessionName = "org.westfarthing.QuickPreview";
QuickPreview *sessionOwner = nullptr;
}
QuickPreview::QuickPreview(QObject *parent, const QString &service, const QString &manager, const QString &fallbackManager)
    : QObject(parent), m_service(service), m_manager(manager), m_fallbackManager(fallbackManager) {
    auto bus = QDBusConnection::sessionBus();
    bus.connect(service, objectPath, interface, "SelectionEvent", this, SLOT(selectionEvent(uint)));
    bus.connect(service, objectPath, "org.freedesktop.DBus.Properties", "PropertiesChanged", this,
        SLOT(propertiesChanged(QString,QVariantMap,QStringList)));
    auto *watcher = new QDBusServiceWatcher(service, bus, QDBusServiceWatcher::WatchForUnregistration, this);
    connect(watcher, &QDBusServiceWatcher::serviceUnregistered, this, [this] { if (m_active || m_pending) fail("disconnected"); });
}
QuickPreview::~QuickPreview() {
    release(); m_cancel = true;
    if (m_thread) { m_thread->disconnect(this); m_thread->wait(); delete m_thread; }
    // A launched file manager belongs to the user. It is started detached;
    // closing Lynx never closes its windows or changes directory defaults.
}
QString QuickPreview::resolveManager(bool *folioUsed) const {
    if (folioUsed) *folioUsed = false;
    const bool primaryFound = QDir::isAbsolutePath(m_manager)
        ? QFileInfo(m_manager).isExecutable()
        : !QStandardPaths::findExecutable(m_manager).isEmpty();
    if (primaryFound)
        return m_manager;
    if (!m_fallbackManager.isEmpty()) {
        const bool fallbackFound = QDir::isAbsolutePath(m_fallbackManager)
            ? QFileInfo(m_fallbackManager).isExecutable()
            : !QStandardPaths::findExecutable(m_fallbackManager).isEmpty();
        if (fallbackFound) {
            if (folioUsed) *folioUsed = true;
            return m_fallbackManager;
        }
    }
    return m_manager;
}
bool QuickPreview::usingFolio() const {
    bool folio = false;
    resolveManager(&folio);
    return folio;
}
QString QuickPreview::message() const {
    if (m_status == "loading") return tr("Checking selected files…");
    if (m_status == "empty") return tr("Drop files here or enter a local file path.");
    if (m_status == "invalid") return tr("Choose readable local files. Folders, missing files, and remote URLs cannot be previewed here.");
    if (m_status == "limit") return tr("Select up to 200 files at a time.");
    if (m_status == "starting") return tr("Requesting a Sushi preview…");
    if (m_status == "requested") return tr("Preview requested. Use arrow keys in Sushi to move through your selection.");
    if (m_status == "unavailable") return tr("Sushi is unavailable. Install the sushi package and try again.");
    if (m_status == "failed") return tr("The preview request failed (%1). Check Sushi and the desktop session.").arg(m_detail);
    if (m_status == "disconnected") return tr("The preview service stopped. You can try again.");
    if (m_status == "occupied") return tr("Another Lynx session is active. Close its Lynx window before starting another.");
    if (m_status == "manager") return tr("Could not launch Strata or Folio. Install Strata or Folio or check their executable paths.");
    if (m_status == "browsing") return tr("Strata opened. Drag files into Lynx, or use the Lynx custom action in Strata.");
    if (m_status == "browsing-folio") return tr("Folio opened. Drag files into Lynx to preview them with Sushi.");
    if (m_status == "external") return tr("Another application is using Sushi. Start a new preview to resume Lynx navigation.");
    return {};
}
void QuickPreview::fail(const QString &status, const QString &detail) {
    release(); m_status = status; m_detail = detail; emit changed();
}
void QuickPreview::release() {
    ++m_generation; m_pending = false; m_active = false;
    if (m_ownsSession) { QDBusConnection::sessionBus().unregisterService(sessionName); m_ownsSession = false; sessionOwner = nullptr; }
    // Sushi is a shared desktop service. Never send its global Close or Quit
    // on destruction: another application might have replaced our preview.
    emit changed();
}
void QuickPreview::setPath(const QString &path) {
    if (path.isEmpty()) { setFiles({}); return; }
    setFiles({QUrl::fromLocalFile(QDir::current().absoluteFilePath(path))});
}
void QuickPreview::setFiles(const QList<QUrl> &urls) {
    if (busy()) return;
    release();
    if (urls.isEmpty() || urls.size() > 200) { m_status = urls.isEmpty() ? "empty" : "limit"; emit changed(); return; }
    m_cancel = false; m_status = "loading";
    const auto generation = m_generation;
    auto rows = std::make_shared<QVariantList>();
    auto valid = std::make_shared<bool>(true);
    m_thread = QThread::create([this, urls, rows, valid] {
        QSet<QString> seen;
        for (const auto &url : urls) {
            if (m_cancel) return;
            if (!url.isLocalFile() || !url.host().isEmpty() || url.hasQuery() || url.hasFragment()) { *valid = false; return; }
            QFileInfo file(url.toLocalFile());
            if (!file.isFile() || !file.isReadable()) { *valid = false; return; }
            const auto path = file.absoluteFilePath();
            if (seen.contains(path)) continue;
            seen.insert(path);
            rows->append(QVariantMap{{"name",file.fileName()},{"path",path},{"uri",QUrl::fromLocalFile(path).toString(QUrl::FullyEncoded)}});
        }
    });
    connect(m_thread, &QThread::finished, this, [this, rows, valid, generation] {
        m_thread->deleteLater(); m_thread = nullptr;
        if (generation != m_generation) { emit changed(); return; }
        if (!*valid || rows->isEmpty()) { m_status = "invalid"; emit changed(); return; }
        m_files = *rows; m_index = 0; m_status.clear(); emit changed(); show(0);
    });
    m_thread->start(); emit changed();
}
void QuickPreview::show(int index) {
    if (busy() || index < 0 || index >= m_files.size()) return;
    if (!m_ownsSession) {
        m_ownsSession = !sessionOwner && QDBusConnection::sessionBus().registerService(sessionName);
        if (m_ownsSession) sessionOwner = this;
        if (!m_ownsSession) { fail("occupied"); return; }
    }
    m_index = index; m_pending = true; m_status = "starting"; emit changed();
    const auto generation = ++m_generation;
    auto message = QDBusMessage::createMethodCall(m_service,objectPath,interface,"ShowFile");
    message.setArguments({m_files[index].toMap()["uri"].toString(), QString(), false, qEnvironmentVariable("XDG_ACTIVATION_TOKEN")});
    auto *watcher = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(message,10000),this);
    connect(watcher,&QDBusPendingCallWatcher::finished,this,[this,watcher,generation] {
        QDBusPendingReply<> reply = *watcher; watcher->deleteLater();
        if (generation != m_generation) return;
        m_pending = false;
        if (reply.isError()) {
            const auto name = reply.error().name();
            fail(name.contains("ServiceUnknown") || name.contains("Spawn") ? "unavailable" : "failed", name);
            return;
        }
        m_active = true; m_status = "requested"; emit changed(); emit previewRequested();
    });
}
void QuickPreview::step(int offset) { if (m_active && !busy()) show(m_index + offset); }
void QuickPreview::selectionEvent(uint direction) {
    if (!m_active || busy()) return;
    // Gtk.DirectionType: up/down/left/right. Tab traversal stays with Sushi.
    if (direction == 2 || direction == 4) step(-1);
    else if (direction == 3 || direction == 5) step(1);
}
void QuickPreview::propertiesChanged(const QString &name, const QVariantMap &values, const QStringList &) {
    if (name != interface || (!m_active && !m_pending)) return;
    if (values.contains("ParentHandle") && !values["ParentHandle"].toString().isEmpty()) { fail("external"); return; }
    if (values.contains("Visible") && !values["Visible"].toBool()) { release(); emit previewClosed(); }
}
void QuickPreview::browse() {
    if (busy()) return;
    const QString target = m_index >= 0 ? m_files[m_index].toMap()["path"].toString() : QDir::homePath();
    auto started = std::make_shared<bool>(false);
    bool folio = false;
    const auto manager = resolveManager(&folio);
    m_thread = QThread::create([target, manager, started] {
        QProcess process; process.setProgram(manager); process.setArguments({target});
        process.setStandardOutputFile(QProcess::nullDevice()); process.setStandardErrorFile(QProcess::nullDevice());
        *started = process.startDetached();
    });
    connect(m_thread, &QThread::finished, this, [this, started, folio] {
        m_thread->deleteLater(); m_thread = nullptr;
        m_status = *started ? (folio ? "browsing-folio" : "browsing") : "manager"; emit changed();
    });
    m_thread->start(); emit changed();
}
