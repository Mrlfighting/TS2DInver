#include "plot.h"
#include "legacy.h"
#include <numeric>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

namespace {
const QColor ink("#243850"), subtle("#526981"), grid("#dce5eb"), te("#007e85"), tmColor("#c35524");
QString number(double x) { return QString::number(std::abs(x)<1.e-9?0:x,'g',5); }
void label(QPainter &p,double x,double y,QString s,int align=Qt::AlignHCenter) {
    const double w=p.fontMetrics().horizontalAdvance(s)+4;
    if(align==Qt::AlignRight) x-=w;
    else if(align==Qt::AlignHCenter) x-=w/2;
    p.drawText(QRectF(x,y-13,w,26),Qt::AlignCenter,s);
}
double interval(double v) {
    double power=std::pow(10.,std::floor(std::log10(v)));
    return power*(v/power<=1?1:v/power<=2?2:v/power<=5?5:10);
}
}

Plot::Plot(QWidget *parent): QWidget(parent) {
    setMinimumSize(430,295);
    setMouseTracking(true);
}
void Plot::showData(int view,Model draft,std::shared_ptr<const Run> snapshot,bool useFine,int point) {
    bool reset=page!=view || run!=snapshot;
    page=view; fine=useFine; station=point;
    run=std::move(snapshot);
    m=run?run->model:draft;
    if(reset) fit();
    if(page==2 && run) {
        if(reset || index>=m.hz.size()) index=std::min(5,int(m.hz.size()-1));
        showValues();
    } else if(readout) readout(page!=0 && !run?"": "滚轮缩放　拖动平移　双击复位");
    setCursor(page==2?Qt::CrossCursor:Qt::OpenHandCursor);
    update();
}
void Plot::fit(bool all) { entire=all; magnification=1; offset={}; update(); }
void Plot::zoom(double multiplier,QPointF anchor) {
    if(page==2 || area.isEmpty()) return;
    if(anchor.isNull()) anchor=area.center();
    double next=std::clamp(magnification*multiplier,0.005,1.e6);
    auto cursor=anchor-area.center();
    offset=cursor+(offset-cursor)*(next/magnification);
    magnification=next;
    update();
}
void Plot::wheelEvent(QWheelEvent *e) {
    if(area.contains(e->position())) zoom(std::pow(1.25,e->angleDelta().y()/120.),e->position());
}
void Plot::mouseDoubleClickEvent(QMouseEvent *) { fit(); }
void Plot::mousePressEvent(QMouseEvent *e) {
    if(page!=2 && e->button()==Qt::LeftButton) {
        dragging=true; down=e->position(); setCursor(Qt::ClosedHandCursor);
    }
}
void Plot::mouseReleaseEvent(QMouseEvent *) {
    if(dragging) { dragging=false; setCursor(Qt::OpenHandCursor); }
}
void Plot::mouseMoveEvent(QMouseEvent *e) {
    if(dragging) {
        offset+=e->position()-down; down=e->position(); update();
    }
    if(page==2 && run) {
        auto t=std::clamp((e->position().x()-area.left())/area.width(),0.,1.);
        auto limits=std::minmax_element(m.hz.cbegin(),m.hz.cend());
        double target=std::log(*limits.first)+t*std::log(*limits.second / *limits.first);
        int k=0;
        for(int i=1;i<m.hz.size();++i)
            if(std::abs(std::log(m.hz[i])-target)<std::abs(std::log(m.hz[k])-target)) k=i;
        if(k!=index) {index=k; showValues(); update();}
    } else if(page!=2 && area.contains(e->position()) && readout) {
        auto xy=transform.inverted().map(e->position());
        readout(QString("x  %1 m　深度  %2 m　 ·　滚轮缩放，拖动平移").arg(number(xy.x()),number(xy.y())));
    }
}
void Plot::paintEvent(QPaintEvent *) {
    QPainter p(this);
    p.fillRect(rect(),Qt::white);
    p.setFont(QFont("Microsoft YaHei UI",9));
    p.setPen(subtle);
    if(page && !run) {
        p.drawText(rect(),Qt::AlignCenter,page==1?"点击「剖分网格」查看两套网格":"点击「开始正演」计算 TE、TM 响应");
        return;
    }
    area=QRectF(rect()).adjusted(76,38,-35,-53);
    if(page==2) curves(p); else section(p);
}

void Plot::section(QPainter &p) {
    const Mesh *mesh=run?(fine?&run->fine:&run->coarse):nullptr;
    double l=m.xs.first(),r=m.xs.last();
    double depth=(r-l)*.24,interfaces=0;
    for(auto layer:m.layers) interfaces+=layer.thickness;
    depth=std::max({depth,interfaces,1.});
    for(const auto &b:m.bodies) {
        auto box=b.outline().boundingRect();
        l=std::min(l,box.left()); r=std::max(r,box.right());depth=std::max(depth,box.bottom());
    }
    double top=-depth*.16,bottom=depth*1.36;
    bool raw=m.preserve && !m.legacy->editable;
    if(raw && entire) for(auto line:m.legacy->edges) {
        l=std::min({l,line.x1(),line.x2()});r=std::max({r,line.x1(),line.x2()});
        top=std::min({top,line.y1(),line.y2()}); bottom=std::max({bottom,line.y1(),line.y2()});
    }
    if(mesh && entire) {
        for(const auto &pt:mesh->nodes) {
            l=std::min(l,pt.x()); r=std::max(r,pt.x());
            top=std::min(top,pt.y()+m.elevation); bottom=std::max(bottom,pt.y()+m.elevation);
        }
    }
    double scale=magnification*std::min(area.width()/(r-l),area.height()/(bottom-top))*.92;
    transform.reset();
    transform.translate(area.center().x()+offset.x(),area.center().y()+offset.y());
    transform.scale(scale,scale); transform.translate(-(l+r)/2,-(top+bottom)/2);
    auto bounds=transform.inverted().mapRect(area);
    auto x=[&](double u){return transform.map(QPointF(u,0)).x();};
    auto y=[&](double v){return transform.map(QPointF(0,v)).y();};
    p.save();
    p.setClipRect(area);
    p.fillRect(area,QColor("#f2f8fc"));
    double surface=std::clamp(y(0),area.top(),area.bottom());
    p.fillRect(QRectF(area.left(),surface,area.width(),area.bottom()-surface),QColor("#f3e8d4"));
    double previous=0;
    for(int i=0;!raw && i<m.layers.size();++i) {
        double end=i+1<m.layers.size()?previous+m.layers[i].thickness:bounds.bottom();
        auto a=std::max(previous,bounds.top()),b=std::min(end,bounds.bottom());
        if(a<b) {
            auto tint=QColor::fromHslF(.095,.5,std::clamp(.89+.045*std::log10(m.layers[i].rho/100),.64,.96));
            p.fillRect(QRectF(area.left(),y(a),area.width(),y(b)-y(a)),tint);
            p.setPen(subtle);
            p.drawLine(QPointF(area.left(),y(previous)),QPointF(area.right(),y(previous)));
            if(!mesh && (b-a)*scale>27) label(p,area.left()+9,y(a)+17,number(m.layers[i].rho)+" Ω·m",Qt::AlignLeft);
        }
        previous=end;
    }
    if(raw) {
        p.setPen(QPen(ink,1.5));
        for(auto edge:m.legacy->edges) p.drawLine(transform.map(edge));
    }
    for(const auto &b:m.bodies) {
        auto shape=transform.map(b.outline());
        auto box=shape.boundingRect();
        if(!box.intersects(area)) continue;
        p.setPen(QPen(ink,1.5));
        p.setBrush(b.rho<m.layers.first().rho?QColor("#94d6d4"):QColor("#f6bb90"));
        p.drawPolygon(shape);
        p.setBrush(Qt::NoBrush);
        auto rho=number(b.rho)+" Ω·m";
        if(!mesh && box.height()>22 && box.width()>p.fontMetrics().horizontalAdvance(rho)+12)
            label(p,box.center().x(),box.center().y(),rho);
    }
    if(mesh) {
        const QPointF dz(0,m.elevation);
        p.setPen(QPen(QColor("#526e80"),.65));
        // Clip in model space, then batch visible edges to keep wheel/drag responsive.
        QVector<QLineF> edges;
        for(const auto &c:mesh->cells) {
            const auto a=mesh->nodes[c[0]]+dz,b=mesh->nodes[c[1]]+dz,d=mesh->nodes[c[2]]+dz;
            if(std::max({a.x(),b.x(),d.x()})<bounds.left() || std::min({a.x(),b.x(),d.x()})>bounds.right() ||
               std::max({a.y(),b.y(),d.y()})<bounds.top() || std::min({a.y(),b.y(),d.y()})>bounds.bottom()) continue;
            auto A=transform.map(a),B=transform.map(b),C=transform.map(d);
            edges << QLineF(A,B) << QLineF(B,C) << QLineF(C,A);
        }
        p.drawLines(edges);
    }
    p.setPen(QPen(ink,1.4)); p.drawLine(QPointF(area.left(),y(0)),QPointF(area.right(),y(0)));
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);p.setBrush(te);
    for(int i=0;i<m.xs.size();++i) {
        double u=x(m.xs[i]),v=y(0);
        p.drawPolygon(QPolygonF{{u-4,v-9},{u+4,v-9},{u,v}});
    }
    p.restore();
    p.setPen(grid); p.drawRect(area);
    p.setPen(subtle);
    label(p,area.left(),18,"深度 (m)",Qt::AlignLeft);
    label(p,area.right(),18,QString("▼  %1 个测点").arg(m.xs.size()),Qt::AlignRight);
    label(p,area.center().x(),height()-13,"水平位置 (m)");
    double dx=interval(90/scale),dy=interval(48/scale);
    for(double v=std::ceil(bounds.left()/dx)*dx;v<=bounds.right();v+=dx)
        label(p,x(v),area.bottom()+16,number(v));
    for(double v=std::ceil(bounds.top()/dy)*dy;v<=bounds.bottom();v+=dy)
        label(p,area.left()-8,y(v),number(v),Qt::AlignRight);
}

void Plot::showValues() {
    auto &pair=run->responses[station][index];
    auto fmt=[](const Value &v){return QString("%1 Ω·m  /  %2°").arg(v.rho,0,'f',3).arg(v.phase,0,'f',3);};
    if(readout) readout(QString("%1 Hz     TE  %2      TM  %3").arg(number(m.hz[index]),fmt(pair[0]),fmt(pair[1])));
}

void Plot::curves(QPainter &p) {
    const auto &series=run->responses[station];
    QVector<int> order(m.hz.size());
    std::iota(order.begin(),order.end(),0);
    std::sort(order.begin(),order.end(),[&](int a,int b){return m.hz[a]<m.hz[b];});
    double first=m.hz[order.first()],last=m.hz[order.last()];
    auto x=[&](double hz){return first==last?area.center().x():area.left()+area.width()*std::log(hz/first)/std::log(last/first);};
    p.setRenderHint(QPainter::Antialiasing);
    double h=(area.height()-50)/2;
    for(int k=0;k<2;++k) {
        auto value=[k](Value v){return k?v.phase:v.rho;};
        double lo=value(series[0][0]),hi=lo;
        for(auto &pair:series) for(auto v:pair) {
            lo=std::min(lo,value(v)); hi=std::max(hi,value(v));
        }
        double pad=std::max(.08*(hi-lo),.001);
        lo-=pad;hi+=pad;
        double top=area.top()+k*(h+50);
        auto y=[&](double v){return top+h*(hi-v)/(hi-lo);};
        p.setPen(ink); label(p,area.left(),top-18,k?"相位 (°)":"视电阻率 (Ω·m)",Qt::AlignLeft);
        for(int j=0;j<=3;++j) {
            double v=lo+(hi-lo)*j/3;
            p.setPen(grid);p.drawLine(QPointF(area.left(),y(v)),QPointF(area.right(),y(v)));
            p.setPen(subtle);label(p,area.left()-8,y(v),number(v),Qt::AlignRight);
        }
        QVector<double> ticks;
        if(last/first<10) {ticks<<first;if(first!=last) ticks<<last;}
        else for(double f=std::pow(10,std::ceil(std::log10(first)));f<=last;f*=10) ticks<<f;
        for(double f:ticks) {
            p.setPen(grid);p.drawLine(QPointF(x(f),top),QPointF(x(f),top+h));
            p.setPen(subtle);if(k) label(p,x(f),top+h+16,number(f));
        }
        p.setPen(QPen(subtle,1,Qt::DotLine));
        double cursor=x(m.hz[index]);
        p.drawLine(QPointF(cursor,top),QPointF(cursor,top+h));
        for(int pol=0;pol<2;++pol) {
            QPolygonF line;
            for(int i:order) line.append({x(m.hz[i]),y(value(series[i][pol]))});
            QColor c=pol?tmColor:te;
            p.setPen(QPen(c,2.1,pol?Qt::DashLine:Qt::SolidLine));
            p.drawPolyline(line);
            p.setPen(Qt::NoPen);p.setBrush(c);p.drawEllipse(QPointF(cursor,y(value(series[index][pol]))),4,4);
            p.setPen(c);label(p,area.right()-(pol?0:75),top-18,pol?"┄ TM":"━ TE",Qt::AlignRight);
        }
    }
    p.setPen(subtle);label(p,area.center().x(),height()-13,"频率 (Hz)");
}
