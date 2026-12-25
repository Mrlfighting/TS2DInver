#include "legacy.h"
#include <QDir>
#include <QFile>
#include <QSet>
#include <QTextStream>
#include <cmath>

QByteArray readFile(const QString &path) {
    QFile f(path);
    ensure(f.open(QFile::ReadOnly),"无法读取 "+path);
    ensure(f.size()<=64*1024*1024,"文件过大 "+path);
    auto result=f.readAll();
    ensure(f.error()==QFile::NoError,"读取失败 "+path);
    return result;
}

void saveFile(const QString &path,const QByteArray &bytes) {
    QFile f(path);
    ensure(f.open(QFile::WriteOnly|QFile::NewOnly) && f.write(bytes)==bytes.size() && f.flush(),
           "写入失败或文件已存在 "+path);
}

namespace {
struct Records {
    QVector<QStringList> rows;
    int row=0;
    QString source;
    explicit Records(QString path):source(path) {
        for(auto line:QString::fromUtf8(readFile(path)).split('\n')) {
            auto parts=line.section('#',0,0).section('!',0,0).replace(',',' ').simplified().split(' ',Qt::SkipEmptyParts);
            if(!parts.empty()) rows.append(parts);
        }
    }
    QStringList take(int n) {
        ensure(row<rows.size() && rows[row].size()==n,source+QString(" 的第 %1 条数据格式错误").arg(row+1));
        return rows[row++];
    }
    int count(int low=0) {
        bool ok;
        auto n=take(1).first().toInt(&ok);
        ensure(ok && n>=low && n<=100000,"无效数量 "+source);
        return n;
    }
    QStringList list(int n) {
        QStringList result;
        while(result.size()<n && row<rows.size()) result+=rows[row++];
        ensure(result.size()==n,"数量与数据不符 "+source);
        return result;
    }
    int columns() const { return row<rows.size()?rows[row].size():0; }
};
double num(QString s) {
    bool ok;
    double val=s.toDouble(&ok);
    ensure(ok && std::isfinite(val),"无效数值 "+s);
    return val;
}
}

QVector<double> frequencies(const QString &path) {
    Records r(path);
    QVector<double> hz;
    for(auto v:r.list(r.count(1))) hz.append(num(v));
    ensure(r.count()==0 && r.row==r.rows.size(),"本阶段仅支持位移电流关闭的 MT 文件");
    return hz;
}

QString Body::name() const {
    switch(kind) {
    case Circle:return "圆形";
    case Ellipse:return "椭圆";
    case Rectangle:return "矩形";
    default:return vertices.size()==3?"三角形":"凸多边形";
    }
}

QPolygonF Body::outline() const {
    if(kind==Polygon) return vertices;
    if(kind==Rectangle) {
        double l=center-width/2,r=center+width/2;
        return {{l,depth},{l,depth+height},{r,depth+height},{r,depth}};
    }
    // Positive depth points down, whereas the input rotation uses positive z up.
    QPolygonF points;
    constexpr double pi=3.141592653589793;
    double a=angle*pi/180;
    for(int i=0;i<40;++i) {
        double t=2*pi*i/40, x=width*std::cos(t), z=-(kind==Circle?width:height)*std::sin(t);
        points<<QPointF(center+x*std::cos(a)-z*std::sin(a),depth-x*std::sin(a)-z*std::cos(a));
    }
    return points;
}
Body Body::polygon(QPolygonF points,double rho) {
    Body b;
    b.rho=rho;
    auto box=points.boundingRect();
    if(points.size()==4 && box.width()>0 && box.height()>0 &&
       points.contains(box.topLeft()) && points.contains(box.bottomLeft()) &&
       points.contains(box.topRight()) && points.contains(box.bottomRight()) &&
       (points[0].x()==points[1].x() || points[0].y()==points[1].y()) &&
       (points[1].x()==points[2].x() || points[1].y()==points[2].y())) {
        b.center=box.center().x(); b.depth=box.top(); b.width=box.width(); b.height=box.height();
    } else {b.kind=Polygon; b.vertices=points;}
    return b;
}

// 统一处理参数模型和历史 .poly。历史分区的读取和回写交给 Legacy，保留原有节点及区域编号。
Model Model::open(const QString &path) {
    QFileInfo info(path);
    if(info.isDir()) {
        if(QFile::exists(path+"/2D_model.txt")) return read(path);
        if(QFile::exists(path+"/2D_model.poly")) return Legacy::read(path+"/2D_model.poly");
        if(QFile::exists(path+"/lowblock.poly")) return Legacy::read(path+"/lowblock.poly");
        if(QFile::exists(path+"/input")) return open(path+"/input");
        return read(path);
    }
    if(info.fileName().compare("2D_model.txt",Qt::CaseInsensitive)==0) return read(info.absolutePath());
    return Legacy::read(path);
}

void Model::readMethod(const QString &dir) {
    const auto path=dir+"/ts2d-method.txt";
    if(!QFile::exists(path)) return;
    auto saved=readFile(path).trimmed();
    ensure(saved=="MT" || saved=="AMT","不支持的测量方法");
    method=saved=="AMT"?Method::AMT:Method::MT;
}

Model Model::read(const QString &dir) {
    Model m;
    m.readMethod(dir);
    m.layers.clear();
    auto freq=dir+"/f.poly";
    m.hz=frequencies(QFile::exists(freq)?freq:dir+"/frequency.txt");
    Records in(dir+"/2D_model.txt");
    ensure(in.count()==0,"仅支持平地模型，起伏地形尚未验证");
    if(in.columns()==5) {
        auto line=in.take(5);
        int n=line[1].toInt();
        double start=num(line[2]),spacing=num(line[3]);
        ensure(line[0]=="LINE" && n>=2 && n<=100000 && spacing>0,"LINE 测线参数有误");
        for(int j=0;j<n;++j) m.xs.append(start+j*spacing);
        m.elevation=num(line[4]);
    } else {
        int n=in.count(2);
        for(int j=0;j<n;++j) {
            auto row=in.take(3);
            double z=num(row[2]);
            if(j==0) m.elevation=z;
            ensure(m.elevation==z,"测点高程不同，原始高程未修改");
            m.xs.append(num(row[1]));
        }
    }
    int nl=in.count(1);
    if(nl==1) m.layers.append(Layer{num(in.take(1)[0]),0});
    else for(int i=0;i<nl;++i) {
        auto line=in.take(3);
        m.layers.append(Layer{num(line[1]),num(line[2])+(i==0?m.elevation:0)});
    }
    for(auto code:in.list(in.count())) {
        int type=code.toInt();
        ensure(type>=1 && type<=10000,"异常体类型无效");
        Body b;
        b.rho=num(in.take(2)[1]);
        if(type<=2) {
            auto a=in.take(type==1 && in.columns()==3?3:5);
            b.kind=type==1?Body::Circle:Body::Ellipse;
            b.center=num(a[0]); b.depth=m.elevation-num(a[1]);
            b.width=num(a[2]); b.height=type==1?b.width:num(a[3]);
            b.angle=type==1?0:num(a[4]);
        } else {
            QPolygonF pts;
            for(int j=0;j<type;++j) {
                auto a=in.take(3);
                pts<<QPointF(num(a[1]),m.elevation-num(a[2]));
            }
            b=Body::polygon(pts,b.rho);
        }
        m.bodies<<b;
    }
    ensure(in.row==in.rows.size(),"模型文件存在多余的数据行");
    m.mesh.read(dir,m.regionCount());
    auto err=m.problem(); ensure(err.isEmpty(),err);
    return m;
}

QString Model::description() const {
    if(preserve && !legacy->editable) return "保留原始边界与区域编号";
    if(bodies.size()==1 && bodies.front().kind==Body::Rectangle) {
        const auto &b=bodies.front();
        return QString("顶深 %1 m · %2 × %3 m · %4 Ω·m").arg(b.depth).arg(b.width).arg(b.height).arg(b.rho);
    }
    return QString("%1 层 · %2 个异常体 · %3 个测点").arg(layers.size()).arg(bodies.size()).arg(xs.size());
}

// 编辑器和任务启动共用的模型校验。空字符串表示通过，其他返回值可直接显示给用户。
QString Model::problem() const {
    if(xs.size()<2 || xs.size()>100000 || !std::isfinite(float(elevation))) return "请设置至少两个有效测点";
    for(int i=0;i<xs.size();++i)
        if(!std::isfinite(float(xs[i])) || (i && float(xs[i])-float(xs[i-1])<.0001f))
            return "测点 x 须从小到大排列，间距至少 0.0001 m";
    if(hz.isEmpty()) return "至少需要一个频率";
    QSet<double> seen;
    for(auto f:hz) {
        if(!(float(f)>0) || !std::isfinite(float(f)) || seen.contains(f)) return "频率应为互不重复的正数";
        seen.insert(f);
    }
    if(layers.empty() || layers.last().thickness!=0) return "最下层厚度需为 0（半空间）";
    QVector<double> interfaces;
    double depth=0;
    for(int i=0;i<layers.size();++i) {
        if(!(float(layers[i].rho)>0) || !std::isfinite(float(layers[i].rho))) return "电阻率应为有限正数";
        if(i+1==layers.size()) break;
        if(!(layers[i].thickness>0) || !std::isfinite(float(layers[i].thickness)) || (!i && layers[i].thickness<=elevation))
            return "地层厚度必须大于零，第一层界面必须在 z = 0 以下";
        interfaces<< (depth+=layers[i].thickness);
    }
    QVector<QPolygonF> outlines;
    for(const auto &b:bodies) {
        auto pts=b.outline();
        if(!(b.rho>0) || pts.size()<3 || b.width<=0 || b.height<=0) return "检查异常体尺寸及电阻率";
        for(auto p:pts) if(!std::isfinite(float(p.x())) || !std::isfinite(float(p.y())) ||
                          std::abs(p.x())>=2147483648. || std::abs(elevation-p.y())>=2147483648.)
            return "顶点坐标超出生成器可用范围";
        auto box=pts.boundingRect();
        if(box.top()<=0) return "异常体须完全位于地表以下";
        for(double d:interfaces) if(d>=box.top() && d<=box.bottom()) return "异常体不能接触或跨越地层界面";
        if(b.kind==Body::Polygon || b.kind==Body::Rectangle) {
            if(pts.size()>1000) return "顶点数过多";
            int side=0;
            for(int i=0;i<pts.size();++i) {
                auto p=pts[i],v=pts[(i+1)%pts.size()]-p;
                if(!preserve && (p.x()!=std::round(p.x()) || elevation-p.y()!=std::round(elevation-p.y())))
                    return "生成器要求多边形顶点 x、z 为整米，请检查中心、宽度和深度";
                for(int j=0;j<pts.size();++j) if(j!=i && j!=(i+1)%pts.size()) {
                    auto u=pts[j]-p;
                    double cross=v.x()*u.y()-v.y()*u.x();
                    if(!cross || cross*side<0) return "请按边界顺序输入凸多边形，避免重复或共线顶点";
                    side=cross>0?1:-1;
                }
            }
        }
        for(const auto &other:outlines) if(other.intersects(pts)) return "异常体不能相交或相互包含";
        outlines.append(pts);
    }
    return preserve?legacy->problem(*this):QString();
}

// 序列化模型参数，供建模程序和任务匹配使用。geometryOnly 用于判断改动物性后能否复用几何。
QByteArray Model::input(bool geometryOnly) const {
    QByteArray result;
    QTextStream out(&result,QIODevice::WriteOnly);
    out.setRealNumberPrecision(17);
    out<<"0\n"<<xs.size()<<'\n';
    for(int i=0;i<xs.size();++i) out<<i+1<<' '<<xs[i]<<' '<<elevation<<'\n';
    out<<layers.size()<<'\n';
    for(int i=0;i<layers.size();++i) {
        auto layer=layers[i];
        if(layers.size()>1) out<<i+1<<' ';
        out<<(geometryOnly?1.:layer.rho);
        if(layers.size()>1) out<<' '<<layer.thickness-(i==0?elevation:0);
        out<<'\n';
    }
    out<<bodies.size()<<'\n';
    for(const auto &b:bodies) out<<(b.kind==Body::Circle?1:b.kind==Body::Ellipse?2:b.outline().size())<<' ';
    out<<'\n';
    for(int i=0;i<bodies.size();++i) {
        const auto &b=bodies[i];
        out<<i+1<<' '<<(geometryOnly?1.:b.rho)<<'\n';
        if(b.kind==Body::Circle || b.kind==Body::Ellipse) {
            out<<b.center<<' '<<elevation-b.depth<<' '<<b.width;
            if(b.kind==Body::Ellipse) out<<' '<<b.height<<' '<<b.angle;
            out<<'\n';
        } else {
            int j=0;
            for(auto pt:b.outline()) out<<++j<<' '<<pt.x()<<' '<<elevation-pt.y()<<'\n';
        }
    }
    out.flush();return result;
}
bool Model::sameGeometry(const Model &other) const {
    return preserve==other.preserve && (!preserve || legacy==other.legacy) && mesh==other.mesh &&
           input(true)==other.input(true);
}
QByteArray Model::frequencyFile() const {
    QByteArray f="# MT\n# count\n"+QByteArray::number(hz.size())+"\n# frequencies\n";
    for(double v:hz) f+=QByteArray::number(v,'g',17)+' ';
    return f+"\n# displacement\n0\n";
}
int Model::regionCount() const {
    return preserve?legacy->regions.size():3*layers.size()+bodies.size();
}

// 单独校验内部范围，允许在移动测点或改动地层后重新打开设置修正范围。
QString Model::coreProblem() const {
    if(!mesh.core && !mesh.domain && !mesh.stencil) return {};
    auto core=mesh.core;
    if(preserve && !core) core=legacy->originalCore;
    if(mesh.domain) {
        const auto &d=*mesh.domain;
        if(!(d.left<d.right && d.depth>0 && d.air>0) || !std::isfinite(float(d.left)) ||
           !std::isfinite(float(d.right)) || !std::isfinite(float(d.depth)) || !std::isfinite(float(d.air)))
            return "请检查外围左右边界，地下深度和空气层高度均须为正数";
        if(preserve && !legacy->originalDomain) return "无法安全移动该文件的外围边界";
        if(core && (d.left>=core->left || d.right<=core->right || d.depth<=core->depth))
            return "外围左右边界和底边须在内部加密区之外";
    }
    if(mesh.stencil) {
        const double step=*mesh.stencil;
        if(!(step>0) || !std::isfinite(float(3*step)) || !(float(step)>0))
            return "测点辅助节点间距必须是有限正数";
        if(preserve && (!legacy->originalCore || legacy->stationNodes.isEmpty()))
            return "无法在该旧模型中安全移动测点辅助节点";
        if(core && 3*step>=core->depth) return "第三个辅助节点必须位于内部加密区底边以上";
        if(layers.size()>1 && 3*step>=layers.front().thickness) return "测点辅助节点不能接触或穿过第一层界面";
        for(const auto &body:bodies) {
            const auto rect=body.outline().boundingRect();
            auto x=std::lower_bound(xs.begin(),xs.end(),rect.left());
            if(x!=xs.end() && *x<=rect.right() && 3*step>=rect.top())
                return "测点辅助节点不能进入下方异常体的深度范围";
        }
    }
    if(!core) return {};
    const auto &b=*core;
    if(!(b.left<b.right && b.depth>0) || !std::isfinite(float(b.left)) ||
       !std::isfinite(float(b.right)) || !std::isfinite(float(b.depth)))
        return "内部加密区要求左边界小于右边界，底部深度为正数";
    if(xs.isEmpty() || b.left>=xs.first() || b.right<=xs.last())
        return "内部加密区左右边界须位于最外侧测点之外";
    double depth=0;
    for(auto layer:layers) depth+=layer.thickness;
    if(b.depth<=depth) return "内部加密区底部须低于最深地层界面";
    for(const auto &body:bodies) {
        auto rect=body.outline().boundingRect();
        if(b.left>=rect.left() || b.right<=rect.right() || b.depth<=rect.bottom())
            return "内部加密区须完整包围所有异常体，边界不能相接";
    }
    return preserve?legacy->coreProblem(b,mesh):QString();
}

QByteArray MeshSettings::bytes() const {
    QByteArray out=QByteArray::number(grade)+" "+QByteArray::number(areas.size())+'\n';
    for(int i=0;i<areas.size();++i)
        out+=QByteArray::number(i+1)+" "+QByteArray::number(areas[i][0],'g',17)+" "+
             QByteArray::number(areas[i][1],'g',17)+'\n';
    if(core) out+="CORE "+QByteArray::number(core->left,'g',17)+" "+
                  QByteArray::number(core->right,'g',17)+" "+QByteArray::number(core->depth,'g',17)+'\n';
    if(domain) out+="DOMAIN "+QByteArray::number(domain->left,'g',17)+" "+
        QByteArray::number(domain->right,'g',17)+" "+QByteArray::number(domain->depth,'g',17)+" "+
        QByteArray::number(domain->air,'g',17)+'\n';
    if(stencil) out+="STENCIL "+QByteArray::number(*stencil,'g',17)+'\n';
    return out;
}

void MeshSettings::read(const QString &dir,int regions) {
    const QString file=dir+"/ts2d-mesh.txt";
    if(!QFile::exists(file)) return;
    Records in(file);
    auto h=in.take(2);
    bool a=false,b=false;
    grade=h[0].toInt(&a);
    int count=h[1].toInt(&b);
    ensure(a && grade>=-1 && grade<=1 && b && (count==0 || count==regions),"网格设置与当前分区不匹配");
    areas.clear();
    for(int i=0;i<count;++i) {
        auto row=in.take(3);
        const double inv=num(row[1]),fwd=num(row[2]);
        ensure(row[0].toInt()==i+1 && inv>0 && fwd>0,"网格区域编号或面积无效");
        areas.append({inv,fwd});
    }
    core.reset();domain.reset();stencil.reset();
    while(in.row<in.rows.size()) {
        auto row=in.take(in.columns());
        if(row.size()==4 && row[0]=="CORE" && !core)
            core=CoreBounds{num(row[1]),num(row[2]),num(row[3])};
        else if(row.size()==5 && row[0]=="DOMAIN" && !domain)
            domain=DomainBounds{num(row[1]),num(row[2]),num(row[3]),num(row[4])};
        else if(row.size()==2 && row[0]=="STENCIL" && !stencil) stencil=num(row[1]);
        else ensure(false,"未知、重复或格式有误的网格设置 "+row.join(' '));
    }
}

void Model::write(const QString &dir,bool snapshot) const {
    auto err=problem(); ensure(err.isEmpty(),err);
    err=coreProblem(); ensure(err.isEmpty(),err);
    ensure(mesh.areas.isEmpty() || mesh.areas.size()==regionCount(),"分区已变化，请重新设置网格面积");
    ensure(QDir().mkpath(dir),"无法创建目录 "+dir);
    // AMT uses the same MT equations. Only the desktop needs this label.
    if(method==Method::AMT) saveFile(dir+"/ts2d-method.txt","AMT\n");
    // 项目和任务快照保留原分区及覆盖值，以便重开后能恢复原面积。独立导出的 .poly 直接带上实际约束。
    if(!mesh.empty() && (!preserve || snapshot)) saveFile(dir+"/ts2d-mesh.txt",mesh.bytes());
    if(preserve) { legacy->write(*this,dir,!snapshot);return; }
    saveFile(dir+"/2D_model.txt",input());
    saveFile(dir+"/f.poly",frequencyFile());
}
