#include "themescheduler.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThread>
#include <QTimeZone>
#include <QEventLoopLocker>
#include <QElapsedTimer>
#include <memory>
#include <signal.h>
#include <unistd.h>

namespace {
const QByteArray marker("# Managed by Westfarthing Moth\n");
QByteArray read(const QString &path) {
    QFile f(path); if (!QFileInfo(path).isFile() || !f.open(QIODevice::ReadOnly) || f.size() > 65536) return {};
    return f.read(65537);
}
bool write(const QString &path, const QByteArray &bytes) {
    if (QFileInfo(path).isSymLink() || !QDir().mkpath(QFileInfo(path).absolutePath())) return false;
    QSaveFile f(path); f.setDirectWriteFallback(false);
    return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size() && f.commit();
}
bool slug(const QString &name) { return QRegularExpression("^[a-z0-9][a-z0-9-]{0,63}$").match(name).hasMatch(); }
bool installed(const ThemeScheduler::Paths &paths, const QString &name) {
    return slug(name) && (QFileInfo(paths.userThemes + '/' + name + "/colors.toml").isFile() || QFileInfo(paths.stockThemes + '/' + name + "/colors.toml").isFile());
}
QVariantMap defaults() { return {{"schema",1}, {"enabled",false}, {"lightTheme","catppuccin-latte"}, {"darkTheme","tokyo-night"}, {"lightAt","07:00"}, {"darkAt","19:00"}, {"pauseUntil",qint64(0)}}; }
QString timerName() { return "westfarthing-moth.timer"; }
QString serviceName() { return "westfarthing-moth.service"; }
}
ThemeScheduler::Paths ThemeScheduler::paths() {
    return {QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/westfarthing/moth",
        QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + "/systemd/user", "/usr/share/omarchy/themes",
        QDir::homePath() + "/.config/omarchy/themes", QDir::homePath() + "/.local/state/omarchy/current/theme.name", QCoreApplication::applicationFilePath()};
}
ThemeScheduler::ThemeScheduler(QObject *parent) : ThemeScheduler(paths(), run, parent) {}
ThemeScheduler::ThemeScheduler(Paths paths, Runner runner, QObject *parent) : QObject(parent), m_paths(std::move(paths)), m_runner(std::move(runner)) {
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] { refreshStatus(); });
    reload();
}
QString ThemeScheduler::validate(const QVariantMap &config) {
    if (config.keys() != QStringList{"darkAt","darkTheme","enabled","lightAt","lightTheme","pauseUntil","schema"}
        || config["schema"].toDouble() != 1 || config["schema"].metaType().id() == QMetaType::Bool || config["schema"].metaType().id() == QMetaType::QString
        || config["enabled"].metaType().id() != QMetaType::Bool)
        return tr("Unsupported Moth schedule format.");
    for (const auto &key : {"lightTheme", "darkTheme"}) if (config[key].metaType().id() != QMetaType::QString || !slug(config[key].toString())) return tr("Choose valid installed theme names.");
    for (const auto &key : {"lightAt", "darkAt"}) if (!QRegularExpression("^(?:[01][0-9]|2[0-3]):[0-5][0-9]$").match(config[key].toString()).hasMatch()) return tr("Enter times as HH:mm using the 24-hour clock.");
    if (config["lightAt"] == config["darkAt"]) return tr("Light and dark switch times must differ.");
    bool ok = false; const auto pause = config["pauseUntil"].toLongLong(&ok);
    if (!ok || pause < 0 || pause > 253402300799LL || config["pauseUntil"].metaType().id() == QMetaType::QString || config["pauseUntil"].metaType().id() == QMetaType::Bool
        || config["pauseUntil"].toDouble() != double(pause)) return tr("Invalid schedule pause timestamp.");
    return {};
}
QString ThemeScheduler::check(const QString &path) { return validate(QJsonDocument::fromJson(read(path)).object().toVariantMap()); }
QString ThemeScheduler::selectedTheme(const QVariantMap &config, const QDateTime &now) {
    if (!validate(config).isEmpty() || !config["enabled"].toBool() || config["pauseUntil"].toLongLong() > now.toSecsSinceEpoch()) return {};
    const auto light = QTime::fromString(config["lightAt"].toString(), "HH:mm"), dark = QTime::fromString(config["darkAt"].toString(), "HH:mm");
    const bool useLight = light < dark ? now.time() >= light && now.time() < dark : now.time() >= light || now.time() < dark;
    return config[useLight ? "lightTheme" : "darkTheme"].toString();
}
QByteArray ThemeScheduler::timerUnit(const QVariantMap &config) {
    if (!validate(config).isEmpty()) return {};
    QByteArray result = marker + "[Unit]\nDescription=Westfarthing Moth theme schedule\nPartOf=graphical-session.target\nAfter=graphical-session.target\n\n[Timer]\nOnActiveSec=10s\n";
    for (const auto &key : {"lightAt", "darkAt"}) result += "OnCalendar=*-*-* " + config[key].toString().toLatin1() + ":00\n";
    if (config["pauseUntil"].toLongLong() > 0) result += "OnCalendar=" + QDateTime::fromSecsSinceEpoch(config["pauseUntil"].toLongLong(), QTimeZone::UTC).toString("yyyy-MM-dd HH:mm:ss").toLatin1() + " UTC\n";
    return result + "OnClockChange=true\nOnTimezoneChange=true\nPersistent=true\nAccuracySec=1s\n\n[Install]\nWantedBy=graphical-session.target\n";
}
QByteArray ThemeScheduler::serviceUnit(const QString &executable) {
    if (!QDir::isAbsolutePath(executable) || executable.contains('\n') || executable.contains('\r') || executable.contains(QChar::Null)) return {};
    auto escaped = executable; escaped.replace('\\', "\\\\"); escaped.replace('"', "\\\""); escaped.replace('%', "%%"); escaped.replace('$', "$$");
    return marker + "[Unit]\nDescription=Apply the scheduled Westfarthing theme\nAfter=graphical-session.target\nPartOf=graphical-session.target\n\n[Service]\nType=oneshot\nTimeoutStartSec=90s\nExecStart=\"" + escaped.toUtf8() + "\" theme-tick\n";
}
ThemeScheduler::Reply ThemeScheduler::run(const QString &program, const QStringList &arguments) {
    QProcess p; p.setChildProcessModifier([] { ::setsid(); }); p.setStandardInputFile(QProcess::nullDevice()); p.start(program, arguments);
    if (!p.waitForStarted(5000)) return {false, p.errorString()};
    QByteArray output; QElapsedTimer time; time.start();
    while (p.state() != QProcess::NotRunning && time.elapsed() < 60000) {
        p.waitForFinished(100); output += p.readAllStandardOutput(); output += p.readAllStandardError();
        if (output.size() > 65536) break;
    }
    if (p.state() != QProcess::NotRunning) { ::kill(-p.processId(), SIGKILL); p.kill(); p.waitForFinished(2000); return {false, tr("The schedule command timed out or produced too much output.")}; }
    output += p.readAllStandardOutput(); output += p.readAllStandardError();
    return {p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0, QString::fromUtf8(output.left(65536)).trimmed()};
}
ThemeScheduler::Reply ThemeScheduler::tick(const Paths &paths, Runner runner, const QDateTime &now) {
    if (!QFileInfo::exists(paths.store + "/settings.json")) return {true, tr("No theme schedule has been saved.")};
    QLockFile lock(paths.store + "/.lock"); if (!lock.tryLock(10000)) return {false, tr("Another Moth operation is in progress.")};
    auto report = [&](bool ok, const QString &message) {
        if (!write(paths.store + "/status.json", QJsonDocument(QJsonObject{{"ok",ok}, {"message",message}, {"at",now.toString(Qt::ISODate)}}).toJson()))
            return Reply{false, tr("Cannot write Moth's status record.")};
        return Reply{ok, message};
    };
    const auto config = QJsonDocument::fromJson(read(paths.store + "/settings.json")).object().toVariantMap();
    const auto error = validate(config); if (!error.isEmpty()) return report(false, error);
    const auto theme = selectedTheme(config, now);
    if (theme.isEmpty()) return report(true, tr("Schedule disabled or paused; the current theme is unchanged."));
    if (!installed(paths, theme)) return report(false, tr("The scheduled theme is no longer installed: %1").arg(theme));
    if (QString::fromUtf8(read(paths.currentTheme)).trimmed() == theme) return report(true, tr("Scheduled theme is already active: %1").arg(theme));
    const auto result = runner("omarchy", {"theme", "set", theme});
    if (!result.ok) return report(false, tr("Theme switch failed: %1").arg(result.text));
    if (QString::fromUtf8(read(paths.currentTheme)).trimmed() != theme) return report(false, tr("The theme command finished, but the selected theme was not confirmed."));
    return report(true, tr("Applied scheduled theme: %1").arg(theme));
}
void ThemeScheduler::refreshStatus() {
    const auto status = QJsonDocument::fromJson(read(m_paths.store + "/status.json")).object();
    m_status = status.isEmpty() ? tr("No scheduled switch has run yet.") : status["at"].toString() + "\n" + status["message"].toString();
    if (QFileInfo(m_paths.store).isDir() && !m_watcher.directories().contains(m_paths.store)) m_watcher.addPath(m_paths.store);
    emit changed();
}
void ThemeScheduler::reload() {
    if (m_busy) return;
    m_themes.clear();
    for (const auto &root : {m_paths.stockThemes, m_paths.userThemes}) for (const auto &name : QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        if (installed(m_paths, name) && !m_themes.contains(name)) m_themes << name;
    m_themes.sort(); m_snapshot = read(m_paths.store + "/settings.json");
    m_draft = m_snapshot.isEmpty() ? defaults() : QJsonDocument::fromJson(m_snapshot).object().toVariantMap();
    m_message = validate(m_draft);
    if (!m_message.isEmpty()) m_draft = defaults();
    m_saved = m_draft; m_plan.clear(); m_review.clear(); refreshStatus();
}
void ThemeScheduler::setField(const QString &key, const QVariant &value) {
    if (m_busy || key == "schema" || !m_draft.contains(key) || m_draft[key] == value) return;
    m_draft[key] = value; m_plan.clear(); m_review.clear(); m_message.clear(); emit changed();
}
void ThemeScheduler::pauseHour() { setField("pauseUntil", QDateTime::currentSecsSinceEpoch() + 3600); }
void ThemeScheduler::resume() { setField("pauseUntil", qint64(0)); }
bool ThemeScheduler::preview() {
    if (m_busy) return false;
    m_plan.clear(); m_review.clear(); m_message = validate(m_draft);
    if (m_message.isEmpty() && m_draft["enabled"].toBool() && (!installed(m_paths, m_draft["lightTheme"].toString()) || !installed(m_paths, m_draft["darkTheme"].toString())))
        m_message = tr("Both selected themes must be installed before enabling the schedule.");
    if (!m_message.isEmpty()) { emit changed(); return false; }
    m_plan = m_draft;
    m_review = tr("Schedule: %1\nLight theme: %2 at %3\nDark theme: %4 at %5\nPause until: %6\n\nTimes use the desktop's local timezone. Enabling or resuming applies the theme appropriate for the current time. Disabling keeps the current theme.")
        .arg(m_draft["enabled"].toBool() ? tr("Enabled") : tr("Disabled"), m_draft["lightTheme"].toString(), m_draft["lightAt"].toString(), m_draft["darkTheme"].toString(), m_draft["darkAt"].toString(),
             m_draft["pauseUntil"].toLongLong() > QDateTime::currentSecsSinceEpoch() ? QDateTime::fromSecsSinceEpoch(m_draft["pauseUntil"].toLongLong()).toString(Qt::ISODate) : tr("Not paused"));
    emit changed(); return true;
}
void ThemeScheduler::apply() {
    if (m_busy || m_plan.isEmpty()) return;
    const auto paths = m_paths; const auto runner = m_runner; const auto plan = m_plan; const auto snapshot = m_snapshot;
    m_busy = true; m_plan.clear(); m_review.clear(); emit changed();
    auto result = std::make_shared<Reply>(); auto locker = std::make_shared<QEventLoopLocker>();
    auto *worker = QThread::create([paths, runner, plan, snapshot, result, locker] {
        auto fail = [&](const QString &message) { *result = {false, message}; };
        if (!QDir().mkpath(paths.store) || !QDir().mkpath(paths.units)) { fail(tr("Cannot create Moth's settings or timer folder.")); return; }
        QLockFile lock(paths.store + "/.lock"); if (!lock.tryLock(0)) { fail(tr("Another Moth operation is in progress.")); return; }
        const auto configPath = paths.store + "/settings.json", timerPath = paths.units + '/' + timerName(), servicePath = paths.units + '/' + serviceName();
        if (read(configPath) != snapshot || QFileInfo(configPath).isSymLink()) { fail(tr("Schedule changed on disk. Reload before saving.")); return; }
        if (plan["enabled"].toBool() && (!installed(paths, plan["lightTheme"].toString()) || !installed(paths, plan["darkTheme"].toString()))) { fail(tr("Both selected themes must be installed before enabling the schedule.")); return; }
        const auto oldTimer = read(timerPath), oldService = read(servicePath);
        if ((QFileInfo::exists(timerPath) && !oldTimer.startsWith(marker)) || (QFileInfo::exists(servicePath) && !oldService.startsWith(marker))
            || QFileInfo(timerPath).isSymLink() || QFileInfo(servicePath).isSymLink()) { fail(tr("Existing timer files are not managed by Moth.")); return; }
        const auto service = serviceUnit(paths.executable); if (service.isEmpty()) { fail(tr("The Westfarthing executable path cannot be used in a timer.")); return; }
        auto ctl = [&](const QStringList &args) { return runner("systemctl", QStringList{"--user"} + args); };
        const bool oldEnabled = !oldTimer.isEmpty() && ctl({"is-enabled", "--quiet", timerName()}).ok;
        const bool oldActive = !oldTimer.isEmpty() && ctl({"is-active", "--quiet", timerName()}).ok;
        // Save a disk snapshot before touching units. On a command failure restore
        // these files and the previous enabled state; the current theme is separate.
        const auto backup = QJsonDocument(QJsonObject{{"config",QString::fromLatin1(snapshot.toBase64())},{"timer",QString::fromLatin1(oldTimer.toBase64())},{"service",QString::fromLatin1(oldService.toBase64())}}).toJson();
        if (!write(paths.store + "/previous.json", backup)) { fail(tr("Cannot save the previous schedule.")); return; }
        auto stopped = ctl({"stop", timerName()});
        if (!stopped.ok && !oldTimer.isEmpty()) { fail(tr("Cannot stop the previous timer: %1").arg(stopped.text)); return; }
        auto rollback = [&] {
            bool ok = !QFileInfo::exists(timerPath) || ctl({"disable", "--now", timerName()}).ok;
            for (const auto &entry : {qMakePair(configPath,snapshot),qMakePair(timerPath,oldTimer),qMakePair(servicePath,oldService)})
                ok = (entry.second.isEmpty() ? (!QFileInfo::exists(entry.first) || QFile::remove(entry.first)) : write(entry.first, entry.second)) && ok;
            ok = ctl({"daemon-reload"}).ok && ok;
            if (!oldTimer.isEmpty()) {
                ok = ctl({oldEnabled ? "enable" : "disable", timerName()}).ok && ok;
                ok = ctl({oldActive ? "restart" : "stop", timerName()}).ok && ok;
            }
            return ok;
        };
        bool ok = write(configPath,QJsonDocument::fromVariant(plan).toJson()) && write(servicePath,service) && write(timerPath,timerUnit(plan));
        Reply command;
        if (ok) { command = ctl({"daemon-reload"}); ok = command.ok; }
        if (ok) { command = ctl({plan["enabled"].toBool() ? "enable" : "disable", "--now", timerName()}); ok = command.ok; }
        if (ok && plan["enabled"].toBool()) { command = ctl({"restart", timerName()}); ok = command.ok; }
        if (!ok) { const bool restored = rollback(); fail(tr("Schedule setup failed: %1\nPrevious setup restored: %2").arg(command.text, restored ? tr("Yes") : tr("No — inspect the saved backup"))); return; }
        lock.unlock();
        if (plan["enabled"].toBool()) {
            command = ctl({"start", serviceName()});
            if (!command.ok) { fail(tr("Schedule saved, but its initial switch failed: %1").arg(command.text)); return; }
        }
        *result = {true,tr("Theme schedule saved.")};
    });
    connect(worker, &QThread::finished, this, [this, worker, result, locker] {
        m_busy = false;
        if (result->ok) reload();
        else { m_snapshot = read(m_paths.store + "/settings.json"); m_saved = QJsonDocument::fromJson(m_snapshot).object().toVariantMap(); }
        m_message = result->text; refreshStatus(); worker->deleteLater();
    });
    worker->start();
}
