// 工作流检查。以默认 lowblock 模板核对模型、网格和独立正演，模板网格数量与手写 lowblock.poly 不同。
#include "runner.h"
#include "check_paths.h"
#include <QCoreApplication>
#include <QDir>
#include <QTimer>
#include <QDebug>

int main(int argc,char **argv) try {
    QCoreApplication app(argc,argv);
    const QString root=QDir::cleanPath(app.applicationDirPath()+"/../..");
    const auto bin=root+"/examples";
    Model original=Model::read(bin+"/models/lowblock");
    ensure(original.xs.size()==21 && original.hz.size()==29 && original.bodies[0].depth==450,"lowblock template");
    Responses reference;
    if(argc>=2) {
        QString sample=QString::fromLocal8Bit(argv[1]);
        auto coarse=Mesh::read(sample+"/inversion"),fine=Mesh::read(sample+"/forward");
        reference=readResponses(sample+"/output/forward.csv",original);
        const auto &rows=reference;
        qInfo()<<coarse.cells.size()<<fine.cells.size()<<rows.size()*rows[0].size()*2;
        ensure(coarse.cells.size()==7865 && fine.cells.size()==62707 &&
               qAbs(rows[10][5][0].rho-53.140864)<1e-5 && qAbs(rows[10][5][0].phase-43.496837)<1e-5,"reference");
    }
    auto compare=[&](const Responses &rows) {
        if(reference.isEmpty()) return true;
        double rho=0,phase=0;
        for(int s=0;s<original.xs.size();++s) for(int i=0;i<original.hz.size();++i)
            for(int p=0;p<2;++p) {
                auto x=reference[s][i][p],y=rows[s][i][p];
                rho=qMax(rho,qAbs(y.rho-x.rho)/x.rho);
                phase=qMax(phase,qAbs(y.phase-x.phase));
            }
        qInfo()<<"max relative rho / absolute phase (deg)"<<rho<<phase;
        return rho<1e-7 && phase<1e-6;
    };
    if(argc==3) return compare(readResponses(QString::fromLocal8Bit(argv[2]),original))?0:1;
    Runner runner(bin,checkDirectory("workflow"));
    int test=0;
    Model changed=original;
    changed.bodies[0].depth=600;
    runner.progress=[](QString s,int){qInfo().noquote()<<s;};
    runner.finished=[&](bool ok,QString msg){
        qInfo().noquote()<<runner.directory()<<msg;
        auto dir=runner.directory()+"/case/";
        auto exists=[&](QString file){return QFile::exists(dir+file);};
        auto log=[&](){QFile f(runner.directory()+"/run.log");f.open(QFile::ReadOnly);return f.readAll();}();
        bool pass=ok && !log.contains("iag.exe") && exists("2D_model.poly");
        if(test==0) pass &= !exists("forward.node") && !exists("output") && !log.contains("mesh.exe");
        if(test==1) pass &= exists("forward.node") && !exists("output") && !log.contains("forward.exe");
        if(test==2) pass &= log.contains("Reusing mesh") && runner.solved &&
                            runner.solved->matches(original) && compare(runner.solved->responses);
        if(test==3) pass &= log.contains("modelgen.exe") && log.contains("mesh.exe") && runner.solved &&
                            runner.solved->matches(changed) && runner.solved->model.bodies[0].outline().boundingRect().bottom()==800;
        if(test==4) pass = !ok && runner.solved && runner.solved->matches(changed) && !exists("output");
        if(!pass) { qCritical()<<"FAILED"<<test; app.exit(1); return; }
        ++test;
        QTimer::singleShot(0,[&]{
            if(test==1) runner.start(Action::Mesh,original);
            if(test==2) runner.start(Action::Forward,original);
            if(test==3) runner.start(Action::Forward,changed);
            if(test==4) {runner.start(Action::Forward,changed); runner.stop();}
            if(test==5) {qInfo()<<"PASS";app.exit(0);}
        });
    };
    QTimer::singleShot(0,[&]{runner.start(Action::Generate,original);});
    return app.exec();
} catch(const std::exception &e) { qCritical()<<e.what(); return 1; }
