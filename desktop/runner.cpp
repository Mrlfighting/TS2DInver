#include "runner.h"
#include "legacy.h"
#include <QDir>
#include <QDateTime>
#include <QRegularExpression>
#include <QUuid>

Runner::Runner(QString bin,QString jobs):bin(bin),jobs(jobs) {
    process.setProcessChannelMode(QProcess::MergedChannels);
    auto env=QProcessEnvironment::systemEnvironment();
    env.insert("PATH",QDir::toNativeSeparators(bin)+";"+env.value("PATH"));
    process.setProcessEnvironment(env);
    QObject::connect(&process,&QProcess::readyReadStandardOutput,[this]{drain();});
    QObject::connect(&process,&QProcess::errorOccurred,[this](QProcess::ProcessError e){
        if(e==QProcess::FailedToStart) finish(false,process.errorString());
    });
    QObject::connect(&process,&QProcess::finished,[this](int c,QProcess::ExitStatus s){complete(c,s);});
}

void Runner::start(Action action,const Model &model) {
    if(busy()) return;
    stopped=false;
    target=action;
    current=std::make_shared<Run>();
    current->model=model;
    root=jobs+"/"+QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-")+
         QUuid::createUuid().toString(QUuid::Id128).left(8);
    current->dir=root+"/case";
    try {
        model.write(root+"/input");
        log.setFileName(root+"/run.log");
        ensure(log.open(QFile::WriteOnly),"无法保存运行日志");
        log.write(("Survey: "+model.methodName()+" | solver: MT / TEM | displacement: 0\n").toUtf8());
        const bool exact=meshed && meshed->matches(model);
        const bool materialOnly=model.preserve && model.fixed && meshed &&
            meshed->model.sameGeometry(model) && meshed->model.hz==model.hz;
        const bool reuse=action==Action::Forward && (exact || materialOnly);
        const bool existing=action==Action::Forward && !reuse && model.preserve && model.fixed &&
            model.input(true)==model.legacy->original.input(true) && model.hz==model.legacy->original.hz &&
            QFile::exists(model.legacy->source+"/forward.node");
        const bool cached=action!=Action::Generate && generated && generated->matches(model);
        if(model.preserve || reuse || cached) {
            const QString source=model.preserve?root+"/input":reuse?meshed->dir:generated->dir;
            ensure(QDir().mkdir(current->dir),"无法创建工作目录");
            auto copy=[&](QString from,QString f){
                ensure(QFile::copy(from+'/'+f,current->dir+'/'+f),"无法复用 "+f+"，请重新剖分");
            };
            for(QString f:{"2D_model.poly","model_attribute.poly","model_refinement.poly",
                           "frequency.txt","inversion_settings.txt"}) copy(source,f);
            if(model.preserve) log.write("Preserving regional settings\n");
            generated=current;
            if(action==Action::Generate) return finish(true,"模型文件已生成");
            if(reuse || existing) {
                QString meshDir=reuse?meshed->dir:model.legacy->source;
                log.write("Reusing mesh\n");
                for(QString f:{"inversion.node","inversion.ele","forward.node","forward.ele"}) copy(meshDir,f);
                if(QFile::exists(meshDir+"/inversion.neigh")) copy(meshDir,"inversion.neigh");
                current->fine=Mesh::read(current->dir+"/forward");
                current->coarse=Mesh::read(current->dir+"/inversion");
                if(existing) {
                    for(auto mesh:{&current->fine,&current->coarse}) {
                        auto &nodes=model.legacy->points;
                        ensure(mesh->nodes.size()>nodes.size(),"网格与原始模型节点不匹配");
                        for(int j=0;j<nodes.size();++j)
                            ensure(QLineF(mesh->nodes[j+1],QPointF(nodes[j][1].toDouble(),-nodes[j][2].toDouble())).length()<1e-4,
                                   "网格与原始模型坐标不匹配，请取消固定网格");
                    }
                }
                meshed=current;
                launch(Action::Forward);
            } else launch(Action::Mesh);
        } else launch(Action::Generate);
    } catch(const std::exception &e) { finish(false,QString::fromUtf8(e.what())); }
}

void Runner::launch(Action action) {
    stage=action;
    partial.clear();
    QString exe;
    QStringList args;
    process.setWorkingDirectory(action==Action::Generate ? root : current->dir);
    process.setStandardInputFile(QProcess::nullDevice());
    switch(action) {
    case Action::Generate:
        exe="modelgen.exe";
        args={"--simulation",root+"/input",current->dir};
        progress("正在生成 "+current->model.methodName()+" 模型文件",0);
        break;
    case Action::Mesh: {
        exe="mesh.exe";
        QFile in(current->dir+"/model.in");
        ensure(in.open(QFile::WriteOnly) && in.write("2D_model\n")==9,"无法写入 model.in");
        in.close();
        process.setStandardInputFile(in.fileName());
        progress("正在剖分嵌套网格",0);
        break;
    }
    case Action::Forward:
        exe="forward.exe";
        progress("正在准备独立正演",0);
        break;
    }
    log.write(("\n> "+exe+" "+args.join(' ')+'\n').toUtf8());
    log.flush();
    process.start(bin+"/"+exe,args);
}

void Runner::drain() {
    const auto data=process.readAllStandardOutput();
    if(data.isEmpty()) return;
    log.write(data); log.flush();
    if(stage!=Action::Forward || stopped) return;
    partial+=data;
    static const QRegularExpression rx(R"(^\[(\d+)/(\d+)\]\s+(\S+) Hz)");
    int pos;
    while((pos=partial.indexOf('\n'))>=0) {
        auto match=rx.match(QString::fromUtf8(partial.left(pos)));
        partial.remove(0,pos+1);
        if(match.hasMatch()) {
            const int total=match.captured(2).toInt();
            if(total>0) progress(QString("正演 %1 / %2　%3 Hz").arg(match.captured(1),match.captured(2),match.captured(3)),
                                  100*(match.captured(1).toInt()-1)/total);
        }
    }
}

void Runner::complete(int code,QProcess::ExitStatus status) {
    drain();
    if(stopped) return finish(false,"正演已停止，本次结果未完成");
    if(code || status!=QProcess::NormalExit)
        return finish(false,QString("运行失败（%1），请查看 run.log").arg(code));
    try {
        if(stage==Action::Generate) {
            generated=current;
            if(target==stage) return finish(true,"模型文件已生成");
            launch(Action::Mesh);
        } else if(stage==Action::Mesh) {
            current->coarse=Mesh::read(current->dir+"/inversion");
            current->fine=Mesh::read(current->dir+"/forward");
            meshed=current;
            if(target==stage) return finish(true,"嵌套网格已生成");
            launch(Action::Forward);
        } else {
            current->responses=readResponses(current->dir+"/output/forward.csv",current->model);
            solved=current;
            finish(true,"独立正演完成");
        }
    } catch(const std::exception &e) { finish(false,QString::fromUtf8(e.what())); }
}

void Runner::stop() {
    if(canStop()) { stopped=true; process.kill(); }
}
void Runner::finish(bool ok,QString message) {
    if(log.isOpen()) {
        log.write(("\n"+message+"\n").toUtf8());
        log.close();
    }
    current.reset();
    finished(ok,message);
}
