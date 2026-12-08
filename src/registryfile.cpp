#include "registryfile.h"
#include <QObject>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QStringDecoder>
#include <QtEndian>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
QChar character(const QString &text, int position) { return position >= 0 && position < text.size() ? text.at(position) : QChar(); }
bool quoted(const QString &text, int *position, QString *value) {
    if (character(text,*position) != '"') return false;
    ++*position;
    while (*position < text.size()) {
        auto c = text[(*position)++];
        if (c == '"') return true;
        if (c == '\\') {
            if (*position >= text.size()) return false;
            c = text[(*position)++]; if (c != '\\' && c != '"') return false;
        }
        value->append(c);
    }
    return false;
}
QString typeName(quint32 type) {
    switch(type) {
    case 0: return "REG_NONE"; case 1: return "REG_SZ"; case 2: return "REG_EXPAND_SZ"; case 3: return "REG_BINARY";
    case 4: return "REG_DWORD"; case 5: return "REG_DWORD_BIG_ENDIAN"; case 6: return "REG_LINK"; case 7: return "REG_MULTI_SZ";
    case 8: return "REG_RESOURCE_LIST"; case 9: return "REG_FULL_RESOURCE_DESCRIPTOR"; case 10: return "REG_RESOURCE_REQUIREMENTS_LIST"; case 11: return "REG_QWORD";
    default: return "REG_TYPE_0x" + QString::number(type,16);
    }
}
QString hexDisplay(const QByteArray &bytes) {
    QStringList lines; const auto subset = bytes.left(2048);
    for(int offset=0;offset<subset.size();offset+=32) lines << QString::fromLatin1(subset.mid(offset,32).toHex(' '));
    return lines.join('\n');
}
}
QJsonObject RegistryFile::Document::json() const {
    return {{"valid",error.isEmpty()},{"error",error},{"encoding",encoding},{"sections",sections},{"values",values},{"deletions",deletions},{"warnings",QJsonArray::fromStringList(warnings)}};
}
QByteArray RegistryFile::read(const QString &path, QString *error) {
    const int fd=::open(QFile::encodeName(path).constData(),O_RDONLY|O_NONBLOCK|O_CLOEXEC);
    struct stat info{}; QFile file;
    if(fd<0 || ::fstat(fd,&info)!=0 || !S_ISREG(info.st_mode) || info.st_size>maxBytes){if(fd>=0)::close(fd);*error=QObject::tr("Choose a readable registry file no larger than 4 MiB.");return {};}
    if(!file.open(fd,QIODevice::ReadOnly,QFileDevice::AutoCloseHandle)){::close(fd);*error=QObject::tr("Choose a readable registry file no larger than 4 MiB.");return {};}
    const auto bytes=file.read(maxBytes+1);if(bytes.size()>maxBytes){*error=QObject::tr("Registry file exceeds 4 MiB.");return {};}
    error->clear();return bytes;
}
RegistryFile::Document RegistryFile::parse(const QByteArray &bytes, const std::atomic_bool *cancelled) {
    Document doc;
    if(bytes.size()>maxBytes){doc.error=QObject::tr("Registry file exceeds 4 MiB.");return doc;}
    auto data=bytes; auto encoding=QStringDecoder::Utf8;doc.encoding="UTF-8";
    if(data.startsWith(QByteArray::fromHex("fffe"))){encoding=QStringDecoder::Utf16LE;doc.encoding="UTF-16LE";data.remove(0,2);}
    else if(data.startsWith(QByteArray::fromHex("feff"))){encoding=QStringDecoder::Utf16BE;doc.encoding="UTF-16BE";data.remove(0,2);}
    else if(data.startsWith(QByteArray::fromHex("efbbbf")))data.remove(0,3);
    QStringDecoder decoder(encoding, QStringConverter::Flag::Stateless);doc.text=decoder(data);
    if(decoder.hasError() || (encoding!=QStringDecoder::Utf8 && data.size()%2) || doc.text.contains(QChar::Null)) {doc.error=QObject::tr("Registry input has invalid encoding or embedded NUL characters.");return doc;}
    doc.text.replace("\r\n","\n");
    if(doc.text.contains('\r')){doc.error=QObject::tr("Registry input uses unsupported line endings.");return doc;}
    const auto lines=doc.text.split('\n');
    if(lines.size()>100000){doc.error=QObject::tr("Registry input has too many lines.");return doc;}
    if(lines.isEmpty() || (lines.first()!="Windows Registry Editor Version 5.00" && lines.first()!="REGEDIT4")) {doc.error=QObject::tr("Expected a Windows Registry Editor Version 5.00 or REGEDIT4 header.");return doc;}
    if(lines.first()=="REGEDIT4") for(const auto c:doc.text)if(c.unicode()>127){doc.error=QObject::tr("Non-ASCII REGEDIT4 files require conversion to Unicode first.");return doc;}
    const QSet<QString> roots{"HKEY_CLASSES_ROOT","HKEY_CURRENT_USER","HKEY_LOCAL_MACHINE","HKEY_USERS","HKEY_CURRENT_CONFIG","HKEY_PERFORMANCE_DATA","HKEY_DYN_DATA"};
    QJsonObject section; QJsonArray values; QSet<QString> seenNodes;
    auto flush=[&]{if(!section.isEmpty()){section["values"]=values;doc.sections.append(section);section={};values={};}};
    auto fail=[&](int line,const QString &message){doc.error=QObject::tr("Line %1: %2").arg(line).arg(message);};
    auto warn=[&](int line,const QString &message){if(doc.warnings.size()<100)doc.warnings << QObject::tr("Line %1: %2").arg(line).arg(message);};
    for(int i=1;i<lines.size();++i){
        if(cancelled && cancelled->load()){doc.error=QObject::tr("Registry loading cancelled.");return doc;}
        const int lineNumber=i+1;
        auto line=lines[i].trimmed();
        if(line.size()>16384){fail(lineNumber,QObject::tr("Source line exceeds 16 KiB."));break;}
        if(line.isEmpty() || line.startsWith(';'))continue;
        if(line.startsWith('[')){
            const auto match=QRegularExpression("^\\[(.*)\\]\\s*(?:;.*)?$").match(line);
            if(!match.hasMatch()){fail(lineNumber,QObject::tr("Malformed registry key header."));break;}
            auto path=match.captured(1);const bool deleted=path.startsWith('-');if(deleted)path.remove(0,1);
            const auto parts=path.split('\\');
            if(parts.size()>64 || path.size()>4096 || !roots.contains(parts.value(0)) || parts.contains(QString())){fail(lineNumber,QObject::tr("Invalid registry root, path, or nesting depth."));break;}
            QString prefix;for(const auto &part:parts){prefix+=(prefix.isEmpty()?"":"\\")+part;seenNodes.insert(prefix.toCaseFolded());}
            if(seenNodes.size()>10000 || doc.sections.size()>=10000){fail(lineNumber,QObject::tr("Registry tree exceeds 10,000 nodes or sections."));break;}
            flush();section={{"path",path},{"delete",deleted},{"line",lineNumber}};if(deleted)++doc.deletions;continue;
        }
        if(section.isEmpty() || section["delete"].toBool()){fail(lineNumber,QObject::tr("Values must follow a non-deleted registry key."));break;}
        int position=0;QString name;bool defaultValue=line.startsWith('@');
        if(defaultValue)++position;
        else if(!quoted(line,&position,&name)){fail(lineNumber,QObject::tr("Expected a quoted value name or @ for the default value."));break;}
        while(character(line,position).isSpace())++position;
        if(character(line,position)!='='){fail(lineNumber,QObject::tr("Expected = after the value name."));break;}
        auto rhs=line.mid(position+1).trimmed();
        defaultValue = defaultValue || name.isEmpty();
        QJsonObject value{{"name",name},{"default",defaultValue},{"line",lineNumber},{"delete",false},{"truncated",false}};
        if(rhs.startsWith('"')){
            position=0;QString decoded;
            if(!quoted(rhs,&position,&decoded) || (!rhs.mid(position).trimmed().isEmpty() && !rhs.mid(position).trimmed().startsWith(';'))){fail(lineNumber,QObject::tr("Malformed quoted registry string."));break;}
            value["type"]="REG_SZ";value["data"]=decoded;value["preview"]=decoded.left(4096);value["truncated"]=decoded.size()>4096;
        }else{
            rhs=rhs.section(';',0,0).trimmed();
            if(rhs=="-"){value["delete"]=true;value["type"]="DELETE";value["data"]="";value["preview"]="";++doc.deletions;}
            else if(rhs.startsWith("dword:",Qt::CaseInsensitive)){
                const auto hex=rhs.mid(6);if(!QRegularExpression("^[0-9a-fA-F]{1,8}$").match(hex).hasMatch()){fail(lineNumber,QObject::tr("DWORD data must contain one to eight hexadecimal digits."));break;}
                const auto number=hex.toUInt(nullptr,16);value["type"]="REG_DWORD";value["data"]=QString::number(number);value["preview"]=QString::number(number)+" (0x"+QString::number(number,16).rightJustified(8,'0')+")";
            }else{
                while(rhs.endsWith('\\')){
                    rhs.chop(1);if(++i>=lines.size() || lines[i].trimmed().isEmpty()){fail(lineNumber,QObject::tr("Unfinished hexadecimal continuation."));break;}
                    if(lines[i].size()>16384){fail(i+1,QObject::tr("Source line exceeds 16 KiB."));break;}
                    rhs+=lines[i].trimmed();if(rhs.size()>1024*1024){fail(lineNumber,QObject::tr("Registry value exceeds the preview limits."));break;}
                }
                if(!doc.error.isEmpty())break;
                const auto match=QRegularExpression("^hex(?:\\(([0-9a-fA-F]{1,8})\\))?:(.*)$",QRegularExpression::CaseInsensitiveOption).match(rhs);
                if(!match.hasMatch()){fail(lineNumber,QObject::tr("Unsupported or malformed registry value syntax."));break;}
                const quint32 type=match.captured(1).isEmpty()?3:match.captured(1).toUInt(nullptr,16);QByteArray binary;const auto payload=match.captured(2).trimmed();
                if(!payload.isEmpty())for(const auto &byte:payload.split(',')){
                    const auto trimmed=byte.trimmed();if(!QRegularExpression("^[0-9a-fA-F]{2}$").match(trimmed).hasMatch()){fail(lineNumber,QObject::tr("Hexadecimal bytes must be two digits separated by commas."));break;}
                    binary.append(char(trimmed.toUInt(nullptr,16)));if(binary.size()>256*1024){fail(lineNumber,QObject::tr("Registry value exceeds the preview limits."));break;}
                }
                if(!doc.error.isEmpty())break;
                value["type"]=typeName(type);value["data"]=QString::fromLatin1(binary.toHex(','));value["byteCount"]=binary.size();value["preview"]=hexDisplay(binary);value["truncated"]=binary.size()>2048;
                if((type==4 || type==5) && binary.size()==4){const auto number=type==4?qFromLittleEndian<quint32>(binary.constData()):qFromBigEndian<quint32>(binary.constData());value["preview"]=QString::number(number);}
                else if(type==11 && binary.size()==8)value["preview"]=QString::number(qFromLittleEndian<quint64>(binary.constData()));
                else if(type==1 || type==2 || type==7){
                    QStringDecoder stringDecoder(QStringDecoder::Utf16LE, QStringConverter::Flag::Stateless);QString decoded=stringDecoder(binary);
                    const int terminator=type==7?4:2;
                    if(binary.size()%2 || stringDecoder.hasError() || !binary.endsWith(QByteArray(terminator,'\0')))warn(lineNumber,QObject::tr("String bytes have invalid Unicode or missing terminators; raw bytes are retained."));
                    else{while(decoded.endsWith(QChar::Null))decoded.chop(1);decoded.replace(QChar::Null,'\n');value["preview"]=decoded.left(4096);value["truncated"]=decoded.size()>4096;}
                }else if(((type==4 || type==5) && binary.size()!=4) || (type==11 && binary.size()!=8))warn(lineNumber,QObject::tr("Numeric byte count does not match its registry type; raw bytes are retained."));
            }
        }
        values.append(value);if(++doc.values>20000){fail(lineNumber,QObject::tr("Registry input exceeds 20,000 values."));break;}
    }
    flush();return doc;
}
