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
    QVector<double> forwardAreas;
    bool graded=false;
    int airRegion=0;
    double stationStep=0;
    bool editable=false;
    std::optional<CoreBounds> originalCore;
    std::optional<DomainBounds> originalDomain;
    QVector<std::array<int,3>> stationNodes;
    std::array<int,4> coreNodes{}; // 左上、左下、右下、右上，按 points 的下标
    int coreRegion=-1;
    QString coreProblem(const CoreBounds &bounds, const MeshSettings &settings={}) const;
    QString source;
    static Model read(const QString &poly);
    QString problem(const Model &model) const;
    void write(const Model &model,const QString &dir,bool applyMesh) const;
};
