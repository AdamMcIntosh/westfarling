#include "clipboardtools.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonParseError>
#include <QTextDocument>
#include <QStringDecoder>
#include <memory>

namespace {
// Conversion never resolves images, stylesheets, or local file references.
class InertDocument : public QTextDocument {
protected:
    QVariant loadResource(int, const QUrl &) override { return {}; }
};
QString jsonLayout(const QByteArray &input, bool compact) {
    // Validate separately, then format the original tokens. This preserves large
    // numbers, duplicate keys, escape sequences, and object order verbatim.
    QString out;
    bool quoted = false, escaped = false;
    int depth = 0;
    auto newline = [&] { if (!compact) out += '\n' + QString(depth * 2, ' '); };
    for (qsizetype i = 0; i < input.size(); ++i) {
        if (out.size() > ClipboardTools::OutputLimit) return QString(ClipboardTools::OutputLimit + 1, 'x');
        const char c = input[i];
        if (quoted) {
            out += QChar::fromLatin1(c);
            if (escaped) escaped = false;
            else if (c == '\\') escaped = true;
            else if (c == '"') quoted = false;
        } else if (c == '"') { quoted = true; out += '"'; }
        else if (c == ' ' || c == '\n' || c == '\r' || c == '\t') continue;
        else if (c == '{' || c == '[') { out += QChar(c); ++depth; newline(); }
        else if (c == '}' || c == ']') { --depth; newline(); out += QChar(c); }
        else if (c == ',') { out += ','; newline(); }
        else if (c == ':') { out += compact ? ":" : ": "; }
        else out += QChar::fromLatin1(c);
    }
    return QString::fromUtf8(out.toLatin1());
}
}

QString ClipboardTools::conversionError(const QString &code) {
    if (code == "input-limit") return tr("Input exceeds 256 KiB.");
    if (code == "json") return tr("Enter one valid JSON value.");
    if (code == "output-limit") return tr("Result exceeds 1 MiB. Use a smaller input.");
    return tr("Unknown conversion.");
}
QJsonObject ClipboardTools::transform(const QString &source, const QString &mode) {
    auto failure = [](const QString &code) { return QJsonObject{{"valid", false}, {"error", conversionError(code)}, {"code", code}, {"result", ""}}; };
    const auto bytes = source.toUtf8();
    if (bytes.size() > InputLimit) return failure("input-limit");
    QString result;
    if (mode == "plain-text") result = source;
    else if (mode == "json-format" || mode == "json-compact") {
        QJsonParseError error;
        const auto parsed = QJsonDocument::fromJson("[" + bytes + "]", &error);
        if (error.error != QJsonParseError::NoError || parsed.array().size() != 1)
            return failure("json");
        result = jsonLayout(bytes, mode == "json-compact");
    } else if (mode == "json-string") {
        auto encoded = QJsonDocument(QJsonArray{source}).toJson(QJsonDocument::Compact);
        result = QString::fromUtf8(encoded.mid(1, encoded.size() - 2));
    } else if (mode == "html-text" || mode == "html-markdown" || mode == "markdown-html" || mode == "markdown-text") {
        InertDocument document;
        if (mode.startsWith("html-")) document.setHtml(source);
        else document.setMarkdown(source, QTextDocument::MarkdownDialectGitHub);
        if (mode.endsWith("-text")) result = document.toPlainText();
        else if (mode == "html-markdown") result = document.toMarkdown(QTextDocument::MarkdownDialectGitHub);
        else result = document.toHtml();
    } else return failure("mode");
    if (result.toUtf8().size() > OutputLimit) return failure("output-limit");
    return {{"valid", true}, {"error", ""}, {"result", result}};
}

ClipboardTools::ClipboardTools(QObject *parent, const QString &paste, const QString &copy)
    : QObject(parent), m_paste(paste), m_copy(copy) {
    m_timer.setSingleShot(true);
    m_timer.setInterval(10000);
    connect(&m_timer, &QTimer::timeout, this, [this] {
        m_status = "timeout";
        if (m_process) m_process->kill();
    });
}
ClipboardTools::~ClipboardTools() {
    if (m_thread) { m_thread->disconnect(this); m_thread->quit(); m_thread->wait(); delete m_thread; }
    if (m_process) { m_process->kill(); m_process->waitForFinished(1000); }
}
QString ClipboardTools::message() const {
    if (m_status == "reading") return tr("Reading clipboard…");
    if (m_status == "converting") return tr("Converting…");
    if (m_status == "copying") return tr("Copying…");
    if (m_status == "copied") return tr("Result copied. Paste it into your destination app.");
    if (m_status == "read") return tr("Clipboard loaded. Choose a conversion and preview it.");
    if (m_status == "ready") return tr("Preview ready. Copy result when you are satisfied.");
    if (m_status == "timeout") return tr("Clipboard request timed out. Try again with the source app open.");
    if (m_status == "limit") return tr("Input exceeds 256 KiB.");
    if (m_status == "encoding") return tr("Clipboard text is not valid UTF-8.");
    if (m_status == "failed") return tr("Clipboard unavailable. Check wl-clipboard and that the source offers the selected text format.");
    if (m_status == "cancelled") return tr("Cancelled.");
    if (m_status == "error") return conversionError(m_detail);
    return {};
}
void ClipboardTools::invalidate() {
    ++m_revision; m_result.clear(); m_ready = false; m_copied = false; m_status.clear(); m_detail.clear();
}
void ClipboardTools::setSource(const QString &source) {
    if (busy() || source == m_source) return;
    m_source = source; invalidate(); emit changed();
}
void ClipboardTools::editSource(QQuickTextDocument *document) {
    if (!document || !document->textDocument()) return;
    // TextArea.text normalizes non-breaking spaces. Read the document's raw
    // text so editing or loading a preview never silently rewrites them.
    setSource(document->textDocument()->toRawText().replace(QChar::ParagraphSeparator, '\n'));
}
void ClipboardTools::setMode(const QString &mode) {
    if (busy() || mode == m_mode) return;
    m_mode = mode; invalidate(); emit changed();
}
void ClipboardTools::clear() {
    if (busy()) return;
    m_source.clear(); invalidate(); emit changed();
}
void ClipboardTools::cancel() {
    if (!busy()) return;
    ++m_revision; m_status = "cancelled";
    if (m_process) m_process->kill();
    emit changed();
}
void ClipboardTools::preview() {
    if (busy()) return;
    invalidate(); m_status = "converting";
    const auto revision = m_revision;
    auto result = std::make_shared<QJsonObject>();
    m_thread = QThread::create([source = m_source, mode = m_mode, result] { *result = transform(source, mode); });
    connect(m_thread, &QThread::finished, this, [this, result, revision] {
        m_thread->deleteLater(); m_thread = nullptr;
        if (revision == m_revision) {
            m_ready = (*result)["valid"].toBool(); m_result = (*result)["result"].toString();
            m_detail = (*result)["code"].toString(); m_status = m_ready ? "ready" : "error";
        }
        emit changed();
    });
    m_thread->start(); emit changed();
}
void ClipboardTools::readClipboard() { if (!busy()) startProcess(false); }
void ClipboardTools::copyResult() { if (ready()) startProcess(true); }
void ClipboardTools::startProcess(bool copy) {
    m_bytes.clear(); m_copied = false; m_status = copy ? "copying" : "reading";
    // A failed read keeps the draft and its preview intact.
    auto *process = new QProcess(this); m_process = process;
    process->setProcessChannelMode(QProcess::SeparateChannels);
    connect(process, &QProcess::readyReadStandardOutput, this, [this, process] {
        m_bytes += process->readAllStandardOutput();
        if (m_bytes.size() > InputLimit) { m_bytes.clear(); m_status = "limit"; process->kill(); }
    });
    // Do not expose provider stderr: it may contain clipboard content.
    connect(process, &QProcess::readyReadStandardError, process, [process] { process->readAllStandardError(); });
    auto finish = [this, process, copy](bool success) {
        if (m_process != process) return;
        m_timer.stop(); m_process = nullptr;
        if (m_status == "reading" || m_status == "copying") {
            if (!success) m_status = "failed";
            else if (copy) { m_copied = true; m_status = "copied"; }
            else {
                QStringDecoder decoder(QStringDecoder::Utf8, QStringConverter::Flag::Stateless);
                const QString text = decoder.decode(m_bytes);
                if (decoder.hasError()) m_status = "encoding";
                else { m_source = text; invalidate(); m_status = "read"; }
            }
        }
        m_bytes.clear(); process->deleteLater(); emit changed();
    };
    connect(process, &QProcess::errorOccurred, this, [finish](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) finish(false);
    });
    connect(process, qOverload<int, QProcess::ExitStatus>(&QProcess::finished), this,
        [finish](int code, QProcess::ExitStatus status) { finish(code == 0 && status == QProcess::NormalExit); });
    if (copy) {
        connect(process, &QProcess::started, this, [this, process] { process->write(m_result.toUtf8()); process->closeWriteChannel(); });
        process->start(m_copy, {"--type", "text/plain;charset=utf-8"});
    } else {
        process->start(m_paste, {"--no-newline", "--type", m_mode.startsWith("html-") ? "text/html" : "text"});
    }
    m_timer.start(); emit changed();
}
