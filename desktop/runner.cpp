#include "runner.h"
#include "legacy.h"
#include <QDir>
#include <QDateTime>
#include <QRegularExpression>
#include <QUuid>
#include <QSaveFile>
#include <QTextStream>
#include <cmath>
#include <qt_windows.h>

// Create each process inside the job so even a rapidly spawned Triangle is contained.
#ifndef PROC_THREAD_ATTRIBUTE_JOB_LIST
#define PROC_THREAD_ATTRIBUTE_JOB_LIST ProcThreadAttributeValue(13,FALSE,TRUE,FALSE)
#endif
// 将同一任务的子进程放入 Windows 作业对象，停止时一并终止 mesh.exe 启动的 Triangle。
struct TaskGroup {
    HANDLE job=nullptr;
    QByteArray storage;
    STARTUPINFOEXW info{};
    ~TaskGroup() {
        if(info.lpAttributeList) DeleteProcThreadAttributeList(info.lpAttributeList);
        if(job) CloseHandle(job);
    }
    void init() {
        const QString error="无法为本次任务创建独立 Windows 作业";
        job=CreateJobObjectW(nullptr,nullptr);
        JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
        limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        ensure(job && SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof(limits)),error);
        SIZE_T bytes=0;
        InitializeProcThreadAttributeList(nullptr,1,0,&bytes);
        storage.resize(bytes);
        auto list=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
        ensure(InitializeProcThreadAttributeList(list,1,0,&bytes),error);
        info.lpAttributeList=list;
        ensure(UpdateProcThreadAttribute(list,0,PROC_THREAD_ATTRIBUTE_JOB_LIST,&job,sizeof(job),nullptr,nullptr),error);
    }
    void attach(QProcess::CreateProcessArguments *args) {
        info.StartupInfo=*args->startupInfo;
        info.StartupInfo.cb=sizeof(info);
        args->startupInfo=&info.StartupInfo;
        args->flags|=EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW;
    }
};

void validateObserved(const QByteArray &data,const Model &model) {
    QTextStream in(data);
    const auto count=2LL*model.xs.size()*model.hz.size();
    ensure(in.readLine().trimmed().toLongLong()==count,
           QString("观测数据首行应为 %1，按 TE、TM 分组").arg(count));
    for(qint64 i=0;i<count;++i) {
        auto fields=in.readLine().simplified().split(' ');
        bool a=false,b=false;
        double rho=fields.value(0).toDouble(&a),phase=fields.value(1).toDouble(&b);
        ensure(fields.size()==2 && a && b && std::isfinite(rho) && rho>0 && std::isfinite(phase) && phase!=0,
               QString("观测文件第 %1 行需要正视电阻率和非零相位").arg(i+2));
    }
    ensure(in.readAll().trimmed().isEmpty(),"观测文件有多余记录");
}

static void replaceInCase(const QString &path,const QByteArray &data) {
    QSaveFile file(path);
    ensure(file.open(QFile::WriteOnly) && file.write(data)==data.size() && file.commit(),"写入失败 "+path);
}

Runner::~Runner() {
    process.disconnect();
    process.setCreateProcessArgumentsModifier({});
    group.reset();
    if(process.state()!=QProcess::NotRunning) process.waitForFinished(3000);
}

static void recordTask(const QString &root,Action action,const QByteArray &state) {
    replaceInCase(root+"/task.txt",QByteArray::number(int(action))+" "+state+"\n");
}

Runner::Runner(QString bin,QString jobs):bin(bin),jobs(jobs) {
    process.setCreateProcessArgumentsModifier([this](auto *args){group->attach(args);});
    monitor.setInterval(500);
    QObject::connect(&monitor,&QTimer::timeout,[this]{pollInversion();});
    process.setProcessChannelMode(QProcess::MergedChannels);
    auto env=QProcessEnvironment::systemEnvironment();
    env.insert("PATH",QDir::toNativeSeparators(bin)+";"+env.value("PATH"));
    process.setProcessEnvironment(env);
    QObject::connect(&process,&QProcess::readyReadStandardOutput,[this]{drain();});
    QObject::connect(&process,&QProcess::errorOccurred,[this](QProcess::ProcessError e){
        if(e==QProcess::FailedToStart) {
            if(plotting) finish(true,"反演完成，绘图程序启动失败 · "+process.errorString());
            else finish(false,process.errorString());
        }
    });
    QObject::connect(&process,&QProcess::finished,[this](int c,QProcess::ExitStatus s){complete(c,s);});
}

// 为本次任务创建独立的输入快照和 case 工作目录。根据目标操作以及已有网格能否复用，决定从哪一步启动。
void Runner::start(Action action,const Model &model,const QByteArray &observed,InversionOptions options) {
    if(busy()) return;
    stopped=false;
    stoppedIterations=0;
    plotting=false;
    initial=options;
    target=action;
    current=std::make_shared<Run>();
    current->model=model;
    root=jobs+"/"+QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-")+
         QUuid::createUuid().toString(QUuid::Id128).left(8);
    current->dir=root+"/case";
    try {
        if(action==Action::Invert) ensure(initial.maxIterations>0,"最大迭代次数须为正整数");
        if(action==Action::Invert && initial.bostick)
            ensure(initial.tmWeight>=0 && initial.tmWeight<=1,"TM 权重须在 0 到 1 之间");
        model.write(root+"/input",true);
        recordTask(root,action,"running");
        if(action==Action::Invert && !observed.isEmpty()) {
            validateObserved(observed,model);
            saveFile(root+"/input/observed_data.txt",observed);
        }
        group=std::make_unique<TaskGroup>();
        group->init();
        log.setFileName(root+"/run.log");
        ensure(log.open(QFile::WriteOnly),"无法保存运行日志");
        log.write(("Survey: "+model.methodName()+" | solver: MT / TEM | displacement: 0\n").toUtf8());
        const bool exact=meshed && meshed->matches(model);
        const bool materialOnly=model.preserve && model.fixed && meshed &&
            meshed->model.sameGeometry(model) && meshed->model.hz==model.hz;
        const bool solving=action==Action::Forward || action==Action::Invert;
        const bool reuse=solving && (exact || materialOnly) && !meshed->archived &&
            (action!=Action::Invert || QFile::exists(meshed->dir+"/inversion.neigh"));
        const bool existing=solving && !reuse && model.preserve && model.fixed && model.mesh.empty() &&
            (action!=Action::Invert || QFile::exists(model.legacy->source+"/inversion.neigh")) &&
            model.input(true)==model.legacy->original.input(true) && model.hz==model.legacy->original.hz &&
            QFile::exists(model.legacy->source+"/forward.node");
        const bool cached=action!=Action::Generate && generated && generated->matches(model);
        if(model.preserve || reuse || cached) {
            const QString source=model.preserve?root+"/input":reuse?meshed->dir:generated->dir;
            ensure(QDir().mkdir(current->dir),"无法创建工作目录");
            auto copy=[&](QString from,QString f){
                ensure(QFile::copy(from+'/'+f,current->dir+'/'+f),"无法复用 "+f+"，请重新剖分");
            };
            if(model.preserve && !model.mesh.empty()) model.legacy->write(model,current->dir,true);
            else for(QString f:{"2D_model.poly","model_attribute.poly","model_refinement.poly",
                                "frequency.txt","inversion_settings.txt"}) copy(source,f);
            if(model.preserve) log.write(model.mesh.empty()?"Preserving regional settings\n":
                                         "Preserving region IDs with mesh overrides from input/ts2d-mesh.txt\n");
            if(target!=Action::Invert) generated=current;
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
                if(target!=Action::Invert) meshed=current;
                launch(target);
            } else launch(Action::Mesh);
        } else launch(Action::Generate);
    } catch(const std::exception &e) { finish(false,QString::fromUtf8(e.what())); }
}

// 设置当前步骤的程序、工作目录和参数。只有反演步骤写入本次确认的观测来源、初值及迭代上限。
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
    case Action::Invert: {
        exe="iag.exe";
        args={"--max-iterations",QString::number(initial.maxIterations)};
        ensure(QFile::exists(current->dir+"/inversion.neigh"),"缺少反演邻接文件，请重新剖分");
        auto source=root+"/input/observed_data.txt";
        const bool observed=QFile::exists(source);
        if(observed) ensure(QFile::copy(source,current->dir+"/observed_data.txt"),"无法复制观测文件");
        const auto fields=initial.bostick ? "1 "+QByteArray::number(initial.tmWeight,'g',17) : QByteArray("0 0.5");
        replaceInCase(current->dir+"/inversion_settings.txt",
            QByteArray("# inversion settings\n# method\nMT\n# mode\nTEM\n# phase\n1\n# observed\n")+
            (observed?"1":"0")+"\n# noise\n0\n# initial\n"+fields+'\n');
        log.write("Initial model: "+fields+'\n');
        iterations=0;
        progress("反演 · 准备初始模型",0);
        monitor.start();
        break;
    }
    }
    log.write(("\n> "+exe+" "+args.join(' ').replace(root+"/","")+'\n').toUtf8());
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

// 只统计从第 1 轮起连续、已写完换行符的记录，忽略初始 RMS 和正在追加的半行。
InversionProgress readInversionProgress(const QString &fileName) {
    QFile file(fileName);
    if(!file.open(QFile::ReadOnly)) return {};
    auto header=file.readLine(256).simplified();
    if(header.startsWith("The initial RMS is ")) header=file.readLine(256).simplified();
    if(header!="Iterations RMS") return {};
    InversionProgress result;
    // Only consume complete, consecutive records while iag appends the file.
    while(!file.atEnd()) {
        const auto line=file.readLine(256);
        if(!line.endsWith('\n')) break;
        auto row=line.simplified().split(' ');
        bool ok=false;
        double value=row.value(1).toDouble(&ok);
        if(row.size()!=2 || !ok || !std::isfinite(value) || value<0 || row[0].toInt()!=result.count+1) break;
        ++result.count;
        result.rms=row[1];
    }
    return result;
}

// 停止后从第 1 轮起核实计时标记与三份绘图数据，遇到缺失就截断，防止未完成轮次进入最小 RMS 计算。
int completedInversionSteps(const QString &dir) {
    const auto final=dir+"/output/RMS.txt";
    const int count=readInversionProgress(QFile::exists(final)?final:dir+"/RMS.txt").count;
    for(int i=0;i<count;++i) {
        const auto prefix=dir+'/'+QString::number(i+1)+'/';
        // iag moves time-iter.txt last, after the model, response and RMS are closed.
        for(const char *file:{"time-iter.txt","x_INV_model.dat","y_INV_model.dat","color_INV_res.dat"})
            if(QFileInfo(prefix+file).size()<=0) return i;
    }
    return count;
}

void Runner::pollInversion() {
    if(!current || stopped || plotting) return;
    const auto live=current->dir+"/RMS.txt";
    auto result=readInversionProgress(QFile::exists(live)?live:current->dir+"/output/RMS.txt");
    if(result.count<=iterations ||
       QFileInfo(current->dir+'/'+QString::number(result.count)+"/time-iter.txt").size()<=0) return;
    iterations=result.count;
    progress(QString("反演 · 已完成 %1 / %2 轮 · RMS %3").arg(iterations).arg(initial.maxIterations)
             .arg(QString::fromLatin1(result.rms)),int(100LL*iterations/initial.maxIterations));
}

// 进程结束后推进到下一步，或记录最终状态。反演正常结束才自动绘图，绘图失败仍可单独重试。
void Runner::complete(int code,QProcess::ExitStatus status) {
    drain();
    if(plotting) {
        const bool ready=!stopped && !code && status==QProcess::NormalExit &&
                         QFileInfo(current->dir+"/plots/index.html").size()>0;
        return finish(true,ready?QString("反演完成 · %1 轮 · 可查看反演结果").arg(initial.maxIterations):
                      stopped?"反演完成 · 已停止绘图":"反演完成 · 绘图失败，可重试或查看日志");
    }
    if(stopped) {
        if(stage==Action::Invert) {
            stoppedIterations=completedInversionSteps(current->dir);
            return finish(false,stoppedIterations
                ? QString("反演已停止 · 已完成 %1 / %2 轮 · 可查看反演结果").arg(stoppedIterations).arg(initial.maxIterations)
                : QString("反演已停止 · 尚无完整轮次可查看"));
        }
        return finish(false,"任务已停止，本次结果未完成");
    }
    if(code || status!=QProcess::NormalExit)
        return finish(false,QString("运行失败（%1），请查看 run.log").arg(code));
    try {
        if(stage==Action::Generate) {
            if(target!=Action::Invert) generated=current;
            if(target==stage) return finish(true,"模型文件已生成");
            launch(Action::Mesh);
        } else if(stage==Action::Mesh) {
            current->coarse=Mesh::read(current->dir+"/inversion");
            current->fine=Mesh::read(current->dir+"/forward");
            if(target!=Action::Invert) meshed=current;
            if(target==stage) return finish(true,"嵌套网格已生成");
            launch(target);
        } else {
            if(stage==Action::Invert) {
                monitor.stop();
                pollInversion();
                ensure(readInversionProgress(current->dir+"/output/RMS.txt").count==initial.maxIterations,
                       QString("反演未生成完整的 %1 轮 RMS 记录，请检查运行目录").arg(initial.maxIterations));
                plotting=true;
                progress("反演完成 · 正在生成反演图",100);
                log.write("\n> plot.exe\n");
                log.flush();
                process.start(plotProgram(),QStringList{});
                return;
            }
            current->responses=readResponses(current->dir+"/output/forward.csv",current->model);
            solved=current;
            finish(true,"独立正演完成");
        }
    } catch(const std::exception &e) { finish(false,QString::fromUtf8(e.what())); }
}

void Runner::stop() {
    if(!canStop()) return;
    stopped=true;
    if(!group || !TerminateJobObject(group->job,1)) process.kill();
}
void Runner::finish(bool ok,QString message) {
    monitor.stop();
    group.reset();
    if(QDir(root).exists()) {
        try { recordTask(root,target,ok?"complete":stopped?"stopped":"failed"); }
        catch(const std::exception &e) { message+=" · "+QString::fromUtf8(e.what()); }
    }
    if(log.isOpen()) {
        log.write(("\n"+message+"\n").toUtf8());
        log.close();
    }
    current.reset();
    finished(ok,message);
}
