#include "hostseditor.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTextDocument>
#include <QTimer>
#include <QUuid>

HostsEditor::HostsEditor(QString target, QString store, QObject *parent) : QObject(parent), m_target(std::move(target)), m_store(std::move(store)) {
    if (m_store.isEmpty()) m_store = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/westfarthing/badger";
}
bool HostsEditor::dirty() const { return m_loaded && draftBytes() != m_original; }
QByteArray HostsEditor::draftBytes() const { QString text = m_text; if (m_crlf) text.replace("\n", "\r\n"); return text.toUtf8(); }
QByteArray HostsEditor::record(const QString &file) const {
    const auto path = m_store + '/' + file;
    if (!QFileInfo(path).isFile() || QFileInfo(path).isSymLink()) return {};
    QFile f(path); if (!f.open(QIODevice::ReadOnly) || f.size() > 3 * HostsFile::limit) return {};
    return f.read(3 * HostsFile::limit + 1);
}
bool HostsEditor::writeRecord(const QString &file, const QByteArray &bytes) {
    if (!QDir().mkpath(m_store)) return false;
    QSaveFile f(m_store + '/' + file); f.setDirectWriteFallback(false);
    return f.open(QIODevice::WriteOnly) && f.setPermissions(QFile::ReadOwner | QFile::WriteOwner)
        && f.write(bytes) == bytes.size() && f.commit();
}
bool HostsEditor::canRestore() const { return !record("undo.json").isEmpty(); }
void HostsEditor::error(const QString &message) { m_message = message; emit changed(); }
void HostsEditor::recover() {
    QLockFile lock(m_store + "/.lock");
    if (!m_saveLock && !lock.tryLock(0)) return;
    const auto pending = record("pending.json"); if (pending.isEmpty()) return;
    const auto json = QJsonDocument::fromJson(pending).object();
    if (json["target"].toString() != m_target) return;
    QString error; const auto bytes = HostsFile::read(m_target, &error); if (!error.isEmpty()) return;
    if (HostsFile::digest(bytes) == json["after"].toString().toLatin1() && writeRecord("undo.json", pending)) QFile::remove(m_store + "/pending.json");
    else if (HostsFile::digest(bytes) == json["beforeHash"].toString().toLatin1()) QFile::remove(m_store + "/pending.json");
}
void HostsEditor::reload() {
    if (busy()) return;
    QString error; const auto bytes = HostsFile::read(m_target, &error);
    if (!error.isEmpty()) { this->error(error); return; }
    // Refuse lossy text decoding and mixed newlines rather than silently fixing
    // comments and formatting that the user did not edit.
    const auto decoded = QString::fromUtf8(bytes);
    if (decoded.toUtf8() != bytes || decoded.contains(QChar::Null)) { this->error(tr("Cannot edit hosts content that is not valid UTF-8 text.")); return; }
    auto normalized = decoded; normalized.replace("\r\n", "\n");
    if (normalized.contains('\r') || (bytes.contains("\r\n") && QByteArray(bytes).replace("\r\n", "").contains('\n'))) {
        this->error(tr("Mixed or unsupported line endings require an external editor.")); return;
    }
    m_crlf = bytes.contains("\r\n"); m_original = bytes; m_text = normalized; m_loaded = true;
    m_review.clear(); m_prepared = false; m_message.clear(); recover(); emit textChanged(); emit changed();
}
void HostsEditor::setText(const QString &text) {
    if (busy() || text == m_text) return;
    m_text = text; m_review.clear(); m_prepared = false; m_message.clear(); emit changed();
}
void HostsEditor::updateDocument(QQuickTextDocument *document) {
    if (!document || !document->textDocument()) return;
    auto text = document->textDocument()->toRawText(); text.replace(QChar::ParagraphSeparator, '\n'); setText(text);
}
QString HostsEditor::check(const QString &path) {
    QString error; const auto bytes = HostsFile::read(path, &error); return error.isEmpty() ? HostsFile::validate(bytes).error : error;
}
bool HostsEditor::preview(bool restore) {
    if (busy()) return false;
    m_prepared = false; m_review.clear();
    if (!m_loaded) { error(tr("Load the hosts file before reviewing changes.")); return false; }
    QString problem; const auto current = HostsFile::read(m_target, &problem);
    if (!problem.isEmpty()) { error(problem); return false; }
    if (current != m_original) { error(tr("The hosts file changed. Reload it and review again.")); return false; }
    m_after = draftBytes();
    if (restore) {
        const auto undo = QJsonDocument::fromJson(record("undo.json")).object();
        if (undo["target"].toString() != m_target || undo["after"].toString().toLatin1() != HostsFile::digest(current)) {
            error(tr("The restore point does not match the current hosts file.")); return false;
        }
        m_after = QByteArray::fromBase64(undo["before"].toString().toLatin1());
        if (HostsFile::digest(m_after) != undo["beforeHash"].toString().toLatin1()) { error(tr("The restore point is invalid.")); return false; }
    }
    const auto result = HostsFile::validate(m_after);
    if (!result.error.isEmpty()) { error(result.error); return false; }
    if (m_after == current) { error(tr("There are no changes to save.")); return false; }
    m_expected = HostsFile::digest(current);
    m_review = result.warnings.join('\n');
    if (!m_review.isEmpty()) m_review += "\n\n";
    m_review += HostsFile::diff(current, m_after);
    m_prepared = true; m_message.clear(); emit changed(); return true;
}
void HostsEditor::finish(bool success, const QString &message) {
    if (!m_process) return;
    auto *process = m_process; m_process = nullptr; process->deleteLater();
    recover();
    QString finalMessage = message;
    if (!success) {
        QString readError; const auto current = HostsFile::read(m_target, &readError);
        if (readError.isEmpty() && HostsFile::digest(current) == HostsFile::digest(m_after)) {
            success = true; finalMessage = tr("The reviewed content is on disk. Reloaded after an interrupted save.");
        }
        // The child has exited, so an unmatched pending record cannot still be
        // applied by it. Archive it rather than blocking all future saves.
        const auto pending = record("pending.json");
        if (!pending.isEmpty() && writeRecord("unmatched-" + QUuid::createUuid().toString(QUuid::Id128) + ".json", pending))
            QFile::remove(m_store + "/pending.json");
    }
    if (success) reload();
    m_message = finalMessage; m_locker.reset(); m_saveLock.reset(); emit changed();
}
void HostsEditor::apply() {
    if (busy() || !m_prepared) { error(tr("Review the hosts changes before saving.")); return; }
    m_prepared = false;
    if (!QDir().mkpath(m_store)) { error(tr("Cannot save the restore record. Hosts were not changed.")); return; }
    m_saveLock = std::make_unique<QLockFile>(m_store + "/.lock");
    if (!m_saveLock->tryLock(0)) { m_saveLock.reset(); error(tr("Another hosts save is in progress.")); return; }
    // Preserve the prior restore point until the privileged operation succeeds.
    // A pending record survives crashes and is reconciled against file hashes.
    recover();
    if (!record("pending.json").isEmpty()) { m_saveLock.reset(); error(tr("An interrupted save has an unresolved restore record. Reload and inspect the hosts file.")); return; }
    const auto pending = QJsonDocument(QJsonObject{{"target", m_target}, {"before", QString::fromLatin1(m_original.toBase64())},
        {"beforeHash", QString::fromLatin1(m_expected)}, {"after", QString::fromLatin1(HostsFile::digest(m_after))}}).toJson();
    if (!writeRecord("pending.json", pending)) { m_saveLock.reset(); error(tr("Cannot save the restore record. Hosts were not changed.")); return; }
    const auto helper = QDir(QCoreApplication::applicationDirPath()).absoluteFilePath("../libexec/westfarthing-hosts-save");
    QStringList command = m_testCommand;
    if (command.isEmpty()) {
        if (!QFileInfo(helper).isExecutable() || !QFileInfo("/usr/bin/pkexec").isExecutable()) {
            recover(); m_saveLock.reset(); error(tr("Install the Badger save helper and polkit before saving.")); return;
        }
        // The shell displays why authentication is requested. This best-effort
        // notification does not handle authorization; pkexec always does.
        QProcess::startDetached("omarchy-shell", {"-q", "omarchy.polkit", "expect", helper + " --apply", tr("Badger needs permission to save the reviewed /etc/hosts changes")});
        command = {"/usr/bin/pkexec", helper, "--apply"};
    }
    m_process = new QProcess(this); m_locker = std::make_unique<QEventLoopLocker>();
    auto *process = m_process;
    const auto request = QJsonDocument(QJsonObject{{"expected", QString::fromLatin1(m_expected)}, {"content", QString::fromUtf8(m_after)}}).toJson(QJsonDocument::Compact);
    connect(process, &QProcess::started, this, [process, request] { process->write(request); process->closeWriteChannel(); });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart && m_process == process) finish(false, tr("Could not start hosts authentication: %1").arg(process->errorString()));
    });
    connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this, [this, process](int code, QProcess::ExitStatus status) {
        if (m_process != process) return;
        const auto reply = QJsonDocument::fromJson(process->readAllStandardOutput()).object();
        const bool ok = code == 0 && status == QProcess::NormalExit && reply["ok"].toBool();
        finish(ok, ok ? tr("Hosts saved. Backup: %1").arg(reply["backup"].toString())
                      : reply["error"].toString().isEmpty() ? tr("Hosts save was cancelled or failed. Your draft is retained.") : reply["error"].toString());
    });
    QTimer::singleShot(120000, process, [this, process] { if (m_process == process) process->kill(); });
    process->start(command.takeFirst(), command); emit changed();
}
void HostsEditor::cancel() { if (m_process) m_process->terminate(); }
