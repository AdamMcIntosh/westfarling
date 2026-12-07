#include "registrypreview.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QThread>
#include <QEventLoopLocker>
#include <QTemporaryFile>
#include <QGuiApplication>
#include <QClipboard>
#include <QUuid>
#include <unistd.h>

RegistryPreview::RegistryPreview(QObject *parent):QObject(parent){}
void RegistryPreview::reportError(const QString &message){m_message=message;emit changed();}
void RegistryPreview::cancel(){if(m_cancelled)m_cancelled->store(true);}
void RegistryPreview::load(const QUrl &file){
    if(m_busy)return;
    if(!file.isLocalFile()){reportError(tr("Choose a local registry file."));return;}
    m_busy=true;m_message.clear();emit changed();
    struct Result{RegistryFile::Document document;QByteArray bytes;};
    auto result=std::make_shared<Result>();auto locker=std::make_shared<QEventLoopLocker>();m_cancelled=std::make_shared<std::atomic_bool>(false);const auto cancelled=m_cancelled;
    auto *worker=QThread::create([result,locker,cancelled,file]{QString error;result->bytes=RegistryFile::read(file.toLocalFile(),&error);if(error.isEmpty())result->document=RegistryFile::parse(result->bytes,cancelled.get());else result->document.error=error;});
    connect(worker,&QThread::finished,this,[this,result,locker,cancelled,file,worker]{
        m_busy=false;
        if(cancelled->load()){m_message=tr("Registry loading cancelled.");}
        else{m_document=result->document;m_bytes=result->bytes;m_name=file.toLocalFile();m_selected.clear();m_values.clear();m_message=m_document.error;rebuildTree();emit loaded();}
        m_cancelled.reset();emit changed();worker->deleteLater();
    });worker->start();
}
void RegistryPreview::rebuildTree(){
    m_tree.clear();if(!m_document.error.isEmpty())return;
    QHash<QString,QStandardItem*> nodes;
    for(const auto &entry:m_document.sections){
        const auto section=entry.toObject();const auto path=section["path"].toString();QString prefix;auto *parent=m_tree.invisibleRootItem();
        for(const auto &part:path.split('\\')){
            prefix+=(prefix.isEmpty()?"":"\\")+part;const auto lookup=prefix.toCaseFolded();auto *node=nodes.value(lookup);
            if(!node){node=new QStandardItem(part);node->setEditable(false);node->setData(prefix,Qt::UserRole+1);parent->appendRow(node);nodes.insert(lookup,node);}parent=node;
        }
    }
}
void RegistryPreview::selectKey(const QModelIndex &index){
    if(index.model()!=&m_tree)return;
    m_selected=index.data(Qt::UserRole+1).toString();m_values.clear();
    for(const auto &entry:m_document.sections){
        const auto section=entry.toObject();if(section["path"].toString().compare(m_selected,Qt::CaseInsensitive)!=0)continue;
        if(section["delete"].toBool())m_values.append(QVariantMap{{"name",QString()},{"default",false},{"type","KEY"},{"delete",true},{"line",section["line"].toInt()},{"preview",tr("Delete this key and its descendants")},{"truncated",false}});
        else{
            m_values.append(QVariantMap{{"name",QString()},{"default",false},{"type","KEY"},{"delete",false},{"line",section["line"].toInt()},{"preview",tr("Open or create this key")},{"truncated",false}});
            for(const auto &value:section["values"].toArray())m_values.append(value.toObject().toVariantMap());
        }
    }
    emit changed();
}
void RegistryPreview::copyPath(){if(!m_selected.isEmpty())QGuiApplication::clipboard()->setText(m_selected);}
void RegistryPreview::exportSnapshot(const QUrl &folder,bool json){
    if(m_busy || !valid())return;
    if(!folder.isLocalFile() || !QFileInfo(folder.toLocalFile()).isDir()){reportError(tr("Choose a local destination folder."));return;}
    const auto bytes=json?QJsonDocument(m_document.json()).toJson():m_bytes;
    const auto path=QDir(folder.toLocalFile()).filePath("registry-"+QUuid::createUuid().toString(QUuid::Id128)+(json?".json":".reg"));
    m_busy=true;emit changed();auto result=std::make_shared<bool>(false);auto locker=std::make_shared<QEventLoopLocker>();
    auto *worker=QThread::create([bytes,path,result,locker]{QTemporaryFile file(QFileInfo(path).absolutePath()+"/.woodpecker-XXXXXX");if(file.open() && file.write(bytes)==bytes.size() && file.flush())*result=::link(QFile::encodeName(file.fileName()).constData(),QFile::encodeName(path).constData())==0;});
    connect(worker,&QThread::finished,this,[this,result,locker,path,worker]{m_busy=false;m_message=*result?tr("Exported loaded snapshot to %1").arg(path):tr("Could not export the registry snapshot.");emit changed();worker->deleteLater();});worker->start();
}
