#pragma once
#include <QObject>
#include <QDateTime>
#include <QTimer>
#include <QDBusServiceWatcher>
#include <memory>

class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QDateTime endsAt READ endsAt NOTIFY changed)
public:
    explicit Backend(QObject *parent = nullptr, QString service = QStringLiteral("org.freedesktop.ScreenSaver"));
    ~Backend() override;
    bool active() const { return m_active; }
    bool busy() const { return m_busy; }
    QString error() const { return m_error; }
    QDateTime endsAt() const { return m_endsAt; }
    Q_INVOKABLE void start(int seconds);
    Q_INVOKABLE void stop();
signals:
    void changed();
private:
    QString m_service, m_connection, m_error;
    bool m_active = false, m_busy = false;
    QDateTime m_endsAt;
    QTimer m_expiry;
    std::unique_ptr<QDBusServiceWatcher> m_watcher;
};
