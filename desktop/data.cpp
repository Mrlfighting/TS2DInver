#include "data.h"
#include <QFile>
#include <QDir>
#include <QTextStream>
#include <cmath>
#include <stdexcept>

void ensure(bool ok, const QString &msg) {
    if (!ok) throw std::runtime_error(msg.toStdString());
}

// 解析配套的 .node 和 .ele，按节点编号建立绘图坐标与三角形连接关系。
Mesh Mesh::read(const QString &stem) {
    Mesh mesh;
    auto table=[&](QString suffix, int dim, auto row) {
        QFile file(stem+suffix);
        QString err="网格文件无效或不完整 "+file.fileName();
        ensure(file.open(QFile::ReadOnly),err);
        QTextStream in(&file);
        int count=0,d=0,att=0,marker=0;
        in>>count>>d>>att;
        if(dim==2) in>>marker;
        ensure(in.status()==QTextStream::Ok && count>0 && count<10000000 &&
               d==dim && att>=0 && att<=32 && marker>=0 && marker<=1,err);
        QVector<bool> seen(count+1,false);
        if(dim==2) mesh.nodes.resize(count+1);
        else mesh.cells.reserve(count);
        for(int i=0;i<count;++i) {
            int id=0;
            in>>id;
            ensure(id>=1 && id<=count && !seen[id],err);
            seen[id]=true;
            row(in,id,err);
            for(int j=0;j<att+marker;++j) { double v; in>>v; }
            ensure(in.status()==QTextStream::Ok,err);
        }
    };
    table(".node",2,[&](QTextStream &in,int id,const QString &err) {
        double x=0,z=0; in>>x>>z;
        ensure(std::isfinite(x)&&std::isfinite(z),err);
        mesh.nodes[id]={x,-z};
    });
    table(".ele",3,[&](QTextStream &in,int,const QString &err) {
        std::array<int,3> cell{};
        for(int &p:cell) { in>>p; ensure(p>0 && p<mesh.nodes.size(),err); }
        mesh.cells.append(cell);
    });
    return mesh;
}

// 将独立正演 CSV 与模型的测点、频率逐项核对，按测点和频率组织 TE、TM 对，供曲线和拟断面共用。
Responses readResponses(const QString &csv,const Model &m) {
    QFile file(csv);
    const QString err="正演数据缺失、重复或与模型不符 "+csv;
    ensure(file.open(QFile::ReadOnly) &&
           file.readLine().trimmed()=="frequency_Hz,station,x_m,z_m,mode,rho_ohm_m,phase_deg",err);
    Responses out(m.xs.size(),QVector<Pair>(m.hz.size()));
    QHash<double,int> byFrequency;
    for(int i=0;i<m.hz.size();++i) byFrequency.insert(m.hz[i],i);
    int count=0;
    while(!file.atEnd()) {
        auto fields=file.readLine().trimmed().split(',');
        ensure(fields.size()==7,err);
        auto value=[&](int i) {
            bool ok;
            double x=fields[i].toDouble(&ok);
            ensure(ok && std::isfinite(x),err);
            return x;
        };
        int station=fields[1].toInt();
        ensure(station>=1,err);
        --station;
        int f=byFrequency.value(value(0),-1);
        ensure(f>=0 && station>=0 && station<m.xs.size() &&
               std::abs(value(2)-m.xs[station])<1e-4+std::abs(m.xs[station])*1.e-7 && std::abs(value(3)-m.elevation)<1e-4 &&
               (fields[4]=="TE" || fields[4]=="TM"),err);
        auto &v=out[station][f][fields[4]=="TM"];
        ensure(v.rho==0 && value(5)>0,err);
        v={value(5),value(6)};
        ++count;
    }
    ensure(count==2*m.xs.size()*m.hz.size(),err);
    return out;
}
