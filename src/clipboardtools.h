#pragma once
#include <QObject>
#include <QProcess>
#include <QThread>
#include <QTimer>
#include <QJsonObject>
#include <QQuickTextDocument>

class ClipboardTools : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString source READ source WRITE setSource NOTIFY changed)
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY changed)
    Q_PROPERTY(QString result READ result NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool ready READ ready NOTIFY changed)
    Q_PROPERTY(bool copied READ copied NOTIFY changed)
public:
    explicit ClipboardTools(QObject *parent = nullptr, const QString &paste = "wl-paste", const QString &copy = "wl-copy");
    ~ClipboardTools() override;
    static constexpr int InputLimit = 256 * 1024;
    static constexpr int OutputLimit = 1024 * 1024;
    static QString conversionError(const QString &code);
    static QJsonObject transform(const QString &source, const QString &mode);
    QString source() const { return m_source; }
    QString mode() const { return m_mode; }
    QString result() const { return m_result; }
    QString message() const;
    bool busy() const { return m_thread || m_process; }
    bool ready() const { return m_ready && !busy(); }
    bool copied() const { return m_copied; }
    void setSource(const QString &source);
    void setMode(const QString &mode);
    Q_INVOKABLE void editSource(QQuickTextDocument *document);
    Q_INVOKABLE void preview();
    Q_INVOKABLE void readClipboard();
    Q_INVOKABLE void copyResult();
    Q_INVOKABLE void clear();
    Q_INVOKABLE void cancel();
    void retranslate() { emit changed(); }
signals:
    void changed();
private:
    void invalidate();
    void startProcess(bool copy);
    QString m_source, m_result, m_mode = "plain-text", m_paste, m_copy, m_detail;
    QString m_status;
    QThread *m_thread = nullptr;
    QProcess *m_process = nullptr;
    QTimer m_timer;
    QByteArray m_bytes;
    quint64 m_revision = 0;
    bool m_ready = false, m_copied = false;
};
