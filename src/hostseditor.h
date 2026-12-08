#pragma once
#include <QObject>
#include <QVariantMap>
#include <QQuickTextDocument>
#include <QProcess>
#include <QEventLoopLocker>
#include <QLockFile>
#include <memory>
#include "hostsfile.h"

class HostsEditor : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString text READ text NOTIFY textChanged)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QString review READ review NOTIFY changed)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool canRestore READ canRestore NOTIFY changed)
public:
    explicit HostsEditor(QString target = "/etc/hosts", QString store = {}, QObject *parent = nullptr);
    QString text() const { return m_text; }
    QString message() const { return m_message; }
    QString review() const { return m_review; }
    bool dirty() const;
    bool busy() const { return bool(m_process); }
    bool canRestore() const;
    Q_INVOKABLE void reload();
    Q_INVOKABLE void updateDocument(QQuickTextDocument *document);
    Q_INVOKABLE void setText(const QString &text);
    Q_INVOKABLE bool preview(bool restore = false);
    Q_INVOKABLE void apply();
    Q_INVOKABLE void cancel();
    // Test runner injects an unprivileged process; production always uses pkexec.
    void setTestCommand(const QStringList &command) { m_testCommand = command; }
    static QString check(const QString &path);
signals:
    void changed();
    void textChanged();
private:
    void error(const QString &message);
    QByteArray draftBytes() const;
    QByteArray record(const QString &file) const;
    bool writeRecord(const QString &file, const QByteArray &bytes);
    void recover();
    void finish(bool success, const QString &message);
    QString m_target, m_store, m_text, m_message, m_review;
    QByteArray m_original, m_after, m_expected;
    bool m_loaded = false, m_crlf = false, m_prepared = false;
    QStringList m_testCommand;
    QProcess *m_process = nullptr;
    std::unique_ptr<QEventLoopLocker> m_locker;
    std::unique_ptr<QLockFile> m_saveLock;
};
