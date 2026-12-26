// 项目工作流回归测试。在临时目录用 TaskStub 控制输出时序，调用真实 plot.exe 验证停止、补画和项目打包恢复。
#include "window.h"
#include "check_paths.h"
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QLabel>
#include <QLineEdit>
#include <QDialogButtonBox>
#include <QDesktopServices>
#include <QTextBrowser>
#include <QPushButton>
#include <QProgressBar>
#include <QSpinBox>
#include <QMenu>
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
void choose(QString button,int option=0,bool bostick=false,int iterations=0) {
    QTimer::singleShot(50,[button,option,bostick,iterations] {
        auto widget=QApplication::activeModalWidget();
        if(widget) {
            if(auto choice=widget->findChild<QComboBox*>()) choice->setCurrentIndex(option);
            if(iterations) {
                auto limit=widget->findChild<QSpinBox*>("maxIterations");
                if(!limit || limit->minimum()!=1 || limit->value()!=15) qFatal("Iteration defaults");
                limit->setValue(iterations);
            }
            if(bostick) {
                auto model=widget->findChild<QComboBox*>("initialModel");
                auto weight=widget->findChild<QLineEdit*>("tmWeight");
                if(!model || !weight || weight->isEnabled()) qFatal("Initial model defaults");
                model->setCurrentIndex(1);
                weight->setText("1.1");
                if(!weight->isEnabled() || widget->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok)->isEnabled())
                    qFatal("TM validation failed");
                weight->setText("0.25");
            }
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
    const auto tests=checkDirectory("project");
    QTemporaryDir local(tests+"/test project-XXXXXX"),remote(tests+"/import-XXXXXX");
    ensure(local.isValid() && remote.isValid(),"No temporary directory");
    const auto root=local.path(),fake=root+"/examples";
    const auto log=root+"/test-rms.txt";
    saveFile(log,"Iterations RMS\n1 2.1e-3\n2 0.");
    ensure(readInversionProgress(log).count==1,"Counted a partial line");
    QFile append(log);
    const QByteArray tail="12\r\n4 0.02\r\n";
    ensure(append.open(QFile::Append) && append.write(tail)==tail.size(),"Append RMS");
    append.close();
    ensure(readInversionProgress(log).count==2,"Accepted an iteration gap");
    ensure(readInversionProgress(bin+"/../../validation/TEM-14-20261218/RMS.txt").count==14,"Real RMS header");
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
    ensure(QFile::copy(bin+"/../../examples/plot.exe",fake+"/plot.exe"),"Missing plot.exe");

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
    choose("确认开始反演",1,true,31);
    click("开始反演");
    choose("取消");
    w.close();
    ensure(w.isVisible(),"Close cancel failed");
    bool progress=false;
    until([&] {
        auto value=w.findChild<QProgressBar*>()->value();
        for(auto label:w.findChildren<QLabel*>())
            if(value>0 && value<100 && label->text().contains("/ 31 轮")) progress=true;
        return ready();
    });
    auto second=latest();
    verify(second,"3 complete");
    ensure(readFile(second+"/case/input/inversion_settings.txt").endsWith("1 0.25\n"),"Incorrect Bostick settings");
    const auto plots=second+"/case/plots";
    auto html=readFile(plots+"/index.html");
    ensure(html.contains("\"initial\":\"Bostick\"") && html.contains("\"step\":31,") &&
           QDir(plots+"/svg").entryList({"*.svg"}).size()==14 &&
           QFile::exists(plots+"/svg/paper-1.svg") && QFile::exists(plots+"/svg/matlab-initial.svg"),
           "Actual plot executable did not render the Bostick result");
    // Capture the browser request in-process, including on-demand rendering.
    QTextBrowser viewer;
    QDesktopServices::setUrlHandler("file",&viewer,"setSource");
    click("查看反演结果");
    ensure(viewer.source().toLocalFile()==plots+"/index.html","Wrong preview URL");
    ensure(QFile::rename(plots+"/index.html",plots+"/previous.html"),"Preview fixture");
    click("查看反演结果");
    QDesktopServices::unsetUrlHandler("file");
    ensure(readFile(plots+"/index.html")==html,"Preview could not be regenerated");
    ensure(progress && readFile(second+"/run.log").contains("TEST INVERSION") &&
           readFile(second+"/input/observed_data.txt")==observed,"No progress/log/observations");
    ensure(QFile::exists(first+"/case/forward.node") && !readFile(first+"/case/inversion_settings.txt").contains("# observed\n1"),
           "Source case modified");
    // Missing plot.exe must not change a completed inversion into a failed task.
    ensure(QFile::rename(fake+"/plot.exe",fake+"/disabled.exe"),"Test plot rename");
    Runner noPlot(fake,root+"/no-plot");
    bool completed=false;
    noPlot.progress=[](QString,int){};
    noPlot.finished=[&](bool ok,QString message){completed=ok && message.contains("绘图");};
    noPlot.start(Action::Invert,model);
    until([&]{return !noPlot.busy();});
    verify(noPlot.directory(),"3 complete");
    ensure(completed && readInversionProgress(noPlot.directory()+"/case/output/RMS.txt").count==15 &&
           readFile(noPlot.directory()+"/case/input/inversion_settings.txt").endsWith("0 0.5\n"),
           "Plot failure affected inversion or default settings");
    ensure(QFile::rename(fake+"/disabled.exe",fake+"/plot.exe"),"Test plot restore");
    auto previewVisible=[&] {
        for(auto b:w.findChildren<QPushButton*>())
            if(b->text()=="查看反演结果") return b->isVisible() && b->isEnabled();
        return false;
    };
    saveFile(fake+"/stop-second","test");
    choose("确认开始反演");
    click("开始反演");
    until([&]{return QFile::exists(latest()+"/case/paused.txt") || ready();});
    auto third=latest();
    click("停止任务");
    until(ready);
    verify(third,"3 stopped");
    ensure(previewVisible() && completedInversionSteps(third+"/case")==1,"Stopped preview not available");
    QDesktopServices::setUrlHandler("file",&viewer,"setSource");
    click("查看反演结果");
    auto partial=third+"/case/plots/index.html";
    auto stoppedHtml=readFile(partial);
    ensure(viewer.source().toLocalFile()==partial && stoppedHtml.contains("\"step\":1,") &&
           !stoppedHtml.contains("\"step\":2,"),"Incomplete iteration displayed");
    ensure(QFile::rename(partial,partial+".previous"),"Stopped preview fixture");
    QAction *history=nullptr;
    for(auto b:w.findChildren<QPushButton*>()) if(b->text()=="项目" && b->menu())
        for(auto item:b->menu()->actions()) if(item->text().startsWith("任务记录")) history=item;
    ensure(history,"Missing history action");
    choose("查看");
    history->trigger();
    QDesktopServices::unsetUrlHandler("file");
    ensure(readFile(partial)==stoppedHtml && previewVisible(),"Stopped preview history failed");
    ensure(QFile::rename(fake+"/stop-second",fake+"/stop-first"),"Stop fixture");
    choose("确认开始反演");
    click("开始反演");
    until([&]{return QFile::exists(latest()+"/case/paused.txt") || ready();});
    auto fourth=latest();
    click("停止任务");
    until(ready);
    verify(fourth,"3 stopped");
    ensure(!previewVisible() && completedInversionSteps(fourth+"/case")==0,"Empty preview enabled");
    choose("确认开始反演");
    click("开始反演");
    until([&]{return QFile::exists(latest()+"/case/paused.txt") || ready();});
    choose("停止并退出");
    w.close();
    until([&]{return !w.isVisible();});
    verify(latest(),"3 stopped");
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
        ensure(QFile::exists(job(second)+"/case/31/time-iter.txt")==result,"Iteration beyond 30 lost");
        ensure(completedInversionSteps(job(third)+"/case")==int(result),"Stopped archive result flag");
        for(QString file:{"initial_model.dat","bostick_points.dat"})
            ensure(QFile::exists(job(second)+"/case/input/"+file)==result,"Bostick result flag");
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
