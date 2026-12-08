#include "colortools.h"
#include <QColor>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLockFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <memory>
#include <cmath>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <cerrno>

namespace {
constexpr int HistoryLimit = 100, PaletteLimit = 32, ColorsLimit = 128, FileLimit = 256 * 1024;
QJsonObject emptyState() { return {{"version", 1}, {"history", QJsonArray()}, {"palettes", QJsonArray()}}; }
bool validName(const QString &name) {
    if (name.isEmpty() || name != name.trimmed() || name.size() > 64) return false;
    for (const auto c : name) if (!c.isPrint()) return false;
    return true;
}
bool validColors(const QJsonValue &value, int maximum) {
    if (!value.isArray() || value.toArray().size() > maximum) return false;
    QSet<QString> seen;
    for (const auto &v : value.toArray()) {
        const auto color = v.toString();
        if (ColorTools::normalize(color) != color || color.isEmpty() || seen.contains(color)) return false;
        seen.insert(color);
    }
    return true;
}
QJsonObject failure(const QString &code) { return {{"error", code}}; }
}

QString ColorTools::defaultPath() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/westfarthing/colors.json";
}
QString ColorTools::normalize(const QString &hex) {
    static const QRegularExpression pattern("^#[0-9a-fA-F]{6}$");
    const auto text = hex.trimmed();
    return pattern.match(text).hasMatch() ? text.toUpper() : QString();
}
QVariantMap ColorTools::describe(const QString &hex) {
    const QString text = normalize(hex);
    if (text.isEmpty()) return {};
    const QColor color(text);
    const int hue = color.hslHue() < 0 ? 0 : qRound(color.hslHueF() * 360.0) % 360;
    // CSS text is locale-independent, even when UI numbers use another locale.
    return {{"hex", text},
        {"rgb", QString("rgb(%1, %2, %3)").arg(color.red()).arg(color.green()).arg(color.blue())},
        {"hsl", QString("hsl(%1, %2%, %3%)").arg(hue).arg(qRound(color.hslSaturationF()*100)).arg(qRound(color.lightnessF()*100))}};
}
QJsonObject ColorTools::readStore(const QString &path) {
    // Open without following symlinks or blocking on a substituted FIFO, then
    // validate the opened file rather than trusting an earlier path lookup.
    const int fd = ::open(QFile::encodeName(path).constData(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) return errno == ENOENT ? QJsonObject{{"state", emptyState()}} : failure("read-failed");
    struct stat st{};
    if (::fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_size > FileLimit) { ::close(fd); return failure("store-invalid"); }
    QFile file;
    if (!file.open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) { ::close(fd); return failure("read-failed"); }
    const auto bytes = file.read(FileLimit + 1);
    if (file.error() != QFileDevice::NoError || bytes.size() > FileLimit) return failure("read-failed");
    const auto doc = QJsonDocument::fromJson(bytes);
    const auto state = doc.object();
    if (!doc.isObject() || state["version"] != QJsonValue(1) || !validColors(state["history"], HistoryLimit)
        || !state["palettes"].isArray() || state["palettes"].toArray().size() > PaletteLimit) return failure("store-invalid");
    QSet<QString> names;
    for (const auto &v : state["palettes"].toArray()) {
        const auto p = v.toObject(); const auto name = p["name"].toString();
        if (!validName(name) || names.contains(name.toCaseFolded()) || !validColors(p["colors"], ColorsLimit)) return failure("store-invalid");
        names.insert(name.toCaseFolded());
    }
    return {{"state", state}};
}

ColorTools::ColorTools(QObject *parent, const QString &statePath, const QString &picker, const QString &copy)
    : QObject(parent), m_path(statePath.isEmpty() ? defaultPath() : statePath), m_picker(picker), m_copy(copy), m_state(emptyState()) {
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, [this] { m_status = "timeout"; if (m_process) m_process->kill(); });
}
ColorTools::~ColorTools() {
    if (m_thread) { m_thread->disconnect(this); m_thread->wait(); delete m_thread; }
    if (m_process) { m_process->disconnect(this); m_process->kill(); m_process->waitForFinished(1000); }
}
QStringList ColorTools::history() const {
    QStringList result; for (const auto &v : m_state["history"].toArray()) result << v.toString(); return result;
}
QVariantList ColorTools::palettes() const { return m_state["palettes"].toArray().toVariantList(); }
QString ColorTools::message() const {
    if (m_status == "loading") return tr("Loading colors…");
    if (m_status == "saving") return tr("Saving colors…");
    if (m_status == "saved") return tr("Colors saved.");
    if (m_status == "picking") return tr("Select a screen color. Escape cancels.");
    if (m_status == "copying") return tr("Copying…");
    if (m_status == "copied") return tr("Color copied.");
    if (m_status == "cancelled") return tr("Cancelled.");
    if (m_status == "invalid-color") return tr("Enter a six-digit HEX color, such as #7AA2F7.");
    if (m_status == "store-invalid") return tr("The saved color file is invalid or unsupported. It has not been overwritten.");
    if (m_status == "read-failed") return tr("Could not read saved colors. Check file permissions and try Refresh.");
    if (m_status == "save-failed") return tr("Could not save colors. Your saved file is unchanged; check folder permissions and retry.");
    if (m_status == "locked") return tr("Another Chameleon window is saving colors. Try again.");
    if (m_status == "name") return tr("Use a unique palette name of 1–64 characters, without control characters.");
    if (m_status == "missing") return tr("That palette no longer exists. Refresh and choose another palette.");
    if (m_status == "limit") return tr("Limit reached: 32 palettes, with up to 128 colors each.");
    if (m_status == "picker-failed") return tr("Screen picking failed. Check hyprpicker and your Wayland session.");
    if (m_status == "copy-failed") return tr("Could not copy the color. Check wl-clipboard and your Wayland session.");
    if (m_status == "timeout") return tr("The color provider timed out. Try again.");
    return {};
}
void ColorTools::select(const QString &hex) {
    if (busy()) return;
    const auto color = normalize(hex);
    if (color.isEmpty()) m_status = "invalid-color";
    else { m_selected = color; m_status.clear(); }
    emit changed();
}
void ColorTools::reload() { if (!busy()) update("load"); }
void ColorTools::remember(const QString &hex) {
    if (busy()) return;
    select(hex); if (normalize(hex).isEmpty()) return;
    update("remember", {}, m_selected);
}
void ColorTools::clearHistory() { if (!busy()) update("clear"); }
void ColorTools::createPalette(const QString &name) { if (!busy()) update("create", name.trimmed()); }
void ColorTools::renamePalette(const QString &name, const QString &newName) { if (!busy()) update("rename", name, newName.trimmed()); }
void ColorTools::deletePalette(const QString &name) { if (!busy()) update("delete", name); }
void ColorTools::addToPalette(const QString &name) { if (!busy() && !m_selected.isEmpty()) update("add", name, m_selected); }
void ColorTools::removeFromPalette(const QString &name, const QString &hex) { if (!busy()) update("remove", name, normalize(hex)); }

void ColorTools::update(const QString &operation, const QString &name, const QString &value) {
    m_status = operation == "load" ? "loading" : "saving";
    auto result = std::make_shared<QJsonObject>();
    m_thread = QThread::create([path=m_path, operation, name, value, result] {
        const bool write = operation != "load";
        if (write && !QDir().mkpath(QFileInfo(path).absolutePath())) { *result = failure("save-failed"); return; }
        QLockFile lock(path + ".lock");
        if (write && !lock.tryLock(0)) { *result = failure(lock.error() == QLockFile::LockFailedError ? "locked" : "save-failed"); return; }
        // Reload inside the lock so simultaneous launcher and tray windows do
        // not overwrite each other's history or palette changes.
        *result = readStore(path);
        if (result->contains("error") || !write) return;
        QJsonObject state = (*result)["state"].toObject();
        QJsonArray history = state["history"].toArray(), palettes = state["palettes"].toArray();
        int index = -1;
        for (int i = 0; i < palettes.size(); ++i) if (palettes[i].toObject()["name"].toString() == name) index = i;
        if (operation == "remember") {
            QJsonArray recent{value};
            for (const auto &v : history) if (v.toString() != value && recent.size() < HistoryLimit) recent.append(v);
            history = recent;
        } else if (operation == "clear") history = {};
        else if (operation == "create" || operation == "rename") {
            const auto desired = operation == "create" ? name : value;
            if (!validName(desired)) { *result = failure("name"); return; }
            for (int i = 0; i < palettes.size(); ++i) {
                if (i != index && palettes[i].toObject()["name"].toString().toCaseFolded() == desired.toCaseFolded()) { *result = failure("name"); return; }
            }
            if (operation == "create") {
                if (index >= 0) { *result = failure("name"); return; }
                if (palettes.size() >= PaletteLimit) { *result = failure("limit"); return; }
                palettes.append(QJsonObject{{"name", desired}, {"colors", QJsonArray()}});
            } else {
                if (index < 0) { *result = failure("missing"); return; }
                auto p = palettes[index].toObject(); p["name"] = desired; palettes[index] = p;
            }
        } else {
            if (index < 0) { *result = failure("missing"); return; }
            if (operation == "delete") palettes.removeAt(index);
            else {
                auto p = palettes[index].toObject(); auto colors = p["colors"].toArray();
                if (operation == "add" && !colors.contains(value)) {
                    if (colors.size() >= ColorsLimit) { *result = failure("limit"); return; }
                    colors.append(value);
                } else if (operation == "remove") {
                    for (int i = colors.size()-1; i >= 0; --i) if (colors[i].toString() == value) colors.removeAt(i);
                }
                p["colors"] = colors; palettes[index] = p;
            }
        }
        state["history"] = history; state["palettes"] = palettes;
        QSaveFile file(path); file.setDirectWriteFallback(false);
        const auto bytes = QJsonDocument(state).toJson();
        if (bytes.size() > FileLimit) { *result = failure("save-failed"); return; }
        if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size() || !file.commit()) { *result = failure("save-failed"); return; }
        *result = {{"state", state}};
    });
    connect(m_thread, &QThread::finished, this, [this, result, operation] {
        m_thread->deleteLater(); m_thread = nullptr;
        if (result->contains("error")) m_status = (*result)["error"].toString();
        else { m_state = (*result)["state"].toObject(); m_status = operation == "load" ? "" : "saved"; }
        emit changed();
    });
    m_thread->start(); emit changed();
}
void ColorTools::pick() { if (!busy()) provider(true); }
void ColorTools::copy(const QString &format) {
    if (!busy() && formats().contains(format)) provider(false, formats()[format].toString());
}
void ColorTools::cancel() {
    if (!m_process) return;
    m_status = "cancelled"; m_process->kill(); emit changed();
}
void ColorTools::provider(bool pick, const QString &text) {
    m_output.clear(); m_picking = pick; m_status = pick ? "picking" : "copying";
    auto *process = new QProcess(this); m_process = process;
    connect(process, &QProcess::readyReadStandardOutput, this, [this, process] {
        m_output += process->readAllStandardOutput();
        if (m_output.size() > 128) { m_output.clear(); m_status = "picker-failed"; process->kill(); }
    });
    connect(process, &QProcess::readyReadStandardError, process, [process] { process->readAllStandardError(); });
    auto finish = [this, process, pick](int code, QProcess::ExitStatus exitStatus) {
        if (m_process != process) return;
        m_timer.stop(); m_process = nullptr; process->deleteLater();
        const QString selected = normalize(QString::fromLatin1(m_output)); m_output.clear();
        if (m_status != "picking" && m_status != "copying") { emit changed(); return; }
        if (pick && exitStatus == QProcess::NormalExit && code == 2) { m_status = "cancelled"; emit changed(); return; }
        if (exitStatus != QProcess::NormalExit || code != 0 || (pick && selected.isEmpty())) {
            m_status = pick ? "picker-failed" : "copy-failed"; emit changed(); return;
        }
        if (pick) remember(selected);
        else { m_status = "copied"; emit changed(); }
    };
    connect(process, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError error) { if (error == QProcess::FailedToStart) finish(-1, QProcess::CrashExit); });
    connect(process, qOverload<int,QProcess::ExitStatus>(&QProcess::finished), this, finish);
    if (pick) { process->setStandardInputFile(QProcess::nullDevice()); process->setProgram(m_picker); process->setArguments({"--format=hex", "--no-fancy"}); }
    else {
        connect(process, &QProcess::started, process, [process,text] { process->write(text.toUtf8()); process->closeWriteChannel(); });
        process->setProgram(m_copy); process->setArguments({"--type", "text/plain;charset=utf-8"});
    }
    m_timer.start(pick ? 120000 : 10000); emit changed();
    // Let the compositor hide our window before Hyprpicker captures the screen.
    QTimer::singleShot(pick ? 150 : 0, process, [this, process, finish] {
        if (m_status == "cancelled") finish(-1, QProcess::CrashExit);
        else process->start();
    });
}
