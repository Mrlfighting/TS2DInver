// 编辑器的表格输入层。读取 XLSX 工作表或分隔文本，保留行列供用户选择。物理量和几何校验交给编辑器与 Model。
#include "tables.h"
#include "data.h"
#include <QtCore/private/qzipreader_p.h>
#include <QXmlStreamReader>
#include <QDir>
#include <QHash>
#include <cmath>

namespace {
// Read selected OOXML members in memory. No extraction, links or formula evaluation.
QByteArray member(QZipReader &zip,const QString &name,bool optional=false) {
    for(const auto &part:zip.fileInfoList()) if(part.filePath==name) {
        ensure(part.isFile && part.size>=0 && part.size<=32*1024*1024,"工作表过大或格式不支持");
        auto bytes=zip.fileData(name);
        ensure(bytes.size()==part.size,"工作表解压失败");
        return bytes;
    }
    ensure(optional,"Excel 缺少 "+name);
    return {};
}
template<class F> void elements(const QByteArray &bytes,F fn) {
    QXmlStreamReader xml(bytes);
    while(!xml.atEnd()) {
        auto type=xml.readNext();
        ensure(type!=QXmlStreamReader::DTD,"表格不支持外部文档声明");
        if(xml.isStartElement()) fn(xml);
    }
    ensure(!xml.hasError(),"Excel XML 错误 "+xml.errorString());
}
QString attr(QXmlStreamReader &xml,QString key) {
    for(auto a:xml.attributes()) if(a.name()==key) return a.value().toString();
    return {};
}
}
QVector<Sheet> sheets(const QString &file) {
    QZipReader zip(file);
    QHash<QString,QString> entries;
    elements(member(zip,"xl/_rels/workbook.xml.rels"),[&](auto &x){
        if(x.name()!=u"Relationship" || !attr(x,"Type").endsWith("/worksheet")) return;
        QString target=attr(x,"Target");
        target=QDir::cleanPath(target.startsWith('/')?target.mid(1):"xl/"+target);
        if(target.startsWith("xl/worksheets/")) entries.insert(attr(x,"Id"),target);
    });
    QVector<Sheet> result;
    elements(member(zip,"xl/workbook.xml"),[&](auto &x){
        if(x.name()==u"sheet" && entries.contains(attr(x,"id")))
            result.append(Sheet{attr(x,"name"),entries.value(attr(x,"id"))});
    });
    ensure(!result.empty(),"未找到可读的 .xlsx 工作表");
    return result;
}

Table loadSheet(const QString &file,const QString &entry) {
    QZipReader zip(file);
    QStringList strings;
    auto shared=member(zip,"xl/sharedStrings.xml",true);
    if(!shared.isEmpty()) elements(shared,[&](auto &x){
        if(x.name()==u"si") strings<<x.readElementText(QXmlStreamReader::IncludeChildElements);
    });
    Table result;
    int column=0,cells=0;
    elements(member(zip,entry),[&](auto &x){
        if(x.name()==u"row") {result.append(QStringList{});column=0;}
        if(x.name()!=u"c") return;
        QString ref=attr(x,"r"),type=attr(x,"t");
        int col=0;
        for(QChar c:ref) {
            if(c<'A' || c>'Z') break;
            col=26*col+c.unicode()-'A'+1;
            ensure(col<=16384,"列号无效");
        }
        if(!col) col=column+1;
        column=col;
        ensure(!result.isEmpty() && result.size()<=100000 && (cells+=qMax(0,col-int(result.last().size())))<=1500000,
               "表格过大，请只保留测点或频率数据");
        QString v;
        while(x.readNextStartElement()) {
            if(x.name()==u"v" || x.name()==u"is") v=x.readElementText(QXmlStreamReader::IncludeChildElements);
            else x.skipCurrentElement();
        }
        if(type=="s") {
            bool ok;
            int i=v.toInt(&ok);
            ensure(ok && i>=0 && i<strings.size(),"Excel 字符串索引错误");
            v=strings[i];
        }
        if(type=="e") v="#ERROR";
        while(result.last().size()<col) result.last()<<QString();
        result.last()[col-1]=v.trimmed();
    });
    ensure(!result.empty(),"空工作表");
    return result;
}

Table delimited(QString text) {
    Table rows;
    for(auto line:text.split('\n')) {
        if(line.endsWith('\r')) line.chop(1);
        if(line.trimmed().isEmpty() || line.trimmed().startsWith('#') || line.trimmed().startsWith('!')) continue;
        QChar sep=line.contains('\t')?'\t':line.contains(',')?',':line.contains(';')?';':' ';
        QStringList fields;
        QString word; bool quoted=false;
        for(int i=0;i<line.size();++i) {
            QChar c=line[i];
            if(c=='"') {
                if(quoted && i+1<line.size() && line[i+1]=='"') {word+='"'; ++i;}
                else quoted=!quoted;
            } else if(!quoted && c==sep) {
                if(sep!=' ' || !word.isEmpty()) fields<<word.trimmed();
                word.clear();
            } else word+=c;
        }
        ensure(!quoted,"表格引号未闭合");
        if(sep!=' ' || !word.isEmpty()) fields<<word.trimmed();
        rows<<fields;
    }
    ensure(!rows.isEmpty(),"没有可用数据");
    return rows;
}

QVector<double> logarithmic(double start,double end,int count) {
    ensure(count>=2 && count<=100000 && start>0 && start<end,"检查起止频率和频率数");
    QVector<double> hz;
    for(int i=0;i<count;++i) hz<<start*std::pow(end/start,double(i)/(count-1));
    hz.first()=start;hz.last()=end;
    return hz;
}
