#pragma once
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QQuickImageProvider>
#include <QUrl>
#include <QVariantMap>
#include <atomic>
#include <memory>
struct RulerImage {
  QMutex mutex;
  QImage image;
};
class RulerImageProvider : public QQuickImageProvider {
public:
  explicit RulerImageProvider(std::shared_ptr<RulerImage> data)
      : QQuickImageProvider(Image), m_data(data) {}
  QImage requestImage(const QString &, QSize *size,
                      const QSize &requested) override;

private:
  std::shared_ptr<RulerImage> m_data;
};
class ScreenRuler : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool busy READ busy NOTIFY changed)
  Q_PROPERTY(QString message READ message NOTIFY changed)
  Q_PROPERTY(int imageWidth READ imageWidth NOTIFY changed)
  Q_PROPERTY(int imageHeight READ imageHeight NOTIFY changed)
  Q_PROPERTY(QString imageSource READ imageSource NOTIFY changed)
  Q_PROPERTY(QVariantMap measurement READ measurement NOTIFY changed)
public:
  explicit ScreenRuler(QObject *parent = nullptr);
  ~ScreenRuler() override;
  bool busy() const { return m_busy; }
  QString message() const { return m_message; }
  int imageWidth() const { return m_size.width(); }
  int imageHeight() const { return m_size.height(); }
  QString imageSource() const {
    return m_size.isEmpty() ? QString()
                            : QString("image://ruler/%1").arg(m_revision);
  }
  QVariantMap measurement() const { return m_measurement; }
  std::shared_ptr<RulerImage> imageData() const { return m_data; }
  static QVariantMap measure(const QSize &size, double x1, double y1, double x2,
                             double y2);
  Q_INVOKABLE void load(const QUrl &url);
  Q_INVOKABLE void select(double x1, double y1, double x2, double y2);
  Q_INVOKABLE void clearSelection();
  Q_INVOKABLE void clearImage();
  Q_INVOKABLE void cancel();
  Q_INVOKABLE void copyMeasurement();
  void reportError(const QString &message);
signals:
  void changed();

private:
  std::shared_ptr<RulerImage> m_data;
  std::shared_ptr<std::atomic_bool> m_cancelled;
  QSize m_size{0, 0};
  QVariantMap m_measurement;
  QString m_message;
  bool m_busy = false;
  quint64 m_revision = 0;
};
