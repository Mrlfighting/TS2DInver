#pragma once
#include "runner.h"
#include <QWidget>
#include <QTransform>

class Plot : public QWidget {
public:
    explicit Plot(QWidget *parent=nullptr);
    void showData(int page, Model draft, std::shared_ptr<const Run> snapshot, bool fine, int station);
    void fit(bool entire=false);
    void zoom(double multiplier, QPointF anchor={});
    std::function<void(QString)> readout;
protected:
    void paintEvent(QPaintEvent *) override;
    void wheelEvent(QWheelEvent *) override;
    void mouseMoveEvent(QMouseEvent *) override;
    void mousePressEvent(QMouseEvent *) override;
    void mouseReleaseEvent(QMouseEvent *) override;
    void mouseDoubleClickEvent(QMouseEvent *) override;
private:
    Model m{};
    std::shared_ptr<const Run> run;
    int page=0,station=0,index=0;
    bool fine=true, dragging=false, entire=false;
    double magnification=1;
    QPointF offset,down;
    QRectF area;
    QTransform transform;
    void section(QPainter &p);
    void curves(QPainter &p);
    void showValues();
};
