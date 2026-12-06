#pragma once
#include <QObject>
#include <QJsonArray>
#include <QVariantList>
#include <QUrl>
#include <QThread>
#include <atomic>
#include <functional>

// The journal is immutable during file moves: recovery finds each recorded inode
// at its original, staging or destination name, including a crash between moves.
class Rename : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList rows READ rows NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool canApply READ canApply NOTIFY changed)
    Q_PROPERTY(bool hasJournal READ hasJournal NOTIFY changed)
    Q_PROPERTY(bool completed READ completed NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
public:
    explicit Rename(const QString &journal = {}, QObject *parent = nullptr);
    ~Rename() override;
    QVariantList rows() const { return m_rows; }
    bool busy() const { return m_thread != nullptr; }
    bool canApply() const { return !busy() && m_valid && !hasJournal(); }
    bool hasJournal() const;
    bool completed() const;
    QString message() const { return m_message; }
    Q_INVOKABLE void preview(const QList<QUrl> &urls, const QString &find, const QString &replacement, bool regex, bool matchCase, bool extension);
    Q_INVOKABLE void invalidate();
    Q_INVOKABLE void apply();
    Q_INVOKABLE void recover();
    Q_INVOKABLE void forget();
    Q_INVOKABLE void cancel() { m_cancel = true; }
    Q_INVOKABLE void reportError(const QString &message);
    QString journalPath() const { return m_journal; }
    static QJsonArray plan(const QList<QUrl> &, const QString &, const QString &, bool, bool, bool, QString &error, const std::atomic_bool *cancel = nullptr);
    static QString execute(QJsonArray entries, const QString &journal, bool recovery, std::atomic_bool &cancel);
signals:
    void changed();
private:
    void work(std::function<void()> task, std::function<void()> done);
    QString m_journal, m_message;
    QVariantList m_rows;
    QJsonArray m_plan;
    bool m_valid = false;
    QThread *m_thread = nullptr;
    std::atomic_bool m_cancel{false};
};
