#include "data.h"
#include <QFile>
#include <QDir>
#include <QTextStream>
#include <cmath>
#include <stdexcept>

void ensure(bool ok, const QString &msg) {
    if (!ok) throw std::runtime_error(msg.toStdString());
}

static QStringList tokens(const QString &file) {
    QFile f(file);
    ensure(f.open(QFile::ReadOnly), "无法打开 " + file);
    QStringList result;
    while (!f.atEnd())
        result += QString::fromUtf8(f.readLine()).section('#',0,0).simplified().split(' ',Qt::SkipEmptyParts);
    return result;
}

Model Model::read(const QString &dir) {
    const auto t = tokens(dir + "/2D_model.txt");
    const auto f = tokens(dir + "/f.poly");
    const QString error = "请使用 lowblock 平地单矩形模板和 MT 频率文件";
    ensure(t.size()==24 && t[0]=="0" && t[1]=="LINE" && t[5]=="0" &&
           t[6]=="1" && t[8]=="1" && t[9]=="4" && t[10]=="1",error);
    auto num = [&](int i) {
        bool ok;
        double n = t[i].toDouble(&ok);
        ensure(ok && std::isfinite(n),error);
        return n;
    };
    Model m{};
    m.stations=t[2].toInt(); m.start=num(3); m.spacing=num(4);
    m.background=num(7); m.resistivity=num(11);
    // Header is followed by four triples: vertex ID, x, z.
    m.center=(num(13)+num(19))/2; m.width=num(19)-num(13);
    m.depth=-num(14); m.thickness=-num(17)-m.depth;
    ensure(m.stations>=2 && m.stations<=10000 && m.spacing>0 &&
           m.background>0 && m.resistivity>0 && m.width>0 && m.depth>0 && m.thickness>0 &&
           num(13)==num(16) && num(19)==num(22) && num(14)==num(23) && num(17)==num(20),error);
    ensure(f.size()>=4 && f[0].toInt()==f.size()-2 && f.last()=="0",error);
    for(int i=1;i<f.size()-1;++i) {
        double hz=f[i].toDouble();
        ensure(std::isfinite(hz) && hz>0 && (m.hz.isEmpty() || hz>m.hz.last()),error);
        m.hz.append(hz);
    }
    return m;
}

QString Model::description() const {
    return QString("顶深 %1 m · %2 × %3 m · %4 Ω·m").arg(depth).arg(width).arg(thickness).arg(resistivity);
}

QByteArray Model::input() const {
    QByteArray result;
    QTextStream out(&result,QIODevice::WriteOnly);
    out.setRealNumberPrecision(17);
    out << "0\nLINE " << stations << ' ' << start << ' ' << spacing << " 0\n1\n"
        << background << "\n1\n4\n1 " << resistivity << "\n1 " << left() << ' ' << -depth
        << "\n2 " << left() << ' ' << -bottom() << "\n3 " << right() << ' ' << -bottom()
        << "\n4 " << right() << ' ' << -depth << '\n';
    out.flush();
    return result;
}

void Model::write(const QString &dir) const {
    ensure(QDir().mkpath(dir),"无法创建目录 " + dir);
    auto save=[&](const QString &name,const QByteArray &s) {
        QFile file(dir+'/'+name);
        ensure(file.open(QFile::WriteOnly) && file.write(s)==s.size() && file.flush(),"无法写入 "+file.fileName());
    };
    save("2D_model.txt",input());
    QByteArray freq=QByteArray::number(hz.size())+'\n';
    for(double f:hz) freq+=QByteArray::number(f,'g',17)+' ';
    save("f.poly",freq+"\n0\n");
}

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

Responses readResponses(const QString &csv,const Model &m) {
    QFile file(csv);
    const QString err="正演数据缺失、重复或与模型不符 "+csv;
    ensure(file.open(QFile::ReadOnly) &&
           file.readLine().trimmed()=="frequency_Hz,station,x_m,z_m,mode,rho_ohm_m,phase_deg",err);
    Responses out(m.stations,QVector<Pair>(m.hz.size()));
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
        int station=fields[1].toInt()-1;
        int f=m.hz.indexOf(value(0));
        ensure(f>=0 && station>=0 && station<m.stations &&
               std::abs(value(2)-m.x(station))<1e-4 && std::abs(value(3))<1e-4 &&
               (fields[4]=="TE" || fields[4]=="TM"),err);
        auto &v=out[station][f][fields[4]=="TM"];
        ensure(v.rho==0 && value(5)>0,err);
        v={value(5),value(6)};
        ++count;
    }
    ensure(count==2*m.stations*m.hz.size(),err);
    return out;
}
