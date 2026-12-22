#pragma once
#include <QPointF>
#include <QString>
#include <QVector>
#include <array>

struct Model {
    double background, resistivity, center, width, depth, thickness;
    int stations;
    double start, spacing;
    QVector<double> hz;
    double x(int i) const { return start + i * spacing; }
    double left() const { return center - width / 2; }
    double right() const { return center + width / 2; }
    double bottom() const { return depth + thickness; }
    QString description() const;
    QByteArray input() const;
    static Model read(const QString &dir);
    void write(const QString &dir) const;
};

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
