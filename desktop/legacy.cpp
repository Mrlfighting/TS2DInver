#include "legacy.h"
#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace {
QStringList fields(QString line) {
    return line.section('#',0,0).simplified().split(' ',Qt::SkipEmptyParts);
}
double number(const QString &s) {
    bool ok=false;
    double v=s.toDouble(&ok);
    ensure(ok && std::isfinite(v),"旧模型含无效数值 "+s);
    return v;
}
QPointF position(const QStringList &row,double ground) {
    return {number(row[1]),ground-number(row[2])};
}
QString format(double v) { return QString::number(v,'g',17); }
}

// 解析已有 Triangle 模型，保留源文件内容及节点、区域的行号映射。只有能识别的几何才开放对应编辑项。
Model Legacy::read(const QString &path) {
    auto ptr=std::make_shared<Legacy>();
    auto &old=*ptr;
    old.source=QFileInfo(path).absolutePath();
    auto &m=old.original;
    m.readMethod(old.source);
    old.files["2D_model.poly"]=readFile(path);
    for(QString name:{"model_attribute.poly","model_refinement.poly","frequency.txt","inversion_settings.txt"})
        old.files[name]=readFile(old.source+"/"+name);
    m.hz=frequencies(old.source+"/frequency.txt");
    auto table=[&](const QString &file) {
        QVector<QStringList> rows;
        for(auto s:QString::fromUtf8(old.files[file]).split('\n')) {
            auto parts=fields(s);
            if(!parts.isEmpty()) rows<<parts;
        }
        return rows;
    };
    auto settings=table("inversion_settings.txt");
    ensure(settings.size()>=3 && settings[0][0]=="MT" && settings[1][0]=="TEM",
           "本阶段旧文件计算支持 MT、双极化 TEM");
    auto attr=table("model_attribute.poly"), refinement=table("model_refinement.poly");
    old.records=QString::fromUtf8(old.files["2D_model.poly"]).split('\n');
    int k=0;
    auto row=[&](int min) {
        while(k<old.records.size() && fields(old.records[k]).isEmpty()) ++k;
        ensure(k<old.records.size(),"模型文件不完整");
        auto values=fields(old.records[k++]);
        ensure(values.size()>=min,QString("模型文件第 %1 行缺少字段").arg(k));
        return values;
    };
    auto header=row(4);
    int n=header[0].toInt();
    ensure(n>0 && n<=1000000 && header[1]=="2" && header[2]=="0" && header[3]=="1",
           "需要包含测点标记的二维 .poly 文件");
    QVector<QPointF> pts;
    for(int i=0;i<n;++i) {
        auto rec=row(4);
        ensure(rec[0].toInt()==i+1,"节点编号需从 1 连续排列");
        old.pointLines<<k-1;old.points<<rec;
        if(rec[3]=="99") {
            if(m.xs.empty()) m.elevation=number(rec[2]);
            ensure(m.elevation==number(rec[2]),"起伏地形不在当前范围");
            m.xs<<number(rec[1]);
        }
    }
    ensure(m.xs.size()>=2,"未发现足够的 99 号测点");
    for(auto &p:old.points) pts<<position(p,m.elevation);
    QVector<QVector<int>> graph(n);
    QMap<double,QSet<int>> horizontal;
    double xmin=pts[0].x(),xmax=xmin,base=0;
    for(auto p:pts) {
        xmin=qMin(xmin,p.x()); xmax=qMax(xmax,p.x()); base=qMax(base,p.y());
    }
    bool simple=true;
    int segments=row(2)[0].toInt();
    ensure(segments>0,"缺少边界");
    for(int i=0;i<segments;++i) {
        auto e=row(3);
        int a=e[1].toInt(),b=e[2].toInt();
        ensure(a>0 && a<=n && b>0 && b<=n && a!=b,"线段端点编号无效");
        --a;--b;
        graph[a]<<b;graph[b]<<a;
        old.edges.append(QLineF(pts[a],pts[b]));
        if(pts[a].y()==pts[b].y() && pts[a].y()>0 && pts[a].y()<base)
            horizontal[pts[a].y()]<<a<<b;
    }
    int holes=row(1)[0].toInt();
    for(int i=0;i<holes;++i) {row(3);simple=false;}
    int count=row(1)[0].toInt();
    ensure(count>0 && count<=100000 && attr.size()==count+1 && refinement.size()==count+1 &&
           attr[0][0].toInt()==count && refinement[0][0].toInt()==count,"模型、物性和加密表的区域数量不符");
    for(int i=0;i<count;++i) {
        auto reg=row(5);
        ensure(reg[3].toInt()==i+1 && attr[i+1].size()==4 && attr[i+1][0].toInt()==i+1 &&
               number(attr[i+1][1])>0 && refinement[i+1].size()==2 &&
               refinement[i+1][0].toInt()==i+1 && number(refinement[i+1][1])>0,"区域编号、物性或加密面积无效");
        old.regions<<reg;old.regionLines<<k-1;old.attributes<<attr[i+1];
        old.forwardAreas<<number(refinement[i+1][1]);
        if(number(reg[2])>m.elevation) old.airRegion=old.airRegion==0?i+1:-1;
    }
    auto tag=QString::fromUtf8(old.files["model_refinement.poly"]).section('\n',0,0).simplified().split(' ');
    old.graded=tag.value(0)=="#" && (tag.value(1)=="MT_STATIONS_V1" || tag.value(1)=="MT_STATIONS_V2");
    // 以坐标和标记识别三层辅助节点，不依赖行号或分组顺序。无法识别时保留原文件。
    if(old.graded) old.stationStep=number(tag.value(2));
    QMap<double,QVector<int>> offsets;
    for(int i=0;i<n;++i) if(old.points[i][3]=="999") offsets[pts[i].x()]<<i;
    double step=old.stationStep;
    if(offsets.size()==m.xs.size()) for(double x:m.xs) {
        auto ids=offsets.value(x);
        if(ids.size()!=3) break;
        std::sort(ids.begin(),ids.end(),[&](int a,int b){return pts[a].y()<pts[b].y();});
        if(!step) step=pts[ids[0]].y();
        bool valid=step>0;
        for(int j=0;j<3;++j)
            valid &= std::abs(pts[ids[j]].y()-(j+1)*step)<=(old.graded?0.001:1e-6)*step;
        if(!valid) break;
        old.stationNodes.append({ids[0],ids[1],ids[2]});
    }
    if(old.stationNodes.size()!=m.xs.size()) old.stationNodes.clear();
    else old.stationStep=step;
    // Only full-width interfaces divide the background. The inner mesh box does not.
    QVector<double> depths;
    for(auto it=horizontal.cbegin();it!=horizontal.cend();++it) {
        bool left=false,right=false;
        for(int v:it.value()) {left|=pts[v].x()==xmin;right|=pts[v].x()==xmax;}
        if(left && right) {
            depths<<it.key();old.interfaces.append(it.value().values());
        }
    }
    // Isolated closed loops with four orthogonal corners are editable blocks.
    QSet<int> visited;
    for(int i=0;i<n;++i) {
        if(visited.contains(i) || graph[i].empty()) continue;
        QVector<int> group{i};visited.insert(i);
        bool interior=true;
        for(int j=0;j<group.size();++j) {
            int v=group[j];
            interior &= pts[v].y()>0 && pts[v].x()>xmin && pts[v].x()<xmax;
            for(auto next:graph[v]) if(!visited.contains(next)) {visited.insert(next);group<<next;}
        }
        if(!interior) continue;
        if(group.size()!=4) { simple=false; continue; }
        QPolygonF polygon;
        for(int v:group) polygon<<pts[v];
        polygon.swapItemsAt(2,3);
        auto body=Body::polygon(polygon,1);
        if(body.kind!=Body::Rectangle) {simple=false;continue;}
        int found=-1;
        for(int j=0;j<count;++j) if(polygon.containsPoint(position(old.regions[j],m.elevation),Qt::OddEvenFill)) {
            if(found!=-1) simple=false;
            found=j;
        }
        if(found<0) {simple=false;continue;}
        old.rectangles<<found;old.corners.append(group);
        body.rho=number(old.attributes[found][1]);
        m.bodies<<body;
    }
    m.layers.clear();
    double last=0;
    for(double d:depths) { m.layers.append({0,d-last}); last=d; }
    m.layers.append({0,0});
    for(int j=0;j<count;++j) {
        auto seed=position(old.regions[j],m.elevation);
        int layer=-1;
        if(seed.y()>0 && !old.rectangles.contains(j)) {
            layer=std::upper_bound(depths.begin(),depths.end(),seed.y())-depths.begin();
            double value=number(old.attributes[j][1]);
            if(m.layers[layer].rho && m.layers[layer].rho!=value) simple=false;
            m.layers[layer].rho=value;
        }
        old.materialLayers<<layer;
    }
    for(auto l:m.layers) if(!l.rho) simple=false;
    if(!simple) {m.bodies.clear(); m.layers={{100,0}};}
    old.editable=simple;
    // 仅对能唯一识别的单层手写模型开放边界移动。由连接关系找 U 形框，不依赖节点或属性编号。
    if(simple && depths.isEmpty() && old.airRegion>0 && count==3+old.rectangles.size()) {
        auto ground=[&](int v) {
            for(int a:graph[v])
                if(pts[a].x()==pts[v].x() && pts[a].y()==0 && graph[a].size()==3 &&
                   old.points[a][3]=="0") return a;
            return -1;
        };
        int candidates=0;
        for(auto it=horizontal.cbegin();it!=horizontal.cend();++it) {
            for(int a:it.value()) for(int b:graph[a]) {
                if(pts[b].y()!=it.key() || pts[a].x()>=m.xs.first() || pts[b].x()<=m.xs.last() ||
                   graph[a].size()!=2 || graph[b].size()!=2) continue;
                int l=ground(a),r=ground(b);
                if(l<0 || r<0) continue;
                ++candidates;
                old.coreNodes={l,a,b,r};
                old.originalCore=CoreBounds{pts[a].x(),pts[b].x(),it.key()};
            }
        }
        if(candidates!=1) old.originalCore.reset();
        if(old.originalCore) {
            const auto &box=*old.originalCore;
            for(int i=0;i<count;++i) if(old.materialLayers[i]>=0) {
                auto p=position(old.regions[i],m.elevation);
                if(p.x()>box.left && p.x()<box.right && p.y()<box.depth) old.coreRegion=i;
            }
            if(old.coreRegion<0 || !old.coreProblem(box).isEmpty()) {
                old.originalCore.reset();old.coreRegion=-1;
            }
        }
    }
    // 单层平地旧文件仅移动可唯一识别的六个外框顶点，保留其编号、线段和标记。
    if(old.originalCore && m.elevation==0) {
        double air=0;
        for(auto p:pts) air=std::max(air,-p.y());
        QSet<QPair<double,double>> expected={{xmin,0},{xmin,base},{xmin,-air},
                                             {xmax,0},{xmax,base},{xmax,-air}};
        bool valid=air>0;
        for(int i=0;i<n;++i) {
            auto p=pts[i];
            if(p.x()==xmin || p.x()==xmax || p.y()==base || p.y()==-air)
                valid &= expected.remove({p.x(),p.y()}) && old.points[i][3]=="0";
        }
        if(valid && expected.empty()) old.originalDomain=DomainBounds{xmin,xmax,base,air};
    }
    Model result=m;
    result.legacy=ptr; result.preserve=true;
    result.mesh.read(old.source,count);
    auto err=result.problem();ensure(err.isEmpty(),err);
    return result;
}

QString Legacy::coreProblem(const CoreBounds &box,const MeshSettings &settings) const {
    if(!originalCore) return "无法唯一识别旧文件内部边界，请切换到按当前参数自适应剖分";
    double left=box.left,right=box.right,bottom=box.depth;
    for(const auto &line:edges) {
        left=std::min({left,line.x1(),line.x2()});
        right=std::max({right,line.x1(),line.x2()});
        bottom=std::max({bottom,line.y1(),line.y2()});
    }
    if(settings.domain) {
        const auto &d=*settings.domain;
        left=d.left;right=d.right;bottom=d.depth;
        for(const auto &r:regions) {
            auto p=position(r,original.elevation);
            if(p.x()<=left || p.x()>=right || p.y()>=bottom || p.y()<=-d.air)
                return "新外边界越过原文件区域标记，请扩大计算域";
        }
    }
    if(left>=box.left || right<=box.right || bottom<=box.depth)
        return "内部加密区须在原文件外边界内";
    if(!settings.stencil) for(auto &p:points) if(p[3]=="999" && position(p,original.elevation).y()>=box.depth)
        return "内部加密区底部须低于测点辅助节点";
    for(int i=0;i<regions.size();++i) if(materialLayers[i]>=0) {
        auto p=position(regions[i],original.elevation);
        bool inside=p.x()>box.left && p.x()<box.right && p.y()<box.depth;
        bool outside=p.x()<box.left || p.x()>box.right || p.y()>box.depth;
        if(i==coreRegion ? !inside : !outside) return "新范围越过旧模型的背景区域标记，请调整范围或切换到自适应剖分";
    }
    return {};
}

QString Legacy::problem(const Model &m) const {
    if(m.elevation!=original.elevation || m.xs!=original.xs || m.bodies.size()!=original.bodies.size() ||
       m.layers.size()!=original.layers.size()) return "更改测线或结构数量前，请切换到自适应剖分";
    if(m.input()==original.input()) return {};
    if(!editable) return "复杂模型仅支持原始几何";
    for(int i=0;i<m.bodies.size();++i) {
        auto shape=m.bodies[i].outline();
        if(m.bodies[i].kind!=Body::Rectangle) return "保留原设置时只能修改矩形参数";
        if(shape==original.bodies[i].outline()) continue;
        for(int j=0;j<regions.size();++j) if(!rectangles.contains(j) &&
            shape.boundingRect().contains(position(regions[j],m.elevation)))
            return "新矩形覆盖背景区域标记，请调整位置或使用自适应剖分";
        for(auto edge:edges) {
            if(original.bodies[i].outline().contains(edge.p1())) continue;
            for(int k=0;k<4;++k)
                if(edge.intersects(QLineF(shape[k],shape[(k+1)%4]))==QLineF::BoundedIntersection)
                    return "矩形与旧边界相交，请使用自适应剖分";
        }
        for(auto &point:points)
            if(point[3]=="999" && shape.boundingRect().contains(position(point,m.elevation)))
                return "矩形与旧测点辅助节点冲突";
    }
    return {};
}

// 在文件副本上按原编号写入物性和坐标变化，避免重排区域后破坏属性表与加密设置的对应关系。
void Legacy::write(const Model &m,const QString &dir,bool applyMesh) const {
    auto output=files;
    if(m.hz!=original.hz) output["frequency.txt"]=m.frequencyFile();
    if(m.input()!=original.input()) {
        auto lines=records;
        auto attrs=attributes;
        auto move=[&](int index,QStringList row,QPointF point) {
            row[1]=format(point.x());row[2]=format(m.elevation-point.y());
            lines[index]=row.join(' ');
        };
        for(int i=0;i<rectangles.size();++i) {
            int id=rectangles[i];
            attrs[id][1]=format(m.bodies[i].rho);
            auto box=m.bodies[i].outline().boundingRect();
            auto before=original.bodies[i].outline().boundingRect();
            if(box==before) continue;
            for(int j:corners[i]) {
                auto p=position(points[j],m.elevation);
                move(pointLines[j],points[j],{p.x()==before.left()?box.left():box.right(),
                                              p.y()==before.top()?box.top():box.bottom()});
            }
            move(regionLines[id],regions[id],box.center());
        }
        double top=0,oldTop=0;
        for(int i=0;i<m.layers.size();++i) {
            double end=top+m.layers[i].thickness,oldEnd=oldTop+original.layers[i].thickness;
            if(i<interfaces.size() && end!=oldEnd)
                for(int v:interfaces[i]) move(pointLines[v],points[v],{number(points[v][1]),end});
            for(int j=0;j<regions.size();++j) if(materialLayers[j]==i) {
                attrs[j][1]=format(m.layers[i].rho);
                if(top!=oldTop || end!=oldEnd) {
                    auto p=position(regions[j],m.elevation);
                    if(i<interfaces.size()) p.setY(top+(p.y()-oldTop)*(end-top)/(oldEnd-oldTop));
                    else ensure(p.y()>top,"新界面越过原有区域标记，请使用自适应剖分");
                    for(auto &b:m.bodies) ensure(!b.outline().boundingRect().contains(p),"区域标记与异常体冲突");
                    move(regionLines[j],regions[j],p);
                }
            }
            top=end;oldTop=oldEnd;
        }
        if(lines!=records) output["2D_model.poly"]=lines.join('\n').toUtf8();
        if(attrs!=attributes) {
            QString s=QString("# model attributes\n# regions attributes\n%1 3\n# id rho epsilon mu\n").arg(attrs.size());
            for(auto &r:attrs) s+=r.join(' ')+'\n';
            output["model_attribute.poly"]=s.toUtf8();
        }
    }
    if(applyMesh && !m.mesh.empty()) {
        const bool newStep=m.mesh.stencil && *m.mesh.stencil!=stationStep;
        const bool newDomain=m.mesh.domain && !(m.mesh.domain==originalDomain);
        if(newStep || newDomain) {
            auto issue=m.coreProblem();
            ensure(issue.isEmpty(),issue);
            auto lines=QString::fromUtf8(output["2D_model.poly"]).split('\n');
            if(newDomain) {
                const auto &from=*originalDomain,&to=*m.mesh.domain;
                for(int i=0;i<points.size();++i) {
                    auto p=position(points[i],m.elevation);
                    if(p.x()!=from.left && p.x()!=from.right) continue;
                    auto row=points[i];
                    row[1]=format(p.x()==from.left?to.left:to.right);
                    if(p.y()==from.depth) row[2]=format(m.elevation-to.depth);
                    if(p.y()==-from.air) row[2]=format(m.elevation+to.air);
                    lines[pointLines[i]]=row.join(' ');
                }
            }
            if(newStep) for(const auto &ids:stationNodes) for(int j=0;j<3;++j) {
                auto row=points[ids[j]];
                row[2]=format(m.elevation-(j+1)*(*m.mesh.stencil));
                lines[pointLines[ids[j]]]=row.join(' ');
            }
            output["2D_model.poly"]=lines.join('\n').toUtf8();
        }
        if(m.mesh.core && !(originalCore==m.mesh.core)) {
            const auto &box=*m.mesh.core;
            auto problem=m.coreProblem();
            ensure(problem.isEmpty(),problem);
            auto lines=QString::fromUtf8(output["2D_model.poly"]).split('\n');
            for(int k=0;k<4;++k) {
                const int id=coreNodes[k];
                auto point=points[id];
                point[1]=format(k<2?box.left:box.right);
                if(k==1 || k==2) point[2]=format(m.elevation-box.depth);
                lines[pointLines[id]]=point.join(' ');
            }
            output["2D_model.poly"]=lines.join('\n').toUtf8();
        }
        const bool grade=m.mesh.grade<0?graded:m.mesh.grade==1;
        QString header=QString::fromUtf8(files["model_refinement.poly"]).section('\n',0,0).trimmed();
        const bool changeHeader=grade!=graded || (grade && newStep);
        if(changeHeader) {
            if(grade) {
                const double h=m.mesh.stencil.value_or(stationStep);
                ensure(airRegion>0 && h>0,"无法确定唯一空气区或测点差分间距");
                header=QString("# MT_STATIONS_V2 %1 %2").arg(format(h)).arg(airRegion);
            } else header="# parameters for region part refinement";
        }
        if(m.mesh.areas.isEmpty()) {
            // 单独切换测点加密时只替换第一行，保留原区域表的数值文本和注释。
            if(changeHeader) {
                auto &rf=output["model_refinement.poly"];
                rf.replace(0,rf.indexOf('\n'),header.toUtf8());
            }
        } else {
            ensure(m.mesh.areas.size()==regions.size(),"网格设置与原分区不匹配");
            QString rf=header+'\n'+QString::number(regions.size())+'\n';
            auto lines=QString::fromUtf8(output["2D_model.poly"]).split('\n');
            for(int i=0;i<regions.size();++i) {
                auto row=fields(lines[regionLines[i]]);
                row[4]=format(m.mesh.areas[i][0]);
                lines[regionLines[i]]=row.join(' ');
                rf+=QString::number(i+1)+' '+format(m.mesh.areas[i][1])+'\n';
            }
            output["2D_model.poly"]=lines.join('\n').toUtf8();
            output["model_refinement.poly"]=rf.toUtf8();
        }
    }
    for(auto it=output.cbegin();it!=output.cend();++it) saveFile(dir+'/'+it.key(),it.value());
}
