#pragma once
#include <QPointF>
#include <QString>
#include <QVector>
#include <array>

#include <QPolygonF>
#include <memory>

struct Layer { double rho=100, thickness=0; };
struct Body {
    enum Kind { Rectangle, Circle, Ellipse, Polygon } kind=Rectangle;
    double rho=10, center=0, depth=450, width=1000, height=200, angle=0;
    QPolygonF vertices;
    // Rectangle: top depth, width, height. Curved body: center depth, semi-axes.
    QPolygonF outline() const;
    QString name() const;
    static Body polygon(QPolygonF points,double rho);
};

struct Legacy;
enum class Method { MT, AMT };
// 窗口中的可编辑模型。preserve 保留旧 .poly 的区域和边界，fixed 表示仅改物性时请求复用已有网格。
struct Model {
    Method method=Method::MT;
    QString methodName() const {return method==Method::AMT?"AMT":"MT";}
    void readMethod(const QString &dir);
    QVector<Layer> layers{{}};
    QVector<Body> bodies;
    QVector<double> xs,hz;
    double elevation=0;
    std::shared_ptr<const Legacy> legacy;
    bool preserve=false;
    bool fixed=false;
    QString description() const;
    QString problem() const;
    bool sameGeometry(const Model &other) const;
    QByteArray input(bool geometryOnly=false) const;
    QByteArray frequencyFile() const;
    static Model read(const QString &dir);
    static Model open(const QString &path);
    void write(const QString &dir) const;
};

QByteArray readFile(const QString &path);
void saveFile(const QString &path,const QByteArray &bytes);
QVector<double> frequencies(const QString &path);
// 桌面绘图沿用 Triangle 的一基节点号，深度显示向下为正。读取响应时另按测点、频率、极化索引。
struct Mesh {
    QVector<QPointF> nodes;  // one-based IDs, positive depth for display
    QVector<std::array<int,3>> cells;
    static Mesh read(const QString &stem);
};
struct Value { double rho = 0, phase = 0; };
using Pair = std::array<Value,2>; // TE, TM
using Responses = QVector<QVector<Pair>>; // station, frequency
Responses readResponses(const QString &csv, const Model &model);
void ensure(bool ok, const QString &msg);
