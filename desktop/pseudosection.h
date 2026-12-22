#pragma once
#include "data.h"
#include <QImage>

// Project horizontal position and log10(frequency) into unit plot coordinates.
// Row sorting never changes the order of records read from the solver.
class Pseudosection {
public:
    void prepare(const Model &m,const Responses &values);
    QPointF position(int station,int frequency) const;
    QPair<int,int> nearest(QPointF uv) const;
    QImage render(QSize size,const Responses &values,int field,bool smooth) const;
    QRgb color(double fraction) const;
    double legend(int field,double fraction) const;
    double minX() const {return left;}
    double maxX() const {return right;}
    double maxLogHz() const {return top;}
    double minLogHz() const {return bottom;}
private:
    struct AxisPoint {
        int a,b;
        double fraction;
        int nearIndex() const {return fraction<.5?a:b;}
    };
    struct Scale {double low,high;};
    static AxisPoint bracket(const QVector<double> &axis,double value);
    QVector<double> xs,ys;
    QVector<int> order,rank;
    double left=0,right=1,top=1,bottom=0;
    Scale ranges[2]{};
};
