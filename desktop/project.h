#pragma once
#include "runner.h"

struct Project {
    QString dir;
    QStringList runs;
    std::shared_ptr<const Run> external;
    Model open(const QString &path);
    void save(const QString &path,const Model &draft);
    void pack(const QString &zip,bool meshes,bool results) const;
    static void unpack(const QString &zip,const QString &destination);
    static QString taskName(const QString &root);
    static std::shared_ptr<Run> restore(const QString &root,const Model &draft,bool mesh);
};
