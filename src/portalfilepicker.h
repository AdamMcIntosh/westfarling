#pragma once
#include "filepicker.h"
#include <QVariantMap>
class QDBusPendingCallWatcher;
class PortalFilePicker : public FilePicker {
    Q_OBJECT
public:
    explicit PortalFilePicker(QObject *parent = nullptr, const QString &service = "org.freedesktop.portal.Desktop");
    ~PortalFilePicker() override;
    Q_INVOKABLE void openFiles() override;
    Q_INVOKABLE void openImages();
    Q_INVOKABLE void openFile();
    Q_INVOKABLE void openDirectory();
    Q_INVOKABLE void openFolder();
private slots:
    void handleResponse(uint response, const QVariantMap &results);
private:
    void request(const QString &title, bool directory, bool multiple = true);
    bool connectToRequestPath(const QString &path);
    void clearPending();
    void closePendingRequest();
    QString m_service;
    QString m_pendingPath;
    int m_pendingGeneration = 0;
    QDBusPendingCallWatcher *m_pendingWatcher = nullptr;
};
