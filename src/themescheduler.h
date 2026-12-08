#pragma once
#include <QObject>
#include <QVariantMap>
#include <QDateTime>
#include <QFileSystemWatcher>
#include <functional>

class ThemeScheduler : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap draft READ draft NOTIFY changed)
    Q_PROPERTY(QStringList themes READ themes NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(QString review READ review NOTIFY changed)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
public:
    struct Paths { QString store, units, stockThemes, userThemes, currentTheme, executable; };
    struct Reply { bool ok = true; QString text; };
    using Runner = std::function<Reply(const QString &, const QStringList &)>;
    explicit ThemeScheduler(QObject *parent = nullptr);
    ThemeScheduler(Paths paths, Runner runner, QObject *parent = nullptr);
    QVariantMap draft() const { return m_draft; }
    QStringList themes() const { return m_themes; }
    QString message() const { return m_message; }
    QString status() const { return m_status; }
    QString review() const { return m_review; }
    bool dirty() const { return m_draft != m_saved; }
    bool busy() const { return m_busy; }
    Q_INVOKABLE void reload();
    Q_INVOKABLE void setField(const QString &key, const QVariant &value);
    Q_INVOKABLE void pauseHour();
    Q_INVOKABLE void resume();
    Q_INVOKABLE bool preview();
    Q_INVOKABLE void apply();
    static Paths paths();
    static QString validate(const QVariantMap &config);
    static QString selectedTheme(const QVariantMap &config, const QDateTime &now);
    static QByteArray timerUnit(const QVariantMap &config);
    static QByteArray serviceUnit(const QString &executable);
    static Reply tick(const Paths &paths, Runner runner, const QDateTime &now = QDateTime::currentDateTime());
    static Reply run(const QString &program, const QStringList &arguments);
    static QString check(const QString &path);
signals:
    void changed();
private:
    void refreshStatus();
    Paths m_paths;
    Runner m_runner;
    QVariantMap m_draft, m_saved, m_plan;
    QByteArray m_snapshot;
    QStringList m_themes;
    QString m_message, m_status, m_review;
    bool m_busy = false;
    QFileSystemWatcher m_watcher;
};
