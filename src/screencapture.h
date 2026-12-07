#pragma once
#include <QObject>
#include <QTimer>
#include <QUrl>
#include <QVariantMap>
// One user-requested screenshot. Never polls or captures on startup.
class ScreenCapture : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool busy READ busy NOTIFY changed)
public:
  explicit ScreenCapture(
      QObject *parent = nullptr,
      const QString &service = "org.freedesktop.portal.Desktop");
  ~ScreenCapture() override;
  bool busy() const { return !m_path.isEmpty(); }
  Q_INVOKABLE void capture();
  Q_INVOKABLE void cancel();
signals:
  void changed();
  void captured(const QUrl &url);
  void failed(const QString &message);
private slots:
  void response(uint code, const QVariantMap &results);

private:
  void clear(bool close);
  bool listen(const QString &path);
  QString m_service, m_path;
  quint64 m_generation = 0;
  QTimer m_timeout;
};
