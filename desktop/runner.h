#pragma once
#include "data.h"
#include <QFile>
#include <QProcess>
#include <QTimer>
#include <functional>
#include <memory>

enum class Action { Generate, Mesh, Forward, Invert };
// 单次反演的确认参数。初值和权重写入任务副本的参数文件，轮数作为命令行参数传给 iag.exe。
struct InversionOptions {
    bool bostick=false;
    double tmWeight=0.5;
    int maxIterations=15;
};
struct InversionProgress {
    int count=0;
    QByteArray rms;
};
InversionProgress readInversionProgress(const QString &fileName);
int completedInversionSteps(const QString &dir);
struct TaskGroup;
void validateObserved(const QByteArray &data,const Model &model);
// 单次计算的模型快照与结果。匹配时核对输入、频率及旧分区来源，避免把旧响应误当作当前数据。
struct Run {
    Model model;
    QString dir;
    bool archived=false;
    Mesh coarse, fine;
    Responses responses;
    bool matches(const Model &other) const {
        return model.preserve==other.preserve && (!model.preserve || model.legacy==other.legacy) &&
               model.input()==other.input() && model.hz==other.hz && model.mesh==other.mesh;
    }
};

class Runner {
public:
    Runner(QString bin, QString jobs);
    ~Runner();
    void start(Action action, const Model &model,const QByteArray &observed={},InversionOptions options={});
    QString plotProgram() const { return bin+"/plot.exe"; }
    QString modelProgram() const { return bin+"/modelgen.exe"; }
    void setJobs(QString path) { if(!busy()) jobs=path; }
    bool busy() const { return bool(current); }
    bool canStop() const { return current && !stopped; }
    bool cancelled() const { return stopped; }
    int stoppedSteps() const { return stoppedIterations; }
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
    int stoppedIterations=0;
    QFile log;
    QByteArray partial;
    std::shared_ptr<Run> current;
    // target 是用户请求的最终操作，stage 是当前子进程对应的步骤。自动绘图沿用同一反演任务。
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
