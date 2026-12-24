#pragma once
#include "data.h"
#include <QFile>
#include <QProcess>
#include <QTimer>
#include <functional>
#include <memory>

enum class Action { Generate, Mesh, Forward, Invert };
struct InversionOptions {
    bool bostick=false;
    double tmWeight=0.5;
};
struct InversionProgress {
    int count=0;
    QByteArray rms;
};
InversionProgress readInversionProgress(const QString &fileName);
struct TaskGroup;
void validateObserved(const QByteArray &data,const Model &model);
struct Run {
    Model model;
    QString dir;
    bool archived=false;
    Mesh coarse, fine;
    Responses responses;
    bool matches(const Model &other) const {
        return model.preserve==other.preserve && (!model.preserve || model.legacy==other.legacy) &&
               model.input()==other.input() && model.hz==other.hz;
    }
};

class Runner {
public:
    Runner(QString bin, QString jobs);
    ~Runner();
    void start(Action action, const Model &model,const QByteArray &observed={},InversionOptions options={});
    QString plotProgram() const { return bin+"/plot.exe"; }
    void setJobs(QString path) { if(!busy()) jobs=path; }
    bool busy() const { return bool(current); }
    bool canStop() const { return current && !stopped; }
    bool cancelled() const { return stopped; }
    void stop();
    std::function<void(QString,int)> progress;
    std::function<void(bool,QString)> finished;
    std::shared_ptr<const Run> generated, meshed, solved;
    QString directory() const { return root; }
private:
    QString bin, jobs, root;
    std::unique_ptr<TaskGroup> group;
    QProcess process;
    QTimer monitor;
    int iterations=0;
    QFile log;
    QByteArray partial;
    std::shared_ptr<Run> current;
    Action target{},stage{};
    InversionOptions initial;
    bool plotting=false;
    bool stopped=false;
    void launch(Action action);
    void drain();
    void pollInversion();
    void complete(int code,QProcess::ExitStatus status);
    void finish(bool ok,QString message);
};
