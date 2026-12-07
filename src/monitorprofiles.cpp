#include "monitorprofiles.h"
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QElapsedTimer>
#include <QThread>
#include <QEventLoopLocker>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QSaveFile>
#include <QLockFile>
#include <QUuid>
#include <cmath>

namespace {
QStringList codes() { return {"10", "12", "62"}; }
QByteArray read(const QString &path, qint64 limit = 65536) {
    QFile f(path); if (!QFileInfo(path).isFile() || !f.open(QIODevice::ReadOnly)) return {};
    auto bytes = f.read(limit + 1); return bytes.size() <= limit ? bytes : QByteArray();
}
bool write(const QString &path, const QByteArray &bytes) {
    if (QFileInfo(path).isSymLink()) return false;
    QSaveFile f(path); f.setDirectWriteFallback(false);
    return f.open(QIODevice::WriteOnly) && f.write(bytes) == bytes.size() && f.commit();
}
QString identity(const QString &drm, const QString &connector) {
    const auto bytes = read(drm + '/' + connector + "/edid", 4096);
    if (bytes.size() < 128 || bytes.size() % 128 || !bytes.startsWith(QByteArray::fromHex("00ffffffffffff00"))) return {};
    for (int offset = 0; offset < bytes.size(); offset += 128) {
        unsigned sum = 0; for (int i = 0; i < 128; ++i) sum += static_cast<unsigned char>(bytes[offset+i]);
        if (sum % 256) return {};
    }
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}
QVariantMap feature(const QVariantMap &monitor, const QString &code) {
    for (const auto &v : monitor["features"].toList()) if (v.toMap()["code"].toString() == code) return v.toMap();
    return {};
}
QVariantMap find(const QVariantList &monitors, const QString &id) {
    for (const auto &v : monitors) if (v.toMap()["id"].toString() == id) return v.toMap();
    return {};
}
bool number(const QVariant &v, int low, int high) {
    return v.metaType().id() != QMetaType::QString && v.metaType().id() != QMetaType::Bool
        && v.canConvert<double>() && std::isfinite(v.toDouble()) && v.toDouble() == v.toInt() && v.toInt() >= low && v.toInt() <= high;
}
}
QString MonitorProfiles::featureName(const QString &code) {
    if (code == "10") return tr("Brightness");
    if (code == "12") return tr("Contrast");
    return tr("Monitor volume");
}
MonitorProfiles::MonitorProfiles(QObject *parent) : MonitorProfiles(
    QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/westfarthing/cuttlefish", "/sys/class/drm", run,
    qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE").isEmpty() ? QString() : qEnvironmentVariable("XDG_RUNTIME_DIR") + "/hypr/" + qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE") + "/.socket2.sock", parent) {}
MonitorProfiles::MonitorProfiles(QString store, QString drm, Runner runner, QString events, QObject *parent)
    : QObject(parent), m_store(std::move(store)), m_drm(std::move(drm)), m_runner(std::move(runner)) {
    listProfiles();
    if (events.isEmpty()) return;
    connect(&m_events, &QLocalSocket::readyRead, this, [this] {
        while (m_events.canReadLine()) { const auto line = m_events.readLine(); if (line.startsWith("monitoradded") || line.startsWith("monitorremoved")) invalidate(); }
    });
    connect(&m_events, &QLocalSocket::connected, this, [this] { m_reconnect.setInterval(1000); invalidate(); });
    m_reconnect.setSingleShot(true); m_reconnect.setInterval(1000);
    connect(&m_events, &QLocalSocket::disconnected, this, [this] { invalidate(); m_reconnect.start(); });
    connect(&m_events, &QLocalSocket::errorOccurred, &m_reconnect, qOverload<>(&QTimer::start));
    connect(&m_reconnect, &QTimer::timeout, this, [this, events] { m_reconnect.setInterval(qMin(60000, m_reconnect.interval()*2)); m_events.abort(); m_events.connectToServer(events, QIODevice::ReadOnly); });
    m_events.connectToServer(events, QIODevice::ReadOnly);
}
void MonitorProfiles::invalidate() { ++m_generation; m_stale = true; m_plan.clear(); m_review.clear(); if (m_cancel) m_cancel->store(true); m_message = tr("Monitor connection changed. Refresh before reviewing changes."); emit changed(); }
MonitorProfiles::Reply MonitorProfiles::run(const QStringList &args, const std::shared_ptr<std::atomic_bool> &cancelled) {
    if (cancelled->load()) return {false, tr("Monitor operation cancelled.")};
    QProcess p; auto env = QProcessEnvironment::systemEnvironment(); env.insert("LC_ALL", "C"); p.setProcessEnvironment(env);
    p.setStandardInputFile(QProcess::nullDevice()); p.start("ddcutil", QStringList{"--noconfig"} + args);
    if (!p.waitForStarted(3000)) return {false, tr("Cannot start ddcutil: %1").arg(p.errorString())};
    QByteArray out, err; QElapsedTimer clock; clock.start();
    while (p.state() != QProcess::NotRunning && clock.elapsed() < 20000 && !cancelled->load() && out.size()+err.size() <= 65536) {
        p.waitForFinished(100); out += p.readAllStandardOutput(); err += p.readAllStandardError();
    }
    if (p.state() != QProcess::NotRunning) { p.kill(); p.waitForFinished(1000); return {false, tr("Monitor command cancelled, timed out, or exceeded its output limit.")}; }
    out += p.readAllStandardOutput(); err += p.readAllStandardError();
    bool ok = p.exitStatus() == QProcess::NormalExit && p.exitCode() == 0 && out.size()+err.size() <= 65536;
    return {ok, QString::fromUtf8((ok ? out : out + err).left(65536)).trimmed()};
}
QVariantList MonitorProfiles::parseDetection(const QString &text) {
    QVariantList monitors; QVariantMap current;
    auto flush = [&] { if (!current.isEmpty() && monitors.size() < 16) monitors << current; current.clear(); };
    for (const auto &line : text.split('\n')) {
        const auto s = line.trimmed();
        if (QRegularExpression("^Display [0-9]+$").match(s).hasMatch() || s == "Invalid display") { flush(); current["valid"] = s != "Invalid display"; }
        else if (!current.isEmpty()) {
            auto bus = QRegularExpression("^I2C bus:\\s+/dev/i2c-([0-9]{1,5})$").match(s);
            auto connector = QRegularExpression("^DRM connector:\\s+(card[0-9]+-[A-Za-z0-9-]+)$").match(s);
            if (bus.hasMatch()) current["bus"] = bus.captured(1).toInt();
            if (connector.hasMatch()) current["connector"] = connector.captured(1);
            if (s.startsWith("Monitor:")) current["name"] = s.mid(8).trimmed();
        }
    }
    flush(); return monitors;
}
QVariantMap MonitorProfiles::parseValue(const QString &text, const QString &code) {
    if (!codes().contains(code)) return {};
    const auto re = QRegularExpression("^VCP " + code + " C ([0-9]{1,5}) ([0-9]{1,5})$", QRegularExpression::MultilineOption);
    const auto match = re.match(text.trimmed()); if (!match.hasMatch()) return {};
    const int current = match.captured(1).toInt(), maximum = match.captured(2).toInt();
    if (maximum < 1 || maximum > 65535 || current > maximum) return {};
    return {{"code",code}, {"current",current}, {"target",current}, {"maximum",maximum}};
}
MonitorProfiles::Snapshot MonitorProfiles::scan(const QString &drm, const Runner &runner, const std::shared_ptr<std::atomic_bool> &cancelled) {
    Snapshot result; auto detected = runner({"detect", "--brief"}, cancelled);
    if (!detected.ok) { result.error = tr("Monitor discovery failed: %1").arg(detected.text); return result; }
    const auto items = parseDetection(detected.text); QSet<QString> ids;
    for (const auto &item : items) {
        if (cancelled->load()) { result.error = tr("Monitor operation cancelled."); break; }
        auto monitor = item.toMap(); const auto connector = monitor["connector"].toString(); const auto edid = identity(drm, connector);
        monitor["edid"] = edid; monitor["id"] = connector + ':' + edid;
        QVariantList features;
        if (monitor["valid"].toBool() && monitor.contains("bus") && !connector.isEmpty() && !edid.isEmpty() && !ids.contains(monitor["id"].toString())) {
            ids.insert(monitor["id"].toString());
            for (const auto &code : codes()) {
                auto reply = runner({"--bus", monitor["bus"].toString(), "getvcp", code, "--brief"}, cancelled);
                auto value = reply.ok ? parseValue(reply.text, code) : QVariantMap(); if (!value.isEmpty()) features << value;
            }
        }
        monitor["features"] = features; result.monitors << monitor;
    }
    if (cancelled->load()) result.error = tr("Monitor operation cancelled.");
    return result;
}
bool MonitorProfiles::dirty() const {
    for (const auto &m : m_monitors) for (const auto &f : m.toMap()["features"].toList()) if (f.toMap()["current"] != f.toMap()["target"]) return true;
    return false;
}
void MonitorProfiles::cancel() { if (m_cancel) m_cancel->store(true); }
void MonitorProfiles::refresh() {
    if (m_busy) return;
    m_busy = true; m_plan.clear(); m_review.clear(); m_message.clear(); m_cancel = std::make_shared<std::atomic_bool>(false); emit changed();
    auto result = std::make_shared<Snapshot>(); auto locker = std::make_shared<QEventLoopLocker>(); const auto generation = m_generation;
    auto *worker = QThread::create([result, locker, runner=m_runner, drm=m_drm, cancelled=m_cancel] { *result = scan(drm, runner, cancelled); });
    connect(worker, &QThread::finished, this, [this, result, locker, worker, generation] {
        m_busy = false; m_cancel.reset(); m_stale = generation != m_generation || !result->error.isEmpty();
        if (!m_stale) m_monitors = result->monitors;
        m_message = result->error;
        if (!m_stale && m_monitors.isEmpty()) m_message = tr("No DDC monitors were found. Check connections, DDC/CI, and i2c permissions.");
        m_plan.clear(); listProfiles(); emit changed(); worker->deleteLater();
    }); worker->start();
}
void MonitorProfiles::setTarget(int index, const QString &code, int value) {
    if (m_busy || m_stale || index < 0 || index >= m_monitors.size()) return;
    auto monitor = m_monitors[index].toMap(); auto features = monitor["features"].toList();
    for (auto &f : features) { auto map = f.toMap(); if (map["code"] == code && value >= 0 && value <= map["maximum"].toInt()) { map["target"] = value; f = map; } }
    monitor["features"] = features; m_monitors[index] = monitor; m_plan.clear(); m_review.clear(); emit changed();
}
void MonitorProfiles::linkBrightness(int percent) {
    if (percent < 0 || percent > 100) return;
    for (int i=0; i<m_monitors.size(); ++i) { const auto f = feature(m_monitors[i].toMap(), "10"); if (!f.isEmpty()) setTarget(i, "10", qRound(percent*f["maximum"].toDouble()/100.)); }
}
QVariantMap MonitorProfiles::profile(const QString &name, bool current) const {
    QVariantList monitors;
    for (const auto &v : m_monitors) { auto m = v.toMap(); QVariantMap values;
        for (const auto &f : m["features"].toList()) { auto map = f.toMap(); values[map["code"].toString()] = map[current ? "current" : "target"]; }
        if (!values.isEmpty()) monitors << QVariantMap{{"id",m["id"]}, {"values",values}};
    }
    return {{"schema",1}, {"name",name}, {"monitors",monitors}};
}
QString MonitorProfiles::validateProfile(const QVariantMap &p) {
    if (p.keys() != QStringList{"monitors","name","schema"} || !number(p["schema"],1,1) || p["name"].metaType().id() != QMetaType::QString || p["name"].toString().trimmed().isEmpty() || p["name"].toString().size() > 80 || p["name"].toString().contains(QRegularExpression("[\\x00-\\x1f]")) || p["monitors"].metaType().id() != QMetaType::QVariantList) return tr("Invalid monitor profile format.");
    const auto monitors = p["monitors"].toList(); if (monitors.isEmpty() || monitors.size()>16) return tr("A profile needs between one and sixteen supported monitors.");
    QSet<QString> seen;
    for (const auto &v : monitors) {
        const auto m=v.toMap(); const auto id=m["id"].toString(); const auto values=m["values"].toMap();
        if (m.keys()!=QStringList{"id","values"} || !QRegularExpression("^card[0-9]+-[A-Za-z0-9-]+:[a-f0-9]{64}$").match(id).hasMatch() || seen.contains(id) || values.isEmpty()) return tr("Invalid or duplicate monitor identity.");
        seen.insert(id);
        for (auto it=values.begin();it!=values.end();++it) if (!codes().contains(it.key()) || !number(it.value(),0,65535)) return tr("Unsupported monitor control or value.");
    }
    return {};
}
QString MonitorProfiles::check(const QString &path) { return validateProfile(QJsonDocument::fromJson(read(path)).object().toVariantMap()); }
void MonitorProfiles::listProfiles() {
    m_profiles.clear(); const auto files=QDir(m_store).entryList({"*.json"},QDir::Files,QDir::Time);
    for (const auto &file:files) { if (m_profiles.size()>=100) break; const auto p=QJsonDocument::fromJson(read(m_store+'/'+file)).object().toVariantMap(); if (validateProfile(p).isEmpty()) m_profiles << QVariantMap{{"file",file},{"name",p["name"]}}; }
}
void MonitorProfiles::saveProfile(const QString &name) {
    if (m_busy || m_stale) return;
    const auto p=profile(name.trimmed()); m_message=validateProfile(p);
    if (m_message.isEmpty()) {
        if (!QDir().mkpath(m_store) || !write(m_store+'/'+QUuid::createUuid().toString(QUuid::Id128)+".json",QJsonDocument(QJsonObject::fromVariantMap(p)).toJson())) m_message=tr("Could not save the monitor profile.");
        else m_message=tr("Saved draft values as a new profile. Nothing was applied.");
    }
    listProfiles(); emit changed();
}
void MonitorProfiles::loadProfile(const QString &file) {
    if (m_busy || m_stale || file.contains('/') || file.contains('\\')) return;
    const auto p=QJsonDocument::fromJson(read(m_store+'/'+file)).object().toVariantMap(); m_message=validateProfile(p);
    if (!m_message.isEmpty()) { emit changed(); return; }
    auto draft=m_monitors;
    for (auto &entry:draft) { auto monitor=entry.toMap(); auto features=monitor["features"].toList(); for (auto &v:features) { auto f=v.toMap(); f["target"]=f["current"]; v=f; } monitor["features"]=features; entry=monitor; }
    for (const auto &v:p["monitors"].toList()) {
        const auto saved=v.toMap(); auto connected=find(draft,saved["id"].toString());
        if (connected.isEmpty()) { m_message=tr("A profile monitor is missing or connected to a different port. No draft values were loaded."); emit changed(); return; }
        const auto values=saved["values"].toMap(); auto features=connected["features"].toList();
        for (auto it=values.begin();it!=values.end();++it) {
            auto f=feature(connected,it.key()); if (f.isEmpty() || it.value().toInt()>f["maximum"].toInt()) { m_message=tr("A profile control is unavailable or outside the monitor's current range."); emit changed(); return; }
            for (auto &entry:features) { auto map=entry.toMap(); if (map["code"]==it.key()) { map["target"]=it.value(); entry=map; } }
        }
        connected["features"]=features; for (auto &entry:draft) if (entry.toMap()["id"]==saved["id"]) entry=connected;
    }
    m_monitors=draft; m_plan.clear(); m_review.clear(); m_message=tr("Profile loaded into the draft. Review before applying."); emit changed();
}
bool MonitorProfiles::preview() {
    if (m_busy || m_stale || !dirty()) return false;
    QStringList lines; m_plan=m_monitors;
    for (const auto &v:m_plan) { const auto m=v.toMap(); for (const auto &entry:m["features"].toList()) { const auto f=entry.toMap(); if (f["current"]!=f["target"]) lines << tr("%1 — %2: %3 → %4 (maximum %5)").arg(m["connector"].toString(),featureName(f["code"].toString()),f["current"].toString(),f["target"].toString(),f["maximum"].toString()); } }
    m_review=lines.join('\n'); emit changed(); return !lines.isEmpty();
}
void MonitorProfiles::apply() {
    if (m_busy || m_stale || m_plan.isEmpty() || m_plan != m_monitors) return;
    const auto plan=m_plan; const auto previous=profile(tr("Before last apply"),true); m_busy=true; m_cancel=std::make_shared<std::atomic_bool>(false); m_message.clear(); emit changed();
    auto message=std::make_shared<QString>(); auto locker=std::make_shared<QEventLoopLocker>();
    auto *worker=QThread::create([plan,previous,message,locker,runner=m_runner,drm=m_drm,store=m_store,cancelled=m_cancel] {
        if (!QDir().mkpath(store)) { *message=tr("Cannot create the monitor profile folder."); return; }
        QLockFile lock(store+"/.apply.lock"); if (!lock.tryLock()) { *message=tr("Another monitor apply is in progress."); return; }
        const auto fresh=scan(drm,runner,cancelled); if (!fresh.error.isEmpty()) { *message=fresh.error; return; }
        QVariantList changes;
        for (const auto &v:plan) { const auto m=v.toMap(); const auto now=find(fresh.monitors,m["id"].toString());
            for (const auto &entry:m["features"].toList()) { const auto f=entry.toMap(); if (f["current"]==f["target"]) continue; const auto latest=feature(now,f["code"].toString());
                if (now.isEmpty() || latest.isEmpty() || latest["current"]!=f["current"] || latest["maximum"]!=f["maximum"]) { *message=tr("Monitor values or connections changed after review. Refresh and review again; nothing was applied."); return; }
                changes << QVariantMap{{"monitor",now},{"feature",f}};
            }
        }
        if (cancelled->load()) { *message=tr("Monitor operation cancelled."); return; }
        if (!write(store+"/previous.json",QJsonDocument(QJsonObject::fromVariantMap(previous)).toJson())) { *message=tr("Cannot save the previous monitor values; nothing was applied."); return; }
        int completed=0;
        for (const auto &entry:changes) {
            const auto change=entry.toMap(), m=change["monitor"].toMap(), f=change["feature"].toMap(); const auto code=f["code"].toString();
            auto fail=[&](const QString &reason) { *message=tr("Stopped after %1 verified changes: %2. A command may have taken effect. Refresh to inspect the displays; the previous-values profile is available.").arg(completed).arg(reason); };
            if (cancelled->load() || identity(drm,m["connector"].toString())!=m["edid"].toString()) { fail(tr("Monitor disconnected or operation cancelled")); return; }
            // Resolve the bus again before each write. Bus numbers are never persisted in profiles.
            const auto detected=runner({"detect","--brief"},cancelled); bool matches=false;
            if (detected.ok) for (const auto &d:parseDetection(detected.text)) { const auto map=d.toMap(); if (map["valid"].toBool() && map["connector"]==m["connector"] && map["bus"]==m["bus"]) matches=true; }
            if (!matches) { fail(tr("Monitor connection changed")); return; }
            const QStringList base={"--bus",m["bus"].toString()}; auto before=runner(base+QStringList{"getvcp",code,"--brief"},cancelled);
            if (!before.ok || parseValue(before.text,code)["current"]!=f["current"]) { fail(tr("Monitor value changed")); return; }
            const auto set=runner(base+QStringList{"setvcp",code,f["target"].toString(),"--verify"},cancelled);
            if (!set.ok) { fail(set.text); return; }
            auto after=runner(base+QStringList{"getvcp",code,"--brief"},cancelled);
            if (!after.ok || parseValue(after.text,code)["current"]!=f["target"]) { fail(tr("The monitor did not confirm the requested value")); return; }
            ++completed;
        }
        *message=tr("Applied and verified %1 monitor changes. Refresh to read the new values.").arg(completed);
    });
    connect(worker,&QThread::finished,this,[this,message,locker,worker] { m_busy=false; m_cancel.reset(); m_stale=true; m_plan.clear(); m_review.clear(); m_message=*message; listProfiles(); emit changed(); worker->deleteLater(); }); worker->start();
}
