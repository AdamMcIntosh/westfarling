#pragma once
#include <QObject>
#include <QJsonObject>
#include <QThread>
#include <QUrl>
#include <QVariantList>
#include <atomic>
#include <functional>

class FileTemplates : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList catalog READ catalog NOTIFY catalogChanged)
    Q_PROPERTY(QVariantList rows READ rows NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QString catalogPath READ catalogPath CONSTANT)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool canCreate READ canCreate NOTIFY changed)
public:
    struct Entry { QString path; bool directory = false; QByteArray content; };
    struct Plan {
        QString folder, name;
        quint64 device = 0, inode = 0;
        QList<Entry> entries;
    };
    explicit FileTemplates(QObject *parent = nullptr, const QString &catalogPath = {});
    ~FileTemplates() override;
    QVariantList catalog() const { return m_catalog; }
    QVariantList rows() const { return m_rows; }
    QString message() const { return m_message; }
    QString catalogPath() const { return m_catalogPath; }
    bool busy() const { return m_thread != nullptr; }
    bool canCreate() const { return m_valid && !busy(); }
    Q_INVOKABLE void reload();
    void retranslateCatalog();
    Q_INVOKABLE void openCatalog();
    Q_INVOKABLE void preview(int index, const QUrl &folder, const QString &name);
    Q_INVOKABLE void create();
    Q_INVOKABLE void invalidate();
    Q_INVOKABLE void cancel() { m_cancel = true; }
    Q_INVOKABLE void reportError(const QString &error);
    static Plan plan(const QJsonObject &definition, const QUrl &folder, const QString &name, const QString &date, QString &error);
    static bool execute(const Plan &plan, const std::atomic_bool &cancel, QString &error);
signals:
    void changed();
    void catalogChanged();
private:
    void work(std::function<void()> task, std::function<void()> done);
    QVariantList m_catalog, m_rows;
    QString m_catalogPath, m_message;
    QThread *m_thread = nullptr;
    std::atomic_bool m_cancel{false};
    Plan m_plan;
    bool m_valid = false;
};
