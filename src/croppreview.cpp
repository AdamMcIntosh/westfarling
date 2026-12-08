#include "croppreview.h"
#include <QEventLoopLocker>
#include <QMediaCaptureSession>
#include <QMutexLocker>
#include <QScreenCapture>
#include <QThread>
#include <QVideoFrame>
#include <QVideoSink>
CropPreview::CropPreview(QObject *parent, const QString &provider, Role role)
    : QObject(parent), m_full(std::make_shared<RulerImage>()),
      m_provider(provider), m_role(role) {
  m_timeout.setSingleShot(true);
  m_timeout.setInterval(120000);
  connect(&m_timeout, &QTimer::timeout, this, [this] {
    endCapture(false);
    reportError(
        tr("No video frame arrived. Capture was stopped; try another source."));
  });
  connect(&m_loader, &ScreenRuler::changed, this, [this] {
    if (!m_loader.busy()) {
      if (m_discardLoad) {
        m_discardLoad = false;
        m_loader.clearImage();
        reportError(tr("Stopped. Captured images cleared."));
        return;
      }
      if (!m_loader.imageSource().isEmpty() &&
          m_loader.imageSource() != m_lastLoaded) {
        m_lastLoaded = m_loader.imageSource();
        useImage();
      } else
        reportError(m_loader.message());
    }
  });
}
CropPreview::~CropPreview() { endCapture(true); }
void CropPreview::reportError(const QString &message) {
  m_message = message;
  emit changed();
}
void CropPreview::start() {
  if (m_live || m_starting || m_loader.busy())
    return;
  if (!m_capture) {
    m_session = new QMediaCaptureSession(this);
    m_capture = new QScreenCapture(this);
    m_sink = new QVideoSink(this);
    m_session->setScreenCapture(m_capture);
    m_session->setVideoSink(m_sink);
    connect(m_sink, &QVideoSink::videoFrameChanged, this,
            &CropPreview::receiveFrame);
    connect(m_capture, &QScreenCapture::errorOccurred, this,
            [this](QScreenCapture::Error, const QString &error) {
              endCapture(false);
              reportError(tr("Live capture failed: %1").arg(error));
            });
    connect(m_capture, &QScreenCapture::activeChanged, this,
            [this](bool active) {
              if (!active && (m_live || m_starting)) {
                endCapture(false);
                reportError(tr("Capture ended. The last frame is frozen."));
              }
            });
  }
  endCapture(true);
  ++m_generation;
  m_starting = true;
  m_clock.invalidate();
  m_timeout.start();
  reportError(tr("Choose a source in the desktop sharing dialog."));
  m_capture->start();
}
void CropPreview::endCapture(bool clear) {
  ++m_generation;
  m_live = false;
  m_starting = false;
  m_timeout.stop();
  if (m_capture)
    m_capture->stop();
  if (clear) {
    m_size = {0, 0};
    m_crop = {};
    {
      QMutexLocker lock(&m_full->mutex);
      m_full->image = {};
    }
    m_loader.clearImage();
    ++m_revision;
    emit captureCleared();
  }
  emit changed();
}
void CropPreview::freeze() {
  endCapture(false);
  reportError(tr("Frozen preview. Screen sharing has stopped."));
}
void CropPreview::stop() {
  m_discardLoad = m_loader.busy();
  m_loader.cancel();
  endCapture(true);
  reportError(tr("Stopped. Captured images cleared."));
}
void CropPreview::useImage() {
  if (m_loader.busy() || m_loader.imageWidth() == 0)
    return;
  endCapture(false);
  QImage image;
  {
    auto data = m_loader.imageData();
    QMutexLocker lock(&data->mutex);
    image = data->image;
  }
  m_crop = {};
  acceptImage(image, true);
  reportError(
      m_role == Role::Presentation
          ? tr("Frozen image ready. Draw to annotate or zoom to inspect.")
          : tr("Frozen image. Drag to choose a crop."));
}
void CropPreview::receiveFrame(const QVideoFrame &frame) {
  if ((!m_live && !m_starting) || !frame.isValid() || m_converting ||
      (m_clock.isValid() && m_clock.elapsed() < 100))
    return;
  const auto size = frame.size();
  if (size.isEmpty() || qint64(size.width()) * size.height() > 32000000) {
    endCapture(false);
    reportError(tr("The capture exceeds the 32-million-pixel limit."));
    return;
  }
  m_clock.restart();
  m_converting = true;
  const auto generation = m_generation;
  auto image = std::make_shared<QImage>();
  auto locker = std::make_shared<QEventLoopLocker>();
  auto *worker = QThread::create([frame, image, locker] {
    *image = frame.toImage();
    image->setDevicePixelRatio(1);
  });
  connect(worker, &QThread::finished, this, [this, generation, image, locker] {
    m_converting = false;
    if (generation != m_generation)
      return;
    if (image->isNull()) {
      endCapture(false);
      reportError(tr("Could not decode the captured video frame."));
      return;
    }
    m_timeout.stop();
    m_starting = false;
    m_live = true;
    const QSize previous = m_size;
    acceptImage(*image, false);
    if (m_role == Role::Presentation && !previous.isEmpty() &&
        previous != image->size())
      reportError(tr("Source dimensions changed. Annotations were cleared."));
    else
      reportError(tr("Live preview — screen sharing is active."));
  });
  connect(worker, &QThread::finished, worker, &QObject::deleteLater);
  worker->start();
}
void CropPreview::acceptImage(const QImage &image, bool fromLoader) {
  if (image.isNull() || qint64(image.width()) * image.height() > 32000000)
    return;
  const QSize previous = m_size;
  const bool resized = image.size() != m_size;
  {
    QMutexLocker lock(&m_full->mutex);
    m_full->image = image;
  }
  m_size = image.size();
  if (resized) {
    m_crop = {};
    if (m_role == Role::Presentation) {
      m_message =
          previous.isEmpty()
              ? tr("Frozen image ready. Draw to annotate or zoom to inspect.")
              : tr("Source dimensions changed. Annotations were cleared.");
    } else {
      m_message = tr("Source dimensions changed. Select a new crop.");
    }
  }
  ++m_revision;
  emit imageAccepted(previous, m_size, fromLoader);
  emit changed();
}
void CropPreview::select(double x1, double y1, double x2, double y2) {
  const auto m = ScreenRuler::measure(m_size, x1, y1, x2, y2);
  if (m.isEmpty())
    return;
  m_crop = QRect(m["x"].toInt(), m["y"].toInt(), m["width"].toInt(),
                 m["height"].toInt());
  ++m_revision;
  emit changed();
}
