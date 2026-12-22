#pragma once
#include "data.h"
#include <QFile>
#include <QProcess>
#include <functional>
#include <memory>

enum class Action { Generate, Mesh, Forward };
struct Run {
    Model model;
    QString dir;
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
    void start(Action action, const Model &model);
    bool busy() const { return bool(current); }
    bool canStop() const { return current && stage==Action::Forward; }
    void stop();
    std::function<void(QString,int)> progress;
    std::function<void(bool,QString)> finished;
    std::shared_ptr<const Run> generated, meshed, solved;
    QString directory() const { return root; }
private:
    QString bin, jobs, root;
    QProcess process;
    QFile log;
    QByteArray partial;
    std::shared_ptr<Run> current;
    Action target{},stage{};
    bool stopped=false;
    void launch(Action action);
    void drain();
    void complete(int code,QProcess::ExitStatus status);
    void finish(bool ok,QString message);
};
