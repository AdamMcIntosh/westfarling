#pragma once
#include <QObject>
#include <QImage>
#include <QJsonArray>
#include <QThread>
#include <QUrl>
#include <QVariantList>
#include <atomic>
#include <functional>

class ImageResizer : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList rows READ rows NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool canExport READ canExport NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(int progress READ progress NOTIFY changed)
public:
    struct Options { int width = 1280, height = 720; bool fill = false; QString format = "png"; int quality = 90; };
    using Progress = std::function<void(int)>;
    explicit ImageResizer(QObject *parent = nullptr) : QObject(parent) {}
    ~ImageResizer() override;
    QVariantList rows() const { return m_rows; }
    bool busy() const { return m_thread != nullptr; }
    bool canExport() const { return !busy() && m_valid; }
    QString message() const { return m_message; }
    int progress() const { return m_progress; }
    Q_INVOKABLE void preview(const QList<QUrl> &files, const QUrl &folder, int width, int height, bool fill, const QString &format, int quality);
    Q_INVOKABLE void exportImages();
    Q_INVOKABLE void invalidate();
    Q_INVOKABLE void cancel() { m_cancel = true; }
    Q_INVOKABLE void reportError(const QString &message);
    static QImage transform(const QImage &source, const Options &options);
    static QJsonArray plan(const QList<QUrl> &files, const QUrl &folder, const Options &options, QString &error,
                          const std::atomic_bool &cancel, const Progress &progress = {});
    static QJsonArray execute(const QJsonArray &plan, const Options &options, QString &error,
                             const std::atomic_bool &cancel, const Progress &progress = {});
signals:
    void changed();
private:
    void work(std::function<void()> task, std::function<void()> done);
    Progress reporter();
    QVariantList m_rows;
    QJsonArray m_plan;
    Options m_options;
    QString m_message;
    QThread *m_thread = nullptr;
    std::atomic_bool m_cancel{false};
    bool m_valid = false;
    int m_progress = 0;
};
