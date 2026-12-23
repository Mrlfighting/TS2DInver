#include "window.h"
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QLabel>
#include <QPushButton>
#include <QProgressBar>
#include <QTemporaryDir>
#include <QSystemTrayIcon>
#include <QThread>
#include <QtCore/private/qzipwriter_p.h>
#include <cstdio>

namespace {
void until(std::function<bool()> done) {
    QElapsedTimer timer;
    timer.start();
    while(!done()) {
        QApplication::processEvents();
        ensure(timer.elapsed()<15000,"timeout");
        QThread::msleep(15);
    }
}
void choose(QString button,int option=0) {
    QTimer::singleShot(50,[button,option] {
        auto widget=QApplication::activeModalWidget();
        if(widget) {
            if(auto choice=widget->findChild<QComboBox*>()) choice->setCurrentIndex(option);
            for(auto b:widget->findChildren<QPushButton*>())
                if(b->text().startsWith(button)) {b->click();return;}
        }
        qFatal("Missing dialog action %s",qPrintable(button));
    });
}
}

int main(int argc,char **argv) try {
    QApplication app(argc,argv);
    app.setStyle("Fusion");
    ensure(argc==2,"Pass the lowblock case directory containing a previous forward.csv");
    const auto fixture=QFileInfo(app.arguments()[1]).absoluteFilePath();
    const auto bin=app.applicationDirPath();
    QTemporaryDir local(bin+"/../test project-XXXXXX"),remote;
    ensure(local.isValid() && remote.isValid(),"No temporary directory");
    const auto root=local.path(),fake=root+"/examples";
    auto model=Model::read(bin+"/../../examples/models/lowblock");
    model.write(fake+"/models/lowblock");
    auto observed=readFile(fixture+"/output/observed_data.txt");
    validateObserved(observed,model);
    bool rejected=false;
    try {validateObserved(observed.left(32),model);} catch(...) {rejected=true;}
    ensure(rejected,"Partial data accepted");
    qputenv("TS2D_FIXTURE",fixture.toUtf8());
    qputenv("PATH",QDir::toNativeSeparators(bin).toUtf8()+";"+qgetenv("PATH"));
    for(QString name:{"modelgen","mesh","forward","iag"})
        ensure(QFile::copy(bin+"/TaskStub.exe",fake+"/"+name+".exe"),"Missing TaskStub");

    Window w(root);
    w.setAttribute(Qt::WA_DontShowOnScreen);
    w.show();
    auto click=[&](QString text) {
        for(auto b:w.findChildren<QPushButton*>())
            if(b->text()==text && b->isEnabled()) {b->click();return;}
        ensure(false,"Missing button "+text);
    };
    auto ready=[&]{return w.findChild<QPushButton*>("primary")->isEnabled();};
    auto jobs=[&]{return QDir(root+"/out/jobs").entryList(QDir::Dirs|QDir::NoDotAndDotDot,QDir::Name);};
    auto latest=[&]{return root+"/out/jobs/"+jobs().last();};
    auto verify=[&](QString run,QByteArray state) {
        auto actual=readFile(run+"/task.txt").trimmed();
        if(actual!=state) qWarning().noquote()<<readFile(run+"/run.log");
        ensure(actual==state,"Unexpected task status "+actual);
    };
    click("开始正演");
    choose("后台运行");
    w.close();
    ensure(!w.isVisible() || w.isMinimized(),"Window did not background");
    auto tray=w.findChild<QSystemTrayIcon*>();
    if(tray->isSystemTrayAvailable()) ensure(tray->isVisible(),"Tray icon missing");
    until(ready);
    if(tray->isVisible()) {
        ensure(tray->toolTip().contains("独立正演完成"),"Tray completion missing");
        tray->activated(QSystemTrayIcon::Trigger);
        ensure(w.isVisible() && !tray->isVisible(),"Restore from tray failed");
        qInfo()<<"Tray restore and completion state passed";
    }
    auto first=latest();
    verify(first,"2 complete");
    w.showNormal();
    app.processEvents();
    choose("取消");
    click("开始反演");
    ensure(jobs().size()==1,"Cancel launched a process");
    choose("确认开始反演",1);
    click("开始反演");
    choose("取消");
    w.close();
    ensure(w.isVisible(),"Close cancel failed");
    bool progress=false;
    until([&] {
        auto value=w.findChild<QProgressBar*>()->value();
        if(value>0 && value<100) progress=true;
        return ready();
    });
    auto second=latest();
    verify(second,"3 complete");
    ensure(progress && readFile(second+"/run.log").contains("TEST INVERSION") &&
           readFile(second+"/input/observed_data.txt")==observed,"No progress/log/observations");
    ensure(QFile::exists(first+"/case/forward.node") && !readFile(first+"/case/inversion_settings.txt").contains("# observed\n1"),
           "Source case modified");
    qputenv("TS2D_TEST_STOP","1");
    choose("确认开始反演");
    click("开始反演");
    until([&]{return QFile::exists(latest()+"/case/RMS.txt") || ready();});
    auto third=latest();
    choose("停止并退出");
    w.close();
    until([&]{return !w.isVisible();});
    verify(third,"3 stopped");
    ensure(!QFile::exists(third+"/case/output/RMS.txt"),"Stopped job became complete");
    qInfo()<<"Window test passed: forward, background, inversion, progress, stop";

    Project project;
    project.runs={first,second,third};
    const QString folder=root+"/项目 A";
    project.save(folder,model);
    model.method=Method::AMT;
    model.layers[0].rho+=15;
    project.save(folder,model);
    for(int i=0;i<4;++i) {
        const bool mesh=i&1,result=i&2;
        const auto zip=root+"/"+QString::number(i)+".zip";
        const auto dest=remote.filePath("项目 B "+QString::number(i));
        project.pack(zip,mesh,result);
        Project::unpack(zip,dest);
        Project other;
        auto draft=other.open(dest);
        ensure(draft.input()==model.input() && draft.hz==model.hz && draft.method==Method::AMT,"Lost draft");
        ensure(other.runs.size()==(i?3:0),"Unexpected history");
        if(!i) continue;
        auto job=[&](QString original){return dest+"/runs/"+QDir(original).dirName();};
        auto m=Project::restore(job(first),draft,true),f=Project::restore(job(first),draft,false);
        ensure(bool(m)==mesh && bool(f)==result && (!f || !f->matches(draft)),"Result flags or stale state");
        ensure(bool(Project::restore(job(second),draft,true))==mesh,"Inversion mesh flag");
        ensure(QFile::exists(job(second)+"/case/output/RMS.txt")==result,"Inversion result flag");
        ensure(!Project::restore(job(third),draft,true),"Stopped job restored");
        ensure(readFile(job(second)+"/input/observed_data.txt")==observed,"Observation lost");
        rejected=false;
        try {Project::unpack(zip,dest);} catch(...) {rejected=true;}
        ensure(rejected,"Overwrite allowed");
    }
    Project external;
    auto result=std::make_shared<Run>();
    result->model=Model::read(fake+"/models/lowblock");
    result->dir=fixture;
    external.external=result;
    external.save(root+"/imported",model);
    ensure(external.runs.size()==1 && Project::restore(external.runs[0],model,false),"External history missing");
    auto bad=root+"/invalid.zip";
    QZipWriter z(bad);
    z.addFile("project.json",readFile(folder+"/project.json"));
    z.addFile("../outside.txt",QByteArray("no"));
    z.close();
    rejected=false;
    try {Project::unpack(bad,remote.filePath("invalid"));} catch(...) {rejected=true;}
    ensure(rejected && !QFile::exists(remote.filePath("outside.txt")) && !QFile::exists(remote.filePath("invalid")),
           "Invalid archive published");
    Project legacy;
    auto old=Model::open(bin+"/../../examples/lowblock.poly");
    old.fixed=true;
    legacy.save(root+"/legacy",old);
    legacy.pack(root+"/old.zip",false,false);
    Project::unpack(root+"/old.zip",remote.filePath("old"));
    auto reopened=legacy.open(remote.filePath("old"));
    ensure(reopened.preserve && reopened.fixed && reopened.input()==old.input(),"Legacy import failed");
    QThread::msleep(1800);
    ensure(!QFile::exists(third+"/case/child-survived.txt"),"Child process survived stop");
    qInfo()<<"ProjectCheck PASS"<<root<<"->"<<remote.path();
    return 0;
} catch(const std::exception &e) {
    qCritical().noquote()<<e.what();
    return 1;
}
