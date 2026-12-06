#pragma once
#include <QObject>
#include <QUrl>
class FilePicker : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    virtual void openFiles() = 0;
signals:
    void selected(const QList<QUrl> &urls);
    void failed(const QString &message);
};
