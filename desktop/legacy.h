#pragma once
#include "data.h"
#include <QLineF>
#include <QMap>

// All edits are applied to copies. Keep original node, region and boundary IDs.
struct Legacy {
    Model original;
    QMap<QString,QByteArray> files;
    QVector<QLineF> edges;
    QVector<int> rectangles, materialLayers;
    QVector<QVector<int>> corners, interfaces;
    QVector<QStringList> points, regions, attributes;
    QStringList records;
    QVector<int> pointLines,regionLines;
    bool editable=false;
    QString source;
    static Model read(const QString &poly);
    QString problem(const Model &model) const;
    void write(const Model &model,const QString &dir) const;
};
