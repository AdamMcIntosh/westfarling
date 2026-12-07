#include "screenruler.h"
#include <QBuffer>
#include <QClipboard>
#include <QEventLoopLocker>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QMutexLocker>
#include <QThread>
#include <cmath>
QImage RulerImageProvider::requestImage(const QString &, QSize *size,
                                        const QSize &requested) {
  QMutexLocker lock(&m_data->mutex);
  const auto image = m_data->image;
  if (size)
    *size = image.size();
  return requested.isValid() ? image.scaled(requested, Qt::KeepAspectRatio,
                                            Qt::FastTransformation)
                             : image;
}
ScreenRuler::ScreenRuler(QObject *parent)
    : QObject(parent), m_data(std::make_shared<RulerImage>()) {}
ScreenRuler::~ScreenRuler() { cancel(); }
QVariantMap ScreenRuler::measure(const QSize &size, double x1, double y1,
                                 double x2, double y2) {
  if (size.isEmpty() || !std::isfinite(x1) || !std::isfinite(y1) ||
      !std::isfinite(x2) || !std::isfinite(y2))
    return {};
  auto point = [](double v, int maximum) {
    return qRound(qBound(0., v, double(maximum)));
  };
  int a = point(x1, size.width()), b = point(y1, size.height()),
      c = point(x2, size.width()), d = point(y2, size.height());
  const int w = std::abs(c - a), h = std::abs(d - b);
  return {{"x", qMin(a, c)},
          {"y", qMin(b, d)},
          {"width", w},
          {"height", h},
          {"distance", std::hypot(w, h)},
          {"x1", a},
          {"y1", b},
          {"x2", c},
          {"y2", d}};
}
void ScreenRuler::select(double x1, double y1, double x2, double y2) {
  if (m_busy)
    return;
  m_measurement = measure(m_size, x1, y1, x2, y2);
  emit changed();
}
void ScreenRuler::clearSelection() {
  m_measurement.clear();
  emit changed();
}
void ScreenRuler::clearImage() {
  if (m_busy)
    return;
  {
    QMutexLocker lock(&m_data->mutex);
    m_data->image = {};
  }
  m_size = {0, 0};
  m_message.clear();
  clearSelection();
}
void ScreenRuler::cancel() {
  if (m_cancelled)
    m_cancelled->store(true);
}
void ScreenRuler::reportError(const QString &message) {
  m_message = message;
  emit changed();
}
void ScreenRuler::load(const QUrl &url) {
  if (m_busy)
    return;
  if (!url.isLocalFile()) {
    reportError(tr("Choose a local PNG, JPEG or BMP image."));
    return;
  }
  m_busy = true;
  m_message.clear();
  emit changed();
  m_cancelled = std::make_shared<std::atomic_bool>(false);
  const auto cancelled = m_cancelled;
  struct Result {
    QImage image;
    QString error;
  };
  auto result = std::make_shared<Result>();
  auto locker = std::make_shared<QEventLoopLocker>();
  auto *worker = QThread::create([url, cancelled, result, locker] {
    QFile f(url.toLocalFile());
    QFileInfo info(f);
    if (!info.isFile() || info.size() > 32 * 1024 * 1024 ||
        !f.open(QIODevice::ReadOnly)) {
      result->error = tr("Could not read image (maximum 32 MiB).");
      return;
    }
    auto bytes = f.read(32 * 1024 * 1024 + 1);
    if (bytes.size() > 32 * 1024 * 1024) {
      result->error = tr("Could not read image (maximum 32 MiB).");
      return;
    }
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer);
    reader.setAutoTransform(true);
    const auto format = reader.format();
    const auto size = reader.size();
    if ((format != "png" && format != "jpeg" && format != "bmp") ||
        reader.imageCount() > 1 || !size.isValid() ||
        qint64(size.width()) * size.height() > 32000000) {
      result->error =
          tr("Use a static PNG, JPEG or BMP image up to 32 million pixels.");
      return;
    }
    if (cancelled->load())
      return;
    result->image = reader.read();
    result->image.setDevicePixelRatio(1);
    if (result->image.isNull())
      result->error = tr("The image could not be decoded.");
  });
  connect(worker, &QThread::finished, this,
          [this, worker, result, cancelled, locker] {
            m_busy = false;
            if (cancelled->load())
              m_message = tr("Image loading cancelled.");
            else if (!result->error.isEmpty())
              m_message = result->error;
            else {
              {
                QMutexLocker lock(&m_data->mutex);
                m_data->image = result->image;
              }
              m_size = result->image.size();
              ++m_revision;
              m_measurement.clear();
              m_message = tr("Drag across the image to measure. Values are "
                             "source-image pixels.");
            }
            m_cancelled.reset();
            emit changed();
          });
  connect(worker, &QThread::finished, worker, &QObject::deleteLater);
  worker->start();
}
void ScreenRuler::copyMeasurement() {
  if (m_measurement.isEmpty())
    return;
  const auto m = m_measurement;
  QGuiApplication::clipboard()->setText(
      QString("x=%1 y=%2 width=%3 height=%4 distance=%5 px")
          .arg(m["x"].toInt())
          .arg(m["y"].toInt())
          .arg(m["width"].toInt())
          .arg(m["height"].toInt())
          .arg(m["distance"].toDouble(), 0, 'f', 2));
  reportError(tr("Measurement copied."));
}
