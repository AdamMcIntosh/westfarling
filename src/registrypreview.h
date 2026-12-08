#pragma once
#include <QObject>
#include <QStandardItemModel>
#include <QVariantList>
#include <QUrl>
#include <atomic>
#include <memory>
#include "registryfile.h"

class RegistryPreview : public QObject {
    Q_OBJECT
    Q_PROPERTY(QAbstractItemModel *treeModel READ treeModel CONSTANT)
    Q_PROPERTY(QVariantList values READ values NOTIFY changed)
    Q_PROPERTY(QString selectedPath READ selectedPath NOTIFY changed)
    Q_PROPERTY(QString sourceText READ sourceText NOTIFY changed)
    Q_PROPERTY(QString fileName READ fileName NOTIFY changed)
    Q_PROPERTY(QString message READ message NOTIFY changed)
    Q_PROPERTY(QStringList warnings READ warnings NOTIFY changed)
    Q_PROPERTY(int sectionCount READ sectionCount NOTIFY changed)
    Q_PROPERTY(int valueCount READ valueCount NOTIFY changed)
    Q_PROPERTY(int deletionCount READ deletionCount NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool cancellable READ cancellable NOTIFY changed)
    Q_PROPERTY(bool valid READ valid NOTIFY changed)
public:
    explicit RegistryPreview(QObject *parent=nullptr);
    QAbstractItemModel *treeModel(){return &m_tree;}
    QVariantList values()const{return m_values;}
    QString selectedPath()const{return m_selected;}
    QString sourceText()const{return m_document.text;}
    QString fileName()const{return m_name;}
    QString message()const{return m_message;}
    QStringList warnings()const{return m_document.warnings;}
    int sectionCount()const{return m_document.sections.size();}
    int valueCount()const{return m_document.values;}
    int deletionCount()const{return m_document.deletions;}
    bool busy()const{return m_busy;}
    bool cancellable()const{return bool(m_cancelled);}
    bool valid()const{return !m_bytes.isEmpty() && m_document.error.isEmpty();}
    Q_INVOKABLE void load(const QUrl &file);
    Q_INVOKABLE void selectKey(const QModelIndex &index);
    Q_INVOKABLE void exportSnapshot(const QUrl &folder,bool json);
    Q_INVOKABLE void copyPath();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void reportError(const QString &message);
signals:
    void changed();
    void loaded();
private:
    void rebuildTree();
    QStandardItemModel m_tree;
    RegistryFile::Document m_document;
    QByteArray m_bytes;
    QVariantList m_values;
    QString m_selected,m_name,m_message;
    bool m_busy=false;
    std::shared_ptr<std::atomic_bool> m_cancelled;
};
