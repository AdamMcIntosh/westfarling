#pragma once
#include <QObject>
#include <QVariantMap>
#include <QProcessEnvironment>
#include <QUrl>

class EnvironmentProfiles : public QObject {
    Q_OBJECT
    Q_PROPERTY(QStringList profiles READ profiles NOTIFY changed)
    Q_PROPERTY(QVariantMap draft READ draft NOTIFY changed)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QString review READ review NOTIFY changed)
public:
    explicit EnvironmentProfiles(QString store = {}, QObject *parent = nullptr);
    QStringList profiles() const { return m_profiles; }
    QVariantMap draft() const { return m_draft; }
    bool dirty() const { return m_draft != m_saved; }
    QString message() const { return m_message; }
    QString review() const { return m_review; }
    Q_INVOKABLE void setField(const QString &key, const QString &value);
    Q_INVOKABLE void newProfile();
    Q_INVOKABLE bool load(const QString &name);
    Q_INVOKABLE bool save(const QString &name);
    Q_INVOKABLE bool saveCopy(const QString &name);
    Q_INVOKABLE bool remove(const QString &name);
    Q_INVOKABLE bool importProfile(const QUrl &file);
    Q_INVOKABLE bool exportProfile(const QUrl &folder);
    Q_INVOKABLE bool preview();
    Q_INVOKABLE bool launch();
    Q_INVOKABLE void useTerminal();
    Q_INVOKABLE void setFolder(const QUrl &url);
    Q_INVOKABLE void reportError(const QString &message);
    static QString checkFile(const QString &path);
    static QString validate(const QVariantMap &profile);
    static bool prepare(const QVariantMap &profile, const QProcessEnvironment &base,
                        QString *program, QStringList *arguments, QProcessEnvironment *environment, QString *error);
signals:
    void changed();
private:
    void refresh();
    bool fail(const QString &message);
    QString m_store, m_loadedName, m_message, m_review;
    QByteArray m_loadedBytes;
    QStringList m_profiles, m_arguments;
    QVariantMap m_draft, m_saved;
    QString m_program, m_directory;
    QProcessEnvironment m_environment;
    bool m_prepared = false;
};
