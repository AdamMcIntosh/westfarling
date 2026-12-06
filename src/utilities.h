#pragma once
#include <QObject>
#include <QProcess>
#include <QJsonArray>
#include <functional>

struct Utility {
    QString id, name, program;
    QStringList arguments, dependencies;
    QList<int> successCodes{0};
};

// Providers are separate from Awake: launching or closing one never changes
// the idle inhibitor. The resolver also permits isolated fake-provider tests.
class Utilities : public QObject {
    Q_OBJECT
public:
    using Resolver = std::function<QString(const QString &)>;
    explicit Utilities(QObject *parent = nullptr);
    ~Utilities() override;
    Utilities(QList<Utility> entries, Resolver resolver, QObject *parent = nullptr);
    const QList<Utility> &entries() const { return m_entries; }
    QString name(const Utility &entry) const;
    QStringList missing(const Utility &entry) const;
    bool running(const QString &id) const { return m_jobs.contains(id); }
    void launch(const QString &id);
    QJsonArray catalog() const;
signals:
    void changed();
    void failed(const QString &message);
private:
    QList<Utility> m_entries;
    Resolver m_resolve;
    QHash<QString, QProcess *> m_jobs;
};
