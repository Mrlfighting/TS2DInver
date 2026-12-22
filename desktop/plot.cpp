#include "plot.h"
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
        double target=std::log(m.hz.first())+t*std::log(m.hz.last()/m.hz.first());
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
    double l=std::min(m.start,m.left()),r=std::max(m.x(m.stations-1),m.right());
    double top=-m.bottom()*.16, bottom=m.bottom()*1.36;
    if(mesh && entire) {
        for(const auto &pt:mesh->nodes) {
            l=std::min(l,pt.x()); r=std::max(r,pt.x());
            top=std::min(top,pt.y()); bottom=std::max(bottom,pt.y());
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
    QRectF body(QPointF(x(m.left()),y(m.depth)),QPointF(x(m.right()),y(m.bottom())));
    QColor bodyColor=m.resistivity<m.background?QColor("#94d6d4"):QColor("#f6bb90");
    p.fillRect(body.intersected(area),bodyColor);
    if(mesh) {
        p.setPen(QPen(QColor("#526e80"),.65));
        // Clip in model space, then batch visible edges to keep wheel/drag responsive.
        QVector<QLineF> edges;
        for(const auto &c:mesh->cells) {
            const auto a=mesh->nodes[c[0]],b=mesh->nodes[c[1]],d=mesh->nodes[c[2]];
            if(std::max({a.x(),b.x(),d.x()})<bounds.left() || std::min({a.x(),b.x(),d.x()})>bounds.right() ||
               std::max({a.y(),b.y(),d.y()})<bounds.top() || std::min({a.y(),b.y(),d.y()})>bounds.bottom()) continue;
            auto A=transform.map(a),B=transform.map(b),C=transform.map(d);
            edges << QLineF(A,B) << QLineF(B,C) << QLineF(C,A);
        }
        p.drawLines(edges);
    }
    p.setPen(QPen(ink,1.4)); p.drawLine(QPointF(area.left(),y(0)),QPointF(area.right(),y(0)));
    p.setPen(QPen(ink,1.5)); p.drawRect(body);
    if(!mesh) {
        QString rho=number(m.resistivity)+" Ω·m";
        if(body.height()>19 && body.width()>p.fontMetrics().horizontalAdvance(rho)+10)
            label(p,body.center().x(),body.center().y(),rho);
        if(m.depth*scale>42) label(p,area.center().x(),y(m.depth*.46),"背景  "+number(m.background)+" Ω·m");
    }
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);p.setBrush(te);
    for(int i=0;i<m.stations;++i) {
        double u=x(m.x(i)),v=y(0);
        p.drawPolygon(QPolygonF{{u-4,v-9},{u+4,v-9},{u,v}});
    }
    p.restore();
    p.setPen(grid); p.drawRect(area);
    p.setPen(subtle);
    label(p,area.left(),18,"深度 (m)",Qt::AlignLeft);
    label(p,area.right(),18,QString("▼  %1 个测点").arg(m.stations),Qt::AlignRight);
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
    auto x=[&](double hz){return area.left()+area.width()*std::log(hz/m.hz.first())/std::log(m.hz.last()/m.hz.first());};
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
        for(double f=std::pow(10,std::ceil(std::log10(m.hz.first())));f<=m.hz.last();f*=10) {
            p.setPen(grid);p.drawLine(QPointF(x(f),top),QPointF(x(f),top+h));
            p.setPen(subtle);if(k) label(p,x(f),top+h+16,number(f));
        }
        p.setPen(QPen(subtle,1,Qt::DotLine));
        double cursor=x(m.hz[index]);
        p.drawLine(QPointF(cursor,top),QPointF(cursor,top+h));
        for(int pol=0;pol<2;++pol) {
            QPolygonF line;
            for(int i=0;i<series.size();++i) line.append({x(m.hz[i]),y(value(series[i][pol]))});
            QColor c=pol?tmColor:te;
            p.setPen(QPen(c,2.1,pol?Qt::DashLine:Qt::SolidLine));
            p.drawPolyline(line);
            p.setPen(Qt::NoPen);p.setBrush(c);p.drawEllipse(line[index],4,4);
            p.setPen(c);label(p,area.right()-(pol?0:75),top-18,pol?"┄ TM":"━ TE",Qt::AlignRight);
        }
    }
    p.setPen(subtle);label(p,area.center().x(),height()-13,"频率 (Hz)");
}
