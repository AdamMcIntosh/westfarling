#include "imageresizer.h"
#include <QBuffer>
#include <QCryptographicHash>
#include <QDir>
#include <QEventLoopLocker>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QColorSpace>
#include <QImageWriter>
#include <QJsonObject>
#include <QPainter>
#include <QSaveFile>
#include <QSet>
#include <QTemporaryDir>
#include <QtEndian>
#include <memory>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#include <sys/syscall.h>
#include <linux/fs.h>

namespace {
constexpr qint64 maxPixels = 32000000;
QString directoryId(const QString &path) {
    struct stat info{};
    if (::lstat(QFile::encodeName(path).constData(), &info) || !S_ISDIR(info.st_mode)) return {};
    return QString::number(info.st_dev) + ":" + QString::number(info.st_ino);
}
bool exists(const QString &path) {
    struct stat info{};
    return ::lstat(QFile::encodeName(path).constData(), &info) == 0 || errno != ENOENT;
}
bool validOptions(const ImageResizer::Options &o) {
    return o.width > 0 && o.height > 0 && o.width <= 16384 && o.height <= 16384
        && qint64(o.width) * o.height <= maxPixels && (o.format == "png" || o.format == "jpeg")
        && o.quality >= 1 && o.quality <= 100;
}
// Qt's PNG plugin ignores APNG animation. Detect its control chunk explicitly
// instead of silently exporting only the first frame.
bool animatedPng(QFile &file) {
    if (!file.seek(8)) return false;
    while (!file.atEnd()) {
        const auto header = file.read(8);
        if (header.size() != 8) break;
        if (header.mid(4) == "acTL") return true;
        if (header.mid(4) == "IDAT" || header.mid(4) == "IEND") break;
        const auto length = qFromBigEndian<quint32>(header.constData());
        if (!file.seek(file.pos() + qint64(length) + 4)) break;
    }
    return false;
}
QImage readImage(const QString &path, QString &digest, QString &error) {
    // A file replaced by a FIFO or symlink after preview must not block the
    // worker or redirect the read. Validate the descriptor we actually open.
    const int fd = ::open(QFile::encodeName(path).constData(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    struct stat info{};
    if (fd < 0 || ::fstat(fd, &info) != 0 || !S_ISREG(info.st_mode)) {
        if (fd >= 0) ::close(fd);
        error = ImageResizer::tr("Cannot read image: %1").arg(path); return {};
    }
    QFile file;
    if (!file.open(fd, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        ::close(fd); error = ImageResizer::tr("Cannot read image: %1").arg(path); return {};
    }
    // Bound both encoded input and decoded dimensions before allocating pixels.
    if (file.size() > 256 * 1024 * 1024) { error = ImageResizer::tr("Image exceeds the 256 MiB input limit."); return {}; }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&file) || !file.seek(0)) { error = ImageResizer::tr("Cannot read image: %1").arg(path); return {}; }
    digest = QString::fromLatin1(hash.result().toHex());
    QImageReader reader(&file);
    const QByteArray format = reader.format().toLower();
    if (format != "png" && format != "jpeg" && format != "bmp") {
        error = ImageResizer::tr("Supported inputs are static PNG, JPEG, and BMP images."); return {};
    }
    if (format == "png") {
        const bool animated = animatedPng(file);
        file.seek(0);
        if (animated) { error = ImageResizer::tr("Animated images are not supported."); return {}; }
    }
    const QSize size = reader.size();
    if (!size.isValid() || qint64(size.width()) * size.height() > maxPixels) {
        error = ImageResizer::tr("Image exceeds the 32 megapixel limit or has invalid dimensions."); return {};
    }
    reader.setAutoTransform(true);
    QImage image = reader.read();
    if (image.isNull()) error = ImageResizer::tr("Cannot decode image: %1").arg(reader.errorString());
    // A second fingerprint detects edits during decoding without relying on mtime.
    if (!file.seek(0)) { error = ImageResizer::tr("Image changed while being read."); return {}; }
    QCryptographicHash after(QCryptographicHash::Sha256);
    if (!after.addData(&file) || after.result() != hash.result()) {
        error = ImageResizer::tr("Image changed while being read."); return {};
    }
    return image;
}
QString thumbnail(const QImage &image) {
    QByteArray bytes;
    QBuffer buffer(&bytes); buffer.open(QIODevice::WriteOnly);
    image.scaled(360, 240, Qt::KeepAspectRatio, Qt::SmoothTransformation).save(&buffer, "PNG");
    return "data:image/png;base64," + QString::fromLatin1(bytes.toBase64());
}
}

ImageResizer::~ImageResizer() {
    m_cancel = true;
    if (m_thread) { m_thread->wait(); delete m_thread; }
}
void ImageResizer::invalidate() {
    if (busy()) return;
    m_valid = false; m_rows.clear(); m_plan = {}; m_message.clear(); m_progress = 0;
    emit changed();
}
void ImageResizer::reportError(const QString &message) { m_message = message; emit changed(); }
void ImageResizer::work(std::function<void()> task, std::function<void()> done) {
    m_cancel = false; m_progress = 0; m_message.clear();
    auto locker = std::make_shared<QEventLoopLocker>();
    m_thread = QThread::create([task, locker] { task(); });
    connect(m_thread, &QThread::finished, this, [this, done, locker] {
        auto *thread = m_thread; m_thread = nullptr; thread->deleteLater(); done(); emit changed();
    });
    m_thread->start(); emit changed();
}
ImageResizer::Progress ImageResizer::reporter() {
    return [this](int value) { QMetaObject::invokeMethod(this, [this, value] { m_progress = value; emit changed(); }, Qt::QueuedConnection); };
}
QImage ImageResizer::transform(const QImage &source, const Options &options) {
    if (source.isNull() || !validOptions(options)) return {};
    QImage image = source;
    if (options.fill) {
        // Crop before scaling so an extreme aspect ratio cannot allocate a huge
        // intermediate image merely to throw most of it away.
        const double desired = double(options.width) / options.height;
        if (double(image.width()) / image.height() > desired) {
            const int width = qMax(1, qRound(image.height() * desired));
            image = image.copy((image.width() - width) / 2, 0, width, image.height());
        } else {
            const int height = qMax(1, qRound(image.width() / desired));
            image = image.copy(0, (image.height() - height) / 2, image.width(), height);
        }
        image = image.scaled(options.width, options.height, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    } else image = image.scaled(options.width, options.height, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (options.format == "jpeg" && image.hasAlphaChannel()) {
        QImage opaque(image.size(), QImage::Format_RGB32);
        opaque.setColorSpace(image.colorSpace());
        opaque.fill(Qt::white);
        QPainter painter(&opaque); painter.drawImage(0, 0, image); painter.end();
        image = opaque;
    }
    return image;
}
QJsonArray ImageResizer::plan(const QList<QUrl> &files, const QUrl &folder, const Options &o, QString &error,
                            const std::atomic_bool &cancel, const Progress &progress) {
    error.clear(); QJsonArray rows;
    if (!validOptions(o)) { error = tr("Choose dimensions from 1 to 16384, at most 32 megapixels, and PNG or JPEG output."); return rows; }
    const QString directory = folder.isLocalFile() ? QFileInfo(folder.toLocalFile()).canonicalFilePath() : QString();
    const QString parentId = directoryId(directory);
    if (parentId.isEmpty()) { error = tr("Choose an existing local output folder."); return rows; }
    if (files.isEmpty() || files.size() > 500) { error = tr("Select between 1 and 500 images."); return rows; }
    QSet<QString> sources, targets;
    for (const auto &url : files) {
        if (cancel) { error = tr("Preview canceled."); return {}; }
        const QFileInfo info(url.toLocalFile());
        const QString input = info.canonicalFilePath();
        if (url.isLocalFile() && sources.contains(input)) continue;
        sources.insert(input);
        QString issue, digest;
        QImage source;
        if (!url.isLocalFile() || !info.isFile() || info.isSymLink()) issue = tr("Select local image files, not folders or symbolic links.");
        else source = readImage(input, digest, issue);
        const QImage output = source.isNull() ? QImage() : transform(source, o);
        if (issue.isEmpty() && output.isNull()) issue = tr("Could not allocate the resized image.");
        const QString name = info.completeBaseName() + "-" + QString::number(output.width()) + "x" + QString::number(output.height())
            + (o.format == "jpeg" ? ".jpg" : ".png");
        const QString destination = QDir(directory).filePath(name);
        if (issue.isEmpty() && (targets.contains(destination) || exists(destination))) issue = tr("Output already exists or is duplicated in this batch.");
        targets.insert(destination);
        if (!issue.isEmpty()) error = tr("Resolve all image errors before exporting.");
        rows.append(QJsonObject{{"input", input.isEmpty() ? url.toString() : input}, {"output", destination},
            {"sourceWidth", source.width()}, {"sourceHeight", source.height()}, {"width", output.width()}, {"height", output.height()},
            {"digest", digest}, {"parentId", parentId}, {"issue", issue}, {"thumbnail", output.isNull() ? QString() : thumbnail(output)}, {"saved", false}});
        if (progress) progress(rows.size());
    }
    return rows;
}
QJsonArray ImageResizer::execute(const QJsonArray &plan, const Options &o, QString &error,
                               const std::atomic_bool &cancel, const Progress &progress) {
    error.clear(); QJsonArray rows = plan;
    if (plan.isEmpty() || !validOptions(o)) { error = tr("Preview the images before exporting."); return rows; }
    // Reject known output conflicts for the whole batch before creating anything.
    QSet<QString> destinations;
    for (const auto &value : plan) {
        const auto row = value.toObject(); const QString output = row["output"].toString();
        if (!row["issue"].toString().isEmpty() || output.isEmpty() || exists(output) || destinations.contains(output)
            || directoryId(QFileInfo(output).absolutePath()) != row["parentId"].toString()) {
            error = tr("An output or folder changed. Preview again; nothing was overwritten."); return rows;
        }
        destinations.insert(output);
    }
    for (int i = 0; i < rows.size(); ++i) {
        if (cancel) { error = tr("Canceled. Completed output files were kept."); break; }
        auto row = rows[i].toObject();
        QString digest;
        QImage source = readImage(row["input"].toString(), digest, error);
        if (error.isEmpty() && digest != row["digest"].toString()) error = tr("A source image changed. Preview again.");
        QImage output = error.isEmpty() ? transform(source, o) : QImage();
        if (error.isEmpty() && (output.isNull() || output.width() != row["width"].toInt() || output.height() != row["height"].toInt()))
            error = tr("The output no longer matches the preview.");
        const QString path = row["output"].toString(), parent = QFileInfo(path).absolutePath();
        if (error.isEmpty() && directoryId(parent) != row["parentId"].toString()) error = tr("The output folder changed. Preview again.");
        if (!error.isEmpty()) break;
        QTemporaryDir staging(QDir(parent).filePath(".westfarthing-resize-XXXXXX"));
        if (!staging.isValid()) { error = tr("Cannot create temporary output in the selected folder."); break; }
        const QString staged = staging.filePath("image");
        QSaveFile file(staged); file.setDirectWriteFallback(false);
        if (!file.open(QIODevice::WriteOnly)) { error = tr("Cannot write the output image."); break; }
        QImageWriter writer(&file, o.format.toLatin1());
        if (o.format == "jpeg") writer.setQuality(o.quality);
        if (!writer.write(output)) { error = tr("Cannot encode image: %1").arg(writer.errorString()); break; }
        if (::fsync(file.handle()) || !file.commit()) { error = tr("Cannot finish writing the output image."); break; }
        if (cancel) { error = tr("Canceled. Completed output files were kept."); break; }
        const int fd = ::open(QFile::encodeName(parent).constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
        struct stat parentStat{};
        const bool sameParent = fd >= 0 && ::fstat(fd, &parentStat) == 0
            && QString::number(parentStat.st_dev) + ":" + QString::number(parentStat.st_ino) == row["parentId"].toString();
        // renameat2 publishes a complete file and fails if ANY destination exists,
        // including a dangling symlink created after the preview.
        const bool published = sameParent && ::syscall(SYS_renameat2, AT_FDCWD, QFile::encodeName(staged).constData(), fd,
            QFile::encodeName(QFileInfo(path).fileName()).constData(), RENAME_NOREPLACE) == 0;
        const bool synced = published && ::fsync(fd) == 0;
        if (fd >= 0) ::close(fd);
        if (!published) { error = tr("Cannot publish output; the folder changed, is unwritable, or the filename already exists."); break; }
        row["saved"] = true; rows[i] = row;
        if (progress) progress(i + 1);
        if (!synced) { error = tr("Output was created, but syncing the folder failed."); break; }
    }
    return rows;
}
void ImageResizer::preview(const QList<QUrl> &files, const QUrl &folder, int width, int height, bool fill, const QString &format, int quality) {
    if (busy()) return;
    invalidate(); m_options = {width, height, fill, format, quality};
    const auto options = m_options; const auto progress = reporter();
    auto rows = std::make_shared<QJsonArray>(); auto error = std::make_shared<QString>();
    work([=] { *rows = plan(files, folder, options, *error, m_cancel, progress); }, [=] {
        if (m_cancel) { *rows = {}; *error = tr("Preview canceled."); }
        m_plan = *rows; m_rows = rows->toVariantList(); m_message = *error;
        m_valid = error->isEmpty() && !rows->isEmpty();
    });
}
void ImageResizer::exportImages() {
    if (!canExport()) return;
    m_valid = false;
    const auto plan = m_plan; const auto options = m_options; const auto progress = reporter();
    auto rows = std::make_shared<QJsonArray>(); auto error = std::make_shared<QString>();
    work([=] { *rows = execute(plan, options, *error, m_cancel, progress); }, [=] {
        m_rows = rows->toVariantList();
        m_message = error->isEmpty() ? tr("Export complete. Original files were preserved.") : *error;
    });
}
