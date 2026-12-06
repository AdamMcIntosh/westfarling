#include "filetemplates.h"
#include <QCoreApplication>
#include <QDate>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSet>
#include <QStandardPaths>
#include <QUuid>
#include <memory>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <dirent.h>

namespace {
struct Fd {
    int value;
    explicit Fd(int value = -1) : value(value) {}
    ~Fd() { if (value >= 0) ::close(value); }
    Fd(const Fd &) = delete;
    Fd &operator=(const Fd &) = delete;
};
bool component(const QString &name) {
    if (name.isEmpty() || name == "." || name == ".." || name.toUtf8().size() > 255) return false;
    for (const auto ch : name)
        if (ch == '/' || ch == '\\' || ch.category() == QChar::Other_Control) return false;
    return true;
}
bool relativePath(const QString &path) {
    for (const auto &part : path.split('/')) if (!component(part)) return false;
    return true;
}
QString substitute(const QString &text, const QString &name, const QString &date, bool &valid) {
    static const QRegularExpression tokens("\\{\\{([^{}]*)\\}\\}");
    QString result;
    qsizetype offset = 0;
    for (auto it = tokens.globalMatch(text); it.hasNext();) {
        const auto match = it.next();
        result += text.mid(offset, match.capturedStart() - offset);
        if (match.captured(1) == "name") result += name;
        else if (match.captured(1) == "date") result += date;
        else valid = false;
        offset = match.capturedEnd();
    }
    return result + text.mid(offset);
}
// All traversal is relative to our private staging directory; no symbolic links.
int parentFd(int root, const QString &path) {
    int fd = ::dup(root);
    const auto parts = path.split('/');
    for (int i = 0; i + 1 < parts.size() && fd >= 0; ++i) {
        const auto name = parts[i].toUtf8();
        if (::mkdirat(fd, name.constData(), 0700) != 0 && errno != EEXIST) { ::close(fd); return -1; }
        const int next = ::openat(fd, name.constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        ::close(fd); fd = next;
    }
    return fd;
}
void removeContents(int root) {
    DIR *dir = ::fdopendir(::dup(root));
    if (!dir) return;
    while (auto *entry = ::readdir(dir)) {
        const QByteArray name(entry->d_name);
        if (name == "." || name == "..") continue;
        Fd child(::openat(root, name.constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
        if (child.value >= 0) { removeContents(child.value); ::unlinkat(root, name.constData(), AT_REMOVEDIR); }
        else ::unlinkat(root, name.constData(), 0);
    }
    ::closedir(dir);
}
}

FileTemplates::FileTemplates(QObject *parent, const QString &path) : QObject(parent),
    m_catalogPath(path.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + "/westfarthing/templates" : path) {}
FileTemplates::~FileTemplates() { m_cancel = true; if (m_thread) { m_thread->wait(); delete m_thread; } }
void FileTemplates::work(std::function<void()> task, std::function<void()> done) {
    if (busy()) return;
    m_cancel = false;
    auto locker = std::make_shared<QEventLoopLocker>();
    m_thread = QThread::create([task, locker] { task(); });
    connect(m_thread, &QThread::finished, this, [this, done, locker] { auto *thread = m_thread; m_thread = nullptr; thread->deleteLater(); done(); emit changed(); });
    m_thread->start(); emit changed();
}
void FileTemplates::invalidate() { if (!busy()) { m_valid = false; m_rows.clear(); m_message.clear(); emit changed(); } }
void FileTemplates::reportError(const QString &error) { m_message = error; emit changed(); }
void FileTemplates::openCatalog() {
    if (!QDir().mkpath(m_catalogPath) || !QDesktopServices::openUrl(QUrl::fromLocalFile(m_catalogPath)))
        reportError(tr("Could not open the template folder."));
}
void FileTemplates::retranslateCatalog() {
    const QStringList names{tr("Text document"), tr("Markdown document"), tr("Empty folder"), tr("Project folder")};
    for (int i = 0; i < names.size() && i < m_catalog.size(); ++i) {
        auto entry = m_catalog[i].toMap(); entry["name"] = names[i]; m_catalog[i] = entry;
    }
    emit catalogChanged();
}
void FileTemplates::reload() {
    if (busy()) return;
    invalidate();
    auto result = std::make_shared<QVariantList>();
    auto errors = std::make_shared<QStringList>();
    const QString path = m_catalogPath;
    work([result, errors, path] {
        auto add = [&](const QString &name, const QJsonObject &definition) {
            result->append(QVariantMap{{"name", name}, {"definition", definition.toVariantMap()}});
        };
        add(tr("Text document"), QJsonObject{{"kind", "file"}, {"content", "{{name}}\n{{date}}\n"}});
        add(tr("Markdown document"), QJsonObject{{"kind", "file"}, {"content", "# {{name}}\n\n{{date}}\n\n"}});
        add(tr("Empty folder"), QJsonObject{{"kind", "folder"}, {"entries", QJsonArray{}}});
        add(tr("Project folder"), QJsonObject{{"kind", "folder"}, {"entries", QJsonArray{
            QJsonObject{{"path", "README.md"}, {"kind", "file"}, {"content", "# {{name}}\n\nCreated {{date}}.\n"}},
            QJsonObject{{"path", "docs"}, {"kind", "folder"}}, QJsonObject{{"path", "src"}, {"kind", "folder"}}}}});
        const auto files = QDir(path).entryInfoList({"*.json"}, QDir::Files | QDir::NoSymLinks, QDir::Name);
        if (files.size() > 64) errors->append(tr("Only the first 64 custom templates are loaded."));
        for (const auto &info : files.mid(0, 64)) {
            Fd fd(::open(QFile::encodeName(info.filePath()).constData(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
            struct stat st{};
            QFile file;
            if (fd.value < 0 || ::fstat(fd.value, &st) || !S_ISREG(st.st_mode) || st.st_size > 1024 * 1024 || !file.open(fd.value, QIODevice::ReadOnly)) {
                errors->append(tr("Cannot read template: %1").arg(info.fileName())); continue;
            }
            const auto doc = QJsonDocument::fromJson(file.read(1024 * 1024 + 1));
            const auto object = doc.object();
            if (!doc.isObject() || object["name"].toString().trimmed().isEmpty() || !object["template"].isObject()) {
                errors->append(tr("Invalid template: %1").arg(info.fileName())); continue;
            }
            add(object["name"].toString(), object["template"].toObject());
        }
    }, [this, result, errors] { m_catalog = *result; emit catalogChanged(); m_message = errors->join('\n'); });
}

FileTemplates::Plan FileTemplates::plan(const QJsonObject &definition, const QUrl &url, const QString &name, const QString &date, QString &error) {
    Plan plan;
    error.clear();
    if (!url.isLocalFile() || !QFileInfo(url.toLocalFile()).isDir()) { error = tr("Choose an existing local destination folder."); return plan; }
    if (!component(name) || name.trimmed().isEmpty() || name.contains("{{") || name.contains("}}")) {
        error = tr("Enter one filename or folder name, without slashes or placeholders."); return plan;
    }
    plan.folder = QFileInfo(url.toLocalFile()).canonicalFilePath(); plan.name = name;
    struct stat st{};
    if (::stat(QFile::encodeName(plan.folder).constData(), &st)) { error = tr("Cannot read the destination folder."); return {}; }
    plan.device = st.st_dev; plan.inode = st.st_ino;
    const QFileInfo target(QDir(plan.folder).filePath(name));
    if (target.exists() || target.isSymLink()) { error = tr("The destination already exists: %1").arg(target.filePath()); return plan; }
    const auto kind = definition["kind"].toString();
    if ((kind != "file" && kind != "folder") || (kind == "file" && !definition["content"].isString()) ||
        (kind == "folder" && !definition["entries"].isArray())) { error = tr("Invalid template structure."); return plan; }
    QJsonArray entries;
    if (kind == "file") entries.append(QJsonObject{{"path", name}, {"kind", "file"}, {"content", definition["content"]}});
    else {
        entries.append(QJsonObject{{"path", name}, {"kind", "folder"}});
        for (const auto &entry : definition["entries"].toArray()) {
            if (!entry.isObject() || !entry.toObject()["path"].isString()) { error = tr("Invalid template structure."); return plan; }
            auto object = entry.toObject(); object["path"] = name + "/" + object["path"].toString(); entries.append(object);
        }
    }
    if (entries.size() > 256) { error = tr("A template can contain at most 256 entries."); return plan; }
    QSet<QString> paths, files;
    qsizetype bytes = 0;
    for (const auto &value : entries) {
        const auto object = value.toObject();
        bool valid = true;
        const auto path = substitute(object["path"].toString(), name, date, valid);
        const auto type = object["kind"].toString();
        if (!valid || !relativePath(path) || path.toUtf8().size() > 4096 || path.count('/') > 32 || paths.contains(path) ||
            (type != "file" && type != "folder") || (type == "file" && !object["content"].isString())) {
            error = tr("Invalid or duplicate template path: %1").arg(path); return plan;
        }
        const auto content = substitute(object["content"].toString(), name, date, valid).toUtf8();
        if (!valid) { error = tr("Only {{name}} and {{date}} placeholders are supported."); return plan; }
        bytes += content.size();
        if (bytes > 4 * 1024 * 1024) { error = tr("Template output exceeds the 4 MiB limit."); return plan; }
        paths.insert(path); if (type == "file") files.insert(path);
        plan.entries.append({path, type == "folder", content});
    }
    for (const auto &entry : plan.entries) {
        QString parent = entry.path;
        while (parent.contains('/')) {
            parent = parent.left(parent.lastIndexOf('/'));
            if (files.contains(parent)) { error = tr("A file cannot contain another entry: %1").arg(parent); return plan; }
        }
    }
    return plan;
}

bool FileTemplates::execute(const Plan &plan, const std::atomic_bool &cancel, QString &error) {
    error.clear();
    if (plan.entries.isEmpty() || !component(plan.name)) { error = tr("Preview the template before creating it."); return false; }
    Fd parent(::open(QFile::encodeName(plan.folder).constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
    struct stat st{};
    auto sameFolder = [&] {
        struct stat current{};
        return parent.value >= 0 && ::fstat(parent.value, &st) == 0 && quint64(st.st_dev) == plan.device && quint64(st.st_ino) == plan.inode &&
            ::stat(QFile::encodeName(plan.folder).constData(), &current) == 0 && current.st_dev == st.st_dev && current.st_ino == st.st_ino;
    };
    if (!sameFolder()) { error = tr("The destination folder changed. Preview again."); return false; }
    const QByteArray stageName = ".westfarthing-template-" + QUuid::createUuid().toByteArray(QUuid::WithoutBraces);
    if (::mkdirat(parent.value, stageName.constData(), 0700)) { error = tr("Cannot create files in the destination folder."); return false; }
    Fd stage(::openat(parent.value, stageName.constData(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC));
    bool ok = stage.value >= 0;
    for (const auto &entry : plan.entries) {
        if (!ok || cancel) { ok = false; break; }
        if (!relativePath(entry.path) || !(entry.path == plan.name || entry.path.startsWith(plan.name + "/"))) { ok = false; break; }
        Fd folder(parentFd(stage.value, entry.path));
        const auto leaf = entry.path.section('/', -1).toUtf8();
        if (folder.value < 0) { ok = false; break; }
        if (entry.directory) {
            if (::mkdirat(folder.value, leaf.constData(), 0700) != 0 && errno != EEXIST) ok = false;
        } else {
            Fd file(::openat(folder.value, leaf.constData(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600));
            if (file.value < 0) { ok = false; break; }
            qsizetype offset = 0;
            while (offset < entry.content.size() && !cancel) {
                const auto count = ::write(file.value, entry.content.constData() + offset, entry.content.size() - offset);
                if (count < 0 && errno == EINTR) continue;
                if (count <= 0) { ok = false; break; }
                offset += count;
            }
            if (::fsync(file.value) != 0) ok = false;
        }
    }
    if (cancel) { error = tr("Creation cancelled. No output was published."); ok = false; }
    if (ok && !sameFolder()) { error = tr("The destination folder changed. Preview again."); ok = false; }
    if (ok) {
        const auto name = plan.name.toUtf8();
        // Linux atomic publication: one root, never replace even a dangling symlink.
        ok = ::syscall(SYS_renameat2, stage.value, name.constData(), parent.value, name.constData(), RENAME_NOREPLACE) == 0;
        if (!ok) error = tr("Could not publish the output. It may already exist; preview again.");
    }
    if (stage.value >= 0) removeContents(stage.value);
    ::unlinkat(parent.value, stageName.constData(), AT_REMOVEDIR);
    if (!ok && error.isEmpty()) error = tr("Could not create the template. No output was published.");
    return ok;
}

void FileTemplates::preview(int index, const QUrl &folder, const QString &name) {
    if (busy()) return;
    invalidate();
    if (index < 0 || index >= m_catalog.size()) { reportError(tr("Select a template first.")); return; }
    const auto definition = QJsonObject::fromVariantMap(m_catalog[index].toMap()["definition"].toMap());
    auto result = std::make_shared<Plan>(); auto error = std::make_shared<QString>();
    const auto date = QDate::currentDate().toString(Qt::ISODate);
    work([=] { *result = plan(definition, folder, name, date, *error); }, [this, result, error] {
        m_plan = *result; m_valid = error->isEmpty() && !m_cancel;
        m_message = *error;
        if (m_cancel) m_message = tr("Preview cancelled.");
        if (m_valid) for (const auto &entry : m_plan.entries)
            m_rows.append(QVariantMap{{"path", entry.path}, {"directory", entry.directory}, {"content", QString::fromUtf8(entry.content)}});
    });
}
void FileTemplates::create() {
    if (!canCreate()) return;
    m_valid = false;
    auto error = std::make_shared<QString>(); auto success = std::make_shared<bool>(false);
    const auto snapshot = m_plan;
    work([this, snapshot, error, success] { *success = execute(snapshot, m_cancel, *error); }, [this, error, success] {
        m_message = *success ? tr("Created: %1").arg(QDir(m_plan.folder).filePath(m_plan.name)) : *error;
    });
}
