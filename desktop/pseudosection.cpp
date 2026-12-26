#include "pseudosection.h"
#include <algorithm>
#include <cmath>
#include <numeric>

namespace {
double lerp(double a,double b,double f) {return a+(b-a)*f;}
double scalar(const Value &v,bool phase) {return phase?v.phase:std::log10(v.rho);}
}

// 拟断面纵轴是对数频率。order 和 rank 在屏幕高频到低频的顺序与原频率下标间转换，保持原响应顺序不变。
void Pseudosection::prepare(const Model &m,const Responses &values) {
    auto n=m.hz.size();
    order.resize(n);rank.resize(n);ys.resize(n);
    std::iota(order.begin(),order.end(),0);
    std::sort(order.begin(),order.end(),[&](int i,int j){return m.hz[i]>m.hz[j];});
    for(int i=0;i<n;++i) {
        rank[order[i]]=i;
        ys[i]=std::log10(m.hz[order[i]]);
    }
    // Keep both axes inside the data domain. A single frequency has one centered row.
    top=ys.first()+(n==1?.5:0.);
    bottom=ys.last()-(n==1?.5:0.);
    for(auto &y:ys) y=(top-y)/(top-bottom);
    xs=m.xs;
    left=xs.first();
    right=xs.last();
    for(auto &x:xs) x=(x-left)/(right-left);
    // TE and TM share a color range so a polarization switch preserves meaning.
    for(int k=0;k<2;++k) {
        auto &scale=ranges[k];
        scale.low=scale.high=scalar(values.first().first()[0],k);
        for(const auto &series:values) for(const auto &pair:series) for(const auto &v:pair) {
            double a=scalar(v,k);
            scale.low=std::min(scale.low,a);
            scale.high=std::max(scale.high,a);
        }
        // Do not visually amplify roundoff on a near-uniform section.
        double mid=(scale.high+scale.low)/2;
        double half=std::max((scale.high-scale.low)/2,k?.1:.005);
        scale={mid-half,mid+half};
    }
}

Pseudosection::AxisPoint Pseudosection::bracket(const QVector<double> &axis,double v) {
    int i=std::lower_bound(axis.begin(),axis.end(),v)-axis.begin();
    if(i==0) return {0,0,0};
    if(i>=axis.size()) return {i-1,i-1,0};
    return {i-1,i,(v-axis[i-1])/(axis[i]-axis[i-1])};
}

QPointF Pseudosection::position(int station,int frequency) const {
    return {xs[station],ys[rank[frequency]]};
}
QPair<int,int> Pseudosection::nearest(QPointF uv) const {
    return {bracket(xs,uv.x()).nearIndex(),order[bracket(ys,uv.y()).nearIndex()]};
}
double Pseudosection::legend(int field,double fraction) const {
    Scale r=ranges[field/2];
    double v=lerp(r.low,r.high,fraction);
    return field>=2?v:std::pow(10.,v);
}
QRgb Pseudosection::color(double f) const {
    static const QRgb anchors[]={0xff213b83,0xff246bb3,0xff239eb8,0xff84cfc4,
                                 0xfff0f3c4,0xfff9ce74,0xffee8b47,0xffce4936,0xff8e2243};
    double pos=std::clamp(f,0.,1.)*8;
    int i=std::min(7,int(pos));
    QRgb a=anchors[i],b=anchors[i+1];
    return qRgb(qRound(lerp(qRed(a),qRed(b),pos-i)),qRound(lerp(qGreen(a),qGreen(b),pos-i)),
                qRound(lerp(qBlue(a),qBlue(b),pos-i)));
}

QImage Pseudosection::render(QSize size,const Responses &values,int field,bool smooth) const {
    QImage image(size,QImage::Format_RGB32);
    if(image.isNull()) return {};
    const auto r=ranges[field/2];
    auto sample=[&](int s,int f){return scalar(values[s][order[f]][field%2],field>=2);};
    QVector<AxisPoint> columns(size.width());
    for(int u=0;u<size.width();++u) columns[u]=bracket(xs,(u+.5)/size.width());
    for(int v=0;v<size.height();++v) {
        auto row=reinterpret_cast<QRgb*>(image.scanLine(v));
        const auto y=bracket(ys,(v+.5)/size.height());
        for(int u=0;u<size.width();++u) {
            const auto x=columns[u];
            auto at=[&](int j){return lerp(sample(x.a,j),sample(x.b,j),x.fraction);};
            double a=smooth?lerp(at(y.a),at(y.b),y.fraction):sample(x.nearIndex(),y.nearIndex());
            row[u]=color((a-r.low)/(r.high-r.low));
        }
    }
    return image;
}
