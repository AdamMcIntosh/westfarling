#pragma once
#include <QObject>
#include <QDBusConnection>
#include <QThread>
#include <QProcess>
#include <QUrl>
#include <QVariantList>
#include <atomic>

class QuickPreview : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList files READ files NOTIFY changed)
    Q_PROPERTY(int index READ index NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(bool usingFolio READ usingFolio NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
public:
    explicit QuickPreview(QObject *parent = nullptr, const QString &service = "org.gnome.NautilusPreviewer", const QString &manager = "strata", const QString &fallbackManager = "folio");
    ~QuickPreview() override;
    QVariantList files() const { return m_files; }
    int index() const { return m_index; }
    bool busy() const { return m_thread || m_pending; }
    bool active() const { return m_active; }
    bool usingFolio() const;
    QString message() const;
    Q_INVOKABLE void setFiles(const QList<QUrl> &urls);
    Q_INVOKABLE void setPath(const QString &path);
    Q_INVOKABLE void show(int index);
    Q_INVOKABLE void step(int offset);
    Q_INVOKABLE void browse();
    Q_INVOKABLE void release();
    void retranslate() { emit changed(); }
signals:
    void changed();
    void previewRequested();
    void previewClosed();
private slots:
    void selectionEvent(uint direction);
    void propertiesChanged(const QString &interface, const QVariantMap &values, const QStringList &invalidated);
private:
    void fail(const QString &status, const QString &detail = {});
    QString resolveManager(bool *folioUsed = nullptr) const;
    QString m_service, m_manager, m_fallbackManager, m_status, m_detail;
    QVariantList m_files;
    int m_index = -1;
    bool m_pending = false, m_active = false, m_ownsSession = false;
    quint64 m_generation = 0;
    QThread *m_thread = nullptr;
    std::atomic_bool m_cancel{false};
};
