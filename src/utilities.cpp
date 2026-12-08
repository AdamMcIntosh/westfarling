#include "utilities.h"
#include <QCoreApplication>
#include <QJsonObject>
#include <QStandardPaths>
#include <signal.h>
#include <unistd.h>

Utilities::Utilities(QObject *parent) : Utilities({
    {"color-picker", "Chameleon — Color Picker", "westfarthing", {"--colors"}, {}},
    {"text-extractor", "Raven — Text Extractor", "omarchy", {"capture", "text"},
        {"omarchy-capture-text", "hyprpicker", "slurp", "grim", "tesseract", "wl-copy"}},
    {"shortcut-guide", "Meerkat — Shortcut Guide", "omarchy", {"menu", "keybindings"},
        {"omarchy-menu-keybindings", "omarchy-shell", "hyprctl", "jq"}},
    {"app-launcher", "Firefly — App Launcher", "omarchy-shell", {"omarchy.dock", "apps"}, {"qs"}}
}, [](const QString &program) { return program == "westfarthing" ? QCoreApplication::applicationDirPath() + "/westfarthing" : QStandardPaths::findExecutable(program); }, parent) {}

Utilities::Utilities(QList<Utility> entries, Resolver resolver, QObject *parent)
    : QObject(parent), m_entries(std::move(entries)), m_resolve(std::move(resolver)) {}

Utilities::~Utilities() {
    // Capture helpers spawn children (including a frozen-screen overlay). On
    // explicit Quit, release the entire group we started, not just its shell.
    const auto jobs = m_jobs.values();
    for (auto *job : jobs) {
        job->disconnect(this);
        if (job->state() == QProcess::Starting) job->waitForStarted(500);
        const auto pid = job->processId();
        if (pid > 0) {
            ::kill(-pid, SIGTERM);
            job->waitForFinished(500);
            ::kill(-pid, SIGKILL);
        }
    }
}

QString Utilities::name(const Utility &entry) const {
    if (entry.id == "color-picker") return tr("Chameleon — Color Picker");
    if (entry.id == "text-extractor") return tr("Raven — Text Extractor");
    if (entry.id == "shortcut-guide") return tr("Meerkat — Shortcut Guide");
    if (entry.id == "app-launcher") return tr("Firefly — App Launcher");
    return entry.name;
}

QStringList Utilities::missing(const Utility &entry) const {
    QStringList result;
    QStringList required = entry.dependencies;
    required.prepend(entry.program);
    required.removeDuplicates();
    for (const auto &program : required)
        if (m_resolve(program).isEmpty()) result.append(program);
    return result;
}

QJsonArray Utilities::catalog() const {
    QJsonArray result;
    for (const auto &entry : m_entries) {
        const auto absent = missing(entry);
        result.append(QJsonObject{{"id", entry.id}, {"name", name(entry)},
            {"provider", entry.program}, {"arguments", QJsonArray::fromStringList(entry.arguments)},
            {"available", absent.isEmpty()}, {"missing", QJsonArray::fromStringList(absent)},
            {"running", running(entry.id)}});
    }
    return result;
}

void Utilities::launch(const QString &id) {
    if (running(id)) return;
    for (const auto &entry : m_entries) {
        if (entry.id != id) continue;
        const auto absent = missing(entry);
        if (!absent.isEmpty()) {
            emit failed(tr("%1 is unavailable. Missing: %2").arg(name(entry), absent.join(", ")));
            return;
        }
        auto *process = new QProcess(this);
        process->setChildProcessModifier([] { ::setsid(); });
        // slurp accepts rectangle candidates on stdin and waits for EOF before
        // showing its selector. These interactive providers take no piped input.
        process->setStandardInputFile(QProcess::nullDevice());
        // Provider output can contain selected text or colors. Never retain it
        // in logs or a notification. Failures are reported by name and code.
        process->setStandardOutputFile(QProcess::nullDevice());
        process->setStandardErrorFile(QProcess::nullDevice());
        m_jobs.insert(id, process);
        auto finish = [this, entry, process](const QString &error) {
            if (m_jobs.value(entry.id) != process) return;
            m_jobs.remove(entry.id);
            process->deleteLater();
            emit changed();
            if (!error.isEmpty()) emit failed(error);
        };
        connect(process, &QProcess::errorOccurred, this, [this, entry, process, finish](QProcess::ProcessError error) {
            if (error == QProcess::FailedToStart)
                finish(tr("Could not start %1: %2").arg(name(entry), process->errorString()));
        });
        connect(process, &QProcess::finished, this, [this, entry, finish](int code, QProcess::ExitStatus status) {
            finish(status == QProcess::NormalExit && entry.successCodes.contains(code) ? QString()
                : tr("%1 failed (exit code %2). Check the desktop session and provider configuration.")
                    .arg(name(entry)).arg(code));
        });
        emit changed();
        process->start(m_resolve(entry.program), entry.arguments);
        return;
    }
    emit failed(tr("Unknown utility: %1").arg(id));
}
