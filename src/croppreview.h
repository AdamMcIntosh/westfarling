#pragma once
#include "screenruler.h"
#include <QElapsedTimer>
#include <QTimer>
class QMediaCaptureSession;
class QScreenCapture;
class QVideoSink;
class QVideoFrame;
class CropPreview : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool live READ live NOTIFY changed)
  Q_PROPERTY(bool starting READ starting NOTIFY changed)
  Q_PROPERTY(QString message READ message NOTIFY changed)
  Q_PROPERTY(QString source READ source NOTIFY changed)
  Q_PROPERTY(QString cropSource READ cropSource NOTIFY changed)
  Q_PROPERTY(int imageWidth READ imageWidth NOTIFY changed)
  Q_PROPERTY(int imageHeight READ imageHeight NOTIFY changed)
  Q_PROPERTY(QVariantMap crop READ crop NOTIFY changed)
public:
  enum class Role { Crop, Presentation };
  explicit CropPreview(QObject *parent = nullptr,
                       const QString &provider = "hummingbird",
                       Role role = Role::Crop);
  ~CropPreview() override;
  bool live() const { return m_live; }
  bool starting() const { return m_starting; }
  QString message() const { return m_message; }
  QString source() const {
    return m_size.isEmpty()
               ? QString()
               : QString("image://%1/%2").arg(m_provider).arg(m_revision);
  }
  QString cropSource() const { return m_crop.isEmpty() ? QString() : source(); }
  int imageWidth() const { return m_size.width(); }
  int imageHeight() const { return m_size.height(); }
  QVariantMap crop() const {
    return {{"x", m_crop.x()},
            {"y", m_crop.y()},
            {"width", m_crop.width()},
            {"height", m_crop.height()}};
  }
  std::shared_ptr<RulerImage> fullData() const { return m_full; }
  Q_INVOKABLE void start();
  Q_INVOKABLE void freeze();
  Q_INVOKABLE void stop();
  Q_INVOKABLE void select(double x1, double y1, double x2, double y2);
  Q_INVOKABLE void useImage();
  void reportError(const QString &message);
  ScreenRuler *loader() { return &m_loader; }
  // Shared by the live decoder and deterministic fixture tests; no capture
  // implied.
  void acceptImage(const QImage &image, bool fromLoader = false);
signals:
  void changed();
  void imageAccepted(const QSize &previousSize, const QSize &newSize,
                     bool fromLoader);
  void captureCleared();

private:
  friend class CropTests; // Deterministic frame lifecycle tests without opening
                          // a portal.
  friend class PresentationTests;
  void receiveFrame(const QVideoFrame &frame);
  void endCapture(bool clear);
  ScreenRuler m_loader;
  std::shared_ptr<RulerImage> m_full;
  QString m_provider;
  Role m_role = Role::Crop;
  QMediaCaptureSession *m_session = nullptr;
  QScreenCapture *m_capture = nullptr;
  QVideoSink *m_sink = nullptr;
  QTimer m_timeout;
  QElapsedTimer m_clock;
  QSize m_size{0, 0};
  QRect m_crop;
  QString m_message, m_lastLoaded;
  bool m_live = false, m_starting = false, m_converting = false,
       m_discardLoad = false;
  quint64 m_revision = 0, m_generation = 0;
};
