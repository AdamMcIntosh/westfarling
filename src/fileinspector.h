#pragma once
#include <QObject>
#include <QJsonObject>
#include <QThread>
#include <QUrl>
#include <QVariantList>
#include <atomic>

class FileInspector : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList rows READ rows NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QVariantMap summary READ summary NOTIFY changed)
public:
    explicit FileInspector(QObject *parent = nullptr, const QString &procRoot = "/proc") : QObject(parent), m_procRoot(procRoot) {}
    ~FileInspector() override;
    QVariantList rows() const { return m_rows; }
    bool busy() const { return m_thread != nullptr; }
    QString message() const { return m_message; }
    QVariantMap summary() const { return m_summary; }
    Q_INVOKABLE void inspect(const QUrl &target);
    Q_INVOKABLE void clear();
    Q_INVOKABLE void cancel() { m_cancel = true; }
    Q_INVOKABLE void reportError(const QString &error);
    static QJsonObject scan(const QUrl &target, const std::atomic_bool &cancel, const QString &procRoot = "/proc");
signals:
    void changed();
private:
    QString m_procRoot, m_message;
    QVariantList m_rows;
    QVariantMap m_summary;
    QThread *m_thread = nullptr;
    std::atomic_bool m_cancel{false};
};
