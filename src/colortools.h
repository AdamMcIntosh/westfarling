#pragma once
#include <QObject>
#include <QJsonObject>
#include <QVariantList>
#include <QProcess>
#include <QThread>
#include <QTimer>

class ColorTools : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString selected READ selected NOTIFY changed)
    Q_PROPERTY(QVariantMap formats READ formats NOTIFY changed)
    Q_PROPERTY(QStringList history READ history NOTIFY changed)
    Q_PROPERTY(QVariantList palettes READ palettes NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool picking READ picking NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
public:
    explicit ColorTools(QObject *parent = nullptr, const QString &statePath = {}, const QString &picker = "hyprpicker", const QString &copy = "wl-copy");
    ~ColorTools() override;
    static QString defaultPath();
    static QString normalize(const QString &hex);
    static QVariantMap describe(const QString &hex);
    static QJsonObject readStore(const QString &path);
    QString selected() const { return m_selected; }
    QVariantMap formats() const { return describe(m_selected); }
    QStringList history() const;
    QVariantList palettes() const;
    bool busy() const { return m_thread || m_process; }
    bool picking() const { return m_process && m_picking; }
    QString message() const;
    Q_INVOKABLE void reload();
    Q_INVOKABLE void select(const QString &hex);
    Q_INVOKABLE void remember(const QString &hex);
    Q_INVOKABLE void clearHistory();
    Q_INVOKABLE void createPalette(const QString &name);
    Q_INVOKABLE void renamePalette(const QString &name, const QString &newName);
    Q_INVOKABLE void deletePalette(const QString &name);
    Q_INVOKABLE void addToPalette(const QString &name);
    Q_INVOKABLE void removeFromPalette(const QString &name, const QString &hex);
    Q_INVOKABLE void pick();
    Q_INVOKABLE void copy(const QString &format);
    Q_INVOKABLE void cancel();
    void retranslate() { emit changed(); }
signals:
    void changed();
private:
    void update(const QString &operation, const QString &name = {}, const QString &value = {});
    void provider(bool pick, const QString &text = {});
    QString m_path, m_picker, m_copy, m_selected, m_status;
    QJsonObject m_state;
    QThread *m_thread = nullptr;
    QProcess *m_process = nullptr;
    QTimer m_timer;
    QByteArray m_output;
    bool m_picking = false;
};
