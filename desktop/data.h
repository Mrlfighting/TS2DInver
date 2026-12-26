#pragma once
#include <QPointF>
#include <QString>
#include <QVector>
#include <array>

#include <QPolygonF>
#include <memory>
#include <optional>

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
struct CoreBounds {
    double left, right, depth; // x 坐标及从测线地表向下的深度，单位 m
    bool operator==(const CoreBounds &b) const {
        return left==b.left && right==b.right && depth==b.depth;
    }
};
struct DomainBounds {
    double left, right, depth, air; // 左右 x、地表以下深度和地表以上空气层高度，单位 m
    bool operator==(const DomainBounds &b) const {
        return left==b.left && right==b.right && depth==b.depth && air==b.air;
    }
};
// 空表沿用当前分区的原始面积。加密开关独立于面积，-1 表示沿用输入文件或生成器默认值。
struct MeshSettings {
    QVector<std::array<double,2>> areas; // 属性编号减一 → 反演、正演最大单元面积 (m²)
    int grade=-1;
    std::optional<CoreBounds> core;
    std::optional<DomainBounds> domain;
    std::optional<double> stencil; // 99 号测点下方三个 999 号节点之间的垂直间距
    bool empty() const { return areas.isEmpty() && grade==-1 && !core && !domain && !stencil; }
    bool operator==(const MeshSettings &s) const {
        return grade==s.grade && areas==s.areas && core==s.core && domain==s.domain && stencil==s.stencil;
    }
    void read(const QString &dir,int regions);
    QByteArray bytes() const;
};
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
    MeshSettings mesh;
    int regionCount() const;
    QString coreProblem() const;
    QString description() const;
    QString problem() const;
    bool sameGeometry(const Model &other) const;
    QByteArray input(bool geometryOnly=false) const;
    QByteArray frequencyFile() const;
    static Model read(const QString &dir);
    static Model open(const QString &path);
    void write(const QString &dir,bool snapshot=false) const;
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
