#pragma once
#include <QStringList>
#include <QVector>
using Table=QVector<QStringList>;
struct Sheet {QString name, entry;};
QVector<Sheet> sheets(const QString &file);
Table loadSheet(const QString &file,const QString &entry);
Table delimited(QString text);
QVector<double> logarithmic(double start,double end,int count);
