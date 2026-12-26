// 只运行真实的建模和剖分程序。检查区域编号、两次面积上限、自动加密及项目往返。
#include "window.h"
#include "check_paths.h"
#include "legacy.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QTimer>

int main(int argc,char **argv) try {
    QApplication app(argc,argv);
    app.setStyle("Fusion");
    app.setFont(QFont("Microsoft YaHei UI",10));
    const auto bin=QDir::cleanPath(app.applicationDirPath()+"/../../examples");
    QTemporaryDir tmp(checkDirectory("mesh")+"/case-XXXXXX");
    ensure(tmp.isValid(),"No test directory");
    const auto root=tmp.path();
    auto model=Model::read(bin+"/models/lowblock");
    auto old=Model::open(bin+"/lowblock.poly");
    Runner runner(bin,root+"/jobs");
    auto run=[&](const Model &m,Action action=Action::Mesh) {
        QEventLoop loop;
        bool done=false,ok=false;
        QString message;
        runner.progress=[](QString,int){};
        runner.finished=[&](bool success,QString text){done=true;ok=success;message=text;loop.quit();};
        runner.start(action,m);
        if(!done) loop.exec();
        ensure(ok,message+" "+QString::fromUtf8(readFile(runner.directory()+"/run.log").right(350)));
        if(action==Action::Mesh)
            qInfo()<<"Triangles"<<runner.meshed->coarse.cells.size()<<runner.meshed->fine.cells.size();
        return runner.directory()+"/case";
    };
    const auto automatic=run(model);
    ensure(runner.meshed->coarse.cells.size()==7865 && runner.meshed->fine.cells.size()==62707,"Template changed");
    auto same=model;
    model.mesh.grade=0;
    ensure(!runner.meshed->matches(model),"Grading changed without invalidating cache");
    auto defaults=Model::open(automatic).legacy;
    for(int i=0;i<defaults->regions.size();++i)
        same.mesh.areas.append({defaults->regions[i][4].toDouble(),defaults->forwardAreas[i]});
    const auto unchanged=run(same);
    for(QString file:{"inversion.node","inversion.ele","inversion.neigh","forward.node","forward.ele"})
        ensure(readFile(automatic+"/"+file)==readFile(unchanged+"/"+file),"Unedited custom values changed "+file);
    ensure(!runner.meshed->matches(Model::read(bin+"/models/lowblock")),"Custom limits reused after reset");
    const auto off=run(model);
    ensure(readFile(off+"/inversion.ele")==readFile(automatic+"/inversion.ele") &&
           runner.meshed->fine.cells.size()<62707,"Grading should affect forward mesh only");
    model.mesh.areas={{10955611,10955611},{10955611,10955611},{30000,15000},{500,300}};
    const auto custom=run(model);
    auto modified=Model::open(custom+"/2D_model.poly").legacy;
    ensure(modified->regions[3][4]=="500" && modified->forwardAreas[3]==300 && !modified->graded &&
           runner.meshed->coarse.cells.size()>7865,"Custom areas missing");
    model.mesh.grade=-1;
    const auto graded=run(model);
    ensure(readFile(graded+"/inversion.ele")==readFile(custom+"/inversion.ele") &&
           readFile(graded+"/forward.ele")!=readFile(custom+"/forward.ele"),"Custom plus grading");
    const auto original=run(old);
    ensure(runner.meshed->coarse.cells.size()==17764 && runner.meshed->fine.cells.size()==63864 &&
           old.legacy->stationStep==1 && old.legacy->airRegion==3,"Handwritten mesh changed");
    const CoreBounds lowblock{-1100,1100,1500};
    ensure(old.legacy->originalCore==lowblock && old.legacy->coreRegion==0,"Handwritten core detection");
    auto manual=old;
    manual.mesh.core=lowblock;
    const DomainBounds outer{-20000,20000,20000,20000};
    ensure(old.legacy->originalDomain==outer && old.legacy->stationNodes.size()==21,"Handwritten domain detection");
    manual.mesh.domain=outer;
    manual.mesh.stencil=1;
    ensure(!runner.meshed->matches(manual) && !old.sameGeometry(manual),"Core not part of cache key");
    auto repeat=run(manual);
    for(QString file:{"2D_model.poly","model_refinement.poly","inversion.node","inversion.ele","inversion.neigh","forward.node","forward.ele"})
        ensure(readFile(original+"/"+file)==readFile(repeat+"/"+file),"Original core changed "+file);
    manual.mesh.core=CoreBounds{-1300,1150,1800};
    auto moved=run(manual);
    ensure(Model::open(moved).legacy->originalCore==manual.mesh.core &&
           readFile(moved+"/model_refinement.poly")==readFile(original+"/model_refinement.poly") &&
           readFile(moved+"/inversion.ele")!=readFile(original+"/inversion.ele"),"Legacy core edit");
    manual.mesh.core=CoreBounds{-1300,1150,3100};
    ensure(!manual.coreProblem().isEmpty(),"Legacy seed conflict");
    auto bounded=model;
    bounded.mesh.core=lowblock;
    bounded.mesh.areas={{1000000,1000000},{1000000,1000000},{500,300},{500,300}};
    bounded.mesh.grade=0;
    const auto matched=run(bounded);
    ensure(runner.meshed->coarse.cells.size()==28488 && runner.meshed->fine.cells.size()==72730 &&
           Model::open(matched).legacy->originalCore==lowblock,"Template with handwritten limits");
    auto aligned=bounded;
    aligned.mesh.domain=outer;
    ensure(!runner.meshed->matches(aligned),"Domain missing from cache key");
    aligned.mesh.stencil=1;
    auto alignedMesh=run(aligned);
    auto generated=Model::open(alignedMesh).legacy;
    ensure(generated->originalDomain==outer && generated->stationStep==1 &&
           runner.meshed->coarse.cells.size()==17764 && runner.meshed->fine.cells.size()==63864,
           "Handwritten domain or stencil not applied");
    auto gradedAligned=aligned;
    gradedAligned.mesh.grade=-1;
    auto alignedFine=run(gradedAligned);
    ensure(readFile(alignedFine+"/inversion.ele")==readFile(alignedMesh+"/inversion.ele") &&
           readFile(alignedFine+"/model_refinement.poly").split('\n').first().trimmed()=="# MT_STATIONS_V1 1" &&
           runner.meshed->fine.cells.size()==88518,"Custom spacing not applied to station grading");
    auto invalid=aligned;
    invalid.mesh.stencil=150;
    ensure(!runner.meshed->model.sameGeometry(invalid) && !invalid.coreProblem().isEmpty(),"Stencil touches body");
    auto local=bounded;
    local.mesh.grade=-1;
    auto localMesh=run(local);
    ensure(readFile(localMesh+"/inversion.ele")==readFile(matched+"/inversion.ele") &&
           runner.meshed->fine.cells.size()==114518,"Station grading changed custom core");
    auto justCore=bounded;
    justCore.mesh.areas.clear();
    justCore.mesh.grade=-1;
    auto automaticAreas=run(justCore,Action::Generate);
    ensure(readFile(automaticAreas+"/model_refinement.poly")==readFile(automatic+"/model_refinement.poly") &&
           Model::open(automaticAreas).legacy->regions[2][4]==defaults->regions[2][4],"Core affected automatic caps");
    justCore.elevation=40;
    justCore.mesh.domain=DomainBounds{-18000,21000,23000,15000};
    justCore.mesh.stencil=2;
    auto elevated=Model::open(run(justCore,Action::Generate));
    ensure(elevated.legacy->points[7][2]=="-1460","Core depth must be relative to the survey line");
    ensure(elevated.legacy->points[1][2]=="-22960" && elevated.legacy->points[4][2]=="15040" &&
           elevated.legacy->stationStep==2,"Domain and stencil must be relative to ground");
    old.fixed=true;
    old.mesh.grade=1;
    ensure(!runner.meshed->matches(old) && !runner.meshed->model.sameGeometry(old),"Fixed mesh cache reused");
    auto withGrade=run(old);
    const auto originalRefinement=readFile(original+"/model_refinement.poly");
    ensure(readFile(withGrade+"/inversion.ele")==readFile(original+"/inversion.ele") &&
           readFile(withGrade+"/model_refinement.poly")=="# MT_STATIONS_V2 1 3"+originalRefinement.mid(originalRefinement.indexOf('\n')) &&
           runner.meshed->fine.cells.size()>63864,"Legacy station grading");
    old.mesh.areas={{500,300},{1000000,1000000},{1000000,1000000},{250,150}};
    old.mesh.core=CoreBounds{-1120,1150,1510};
    old.mesh.domain=DomainBounds{-17000,18000,19000,15000};
    old.mesh.stencil=0.5;
    auto changed=run(old);
    auto edited=Model::open(changed).legacy;
    ensure(edited->originalDomain==old.mesh.domain && edited->stationStep==0.5 &&
           edited->stationNodes.size()==21 && readFile(changed+"/model_refinement.poly").startsWith("# MT_STATIONS_V2 0.5 3\n"),
           "Handwritten domain or station change lost");
    ensure(runner.meshed->coarse.cells.size()>17764 && Model::open(changed).legacy->forwardAreas[3]==150,
           "Custom legacy mesh");
    old.write(root+"/export");
    auto exported=Model::open(root+"/export");
    ensure(exported.mesh.empty() && exported.legacy->graded && exported.legacy->regions[3][4]=="250" &&
           exported.legacy->forwardAreas[3]==150,"Standalone .poly export");
    for(auto m:{aligned,old}) {
        Project project;
        const auto path=root+(m.preserve?"/manual":"/auto");
        auto settings=m.mesh;
        m.mesh={};project.save(path,m);
        m.mesh=settings;project.save(path,m);
        project.pack(path+".zip",false,false);
        Project::unpack(path+".zip",path+"-restored");
        auto loaded=project.open(path+"-restored");
        ensure(loaded.mesh==settings,"Project lost settings");
        const auto replay=run(loaded,Action::Generate);
        auto source=m.preserve?changed:alignedMesh;
        for(QString file:{"2D_model.poly","model_refinement.poly"})
            ensure(readFile(replay+"/"+file)==readFile(source+"/"+file),"Reopened model changed areas");
        loaded.mesh={};
        project.save(path+"-restored",loaded);
        ensure(project.open(path+"-restored").mesh.empty(),"Cleared overrides restored after save");
    }
    model.layers={{80,300},{100,0}};
    model.mesh.core=CoreBounds{-1250,1100,1700};
    model.mesh.domain=DomainBounds{-21000,18000,20000,16000};
    model.mesh.stencil=1;
    model.mesh.areas.append({11000000,11000000});
    model.mesh.areas.append({5000,2500});
    model.mesh.areas.append({12000000,12000000});
    auto layers=Model::open(run(model,Action::Generate));
    ensure(layers.legacy->regions.size()==7 && layers.legacy->regions[5][4]=="5000" &&
           layers.legacy->forwardAreas[5]==2500,"Layer region IDs");
    ensure(layers.legacy->points[6][1]=="-1250" && layers.legacy->points[8][2]=="-1700","Layer core");
    ensure(layers.legacy->points.at(layers.legacy->points.size()-4)[1]=="-21000" &&
           layers.legacy->points.last()[1]=="18000","Layer endpoints did not follow domain");
    model.mesh.core=CoreBounds{-1250,1100,300};
    ensure(!model.coreProblem().isEmpty(),"Bottom touching an interface");

    Window w(QDir::cleanPath(bin+"/.."));
    w.setAttribute(Qt::WA_DontShowOnScreen);
    w.show();
    auto open=w.findChild<QPushButton*>("meshSettings");
    ensure(open,"Missing mesh settings");
    for(int attempt=0;attempt<3;++attempt) {
        QTimer::singleShot(250,[&] {
            auto dialog=app.activeModalWidget();
            auto mode=dialog?dialog->findChild<QComboBox*>("areaMode"):nullptr;
            if(!mode) qFatal("Missing settings dialog");
            auto table=dialog->findChild<QTableWidget*>("areaTable");
            auto grade=dialog->findChild<QCheckBox*>("stationGrading");
            auto buttons=dialog->findChild<QDialogButtonBox*>();
            auto core=dialog->findChild<QComboBox*>("coreMode");
            auto left=dialog->findChild<QLineEdit*>("coreLeft");
            auto right=dialog->findChild<QLineEdit*>("coreRight");
            auto depth=dialog->findChild<QLineEdit*>("coreDepth");
            auto domain=dialog->findChild<QCheckBox*>("customDomain");
            auto stencil=dialog->findChild<QCheckBox*>("customStencil");
            auto x1=dialog->findChild<QLineEdit*>("domainLeft");
            auto x2=dialog->findChild<QLineEdit*>("domainRight");
            auto z=dialog->findChild<QLineEdit*>("domainDepth");
            auto air=dialog->findChild<QLineEdit*>("domainAir");
            auto step=dialog->findChild<QLineEdit*>("stencilStep");
            if(!domain || !stencil || !step || !x1 || !x2 || !z || !air) qFatal("Missing domain controls");
            if(!table || table->rowCount()!=4 || !grade || !buttons || !core || !left || !right || !depth)
                qFatal("Incomplete settings");
            if(attempt==1) {
                if(!domain->isChecked() || !stencil->isChecked() || step->text()!="1" ||
                   x1->text()!="-20000" || x2->text()!="20000" || z->text()!="20000" || air->text()!="20000")
                    qFatal("Applied outer domain lost");
                if(core->currentIndex()!=1 || left->text()!="-1100" || right->text()!="1100" || depth->text()!="1500")
                    qFatal("Applied core settings lost");
                if(mode->currentIndex()!=1 || grade->isChecked() || table->item(3,3)->text()!="500")
                    qFatal("Applied mesh settings lost");
                buttons->button(QDialogButtonBox::Reset)->click();
            }
            if(mode->currentIndex()!=0 || !grade->isChecked() || core->currentIndex()!=0 ||
               !left->isReadOnly() || left->text()!="-1500" || depth->text()!="10060") qFatal("Defaults changed");
            if(stencil->isChecked() || domain->isChecked() || !step->isReadOnly() || !z->isReadOnly() ||
               x1->text()!="-50300" || air->text()!="25150" || step->text().toDouble()!=0.248535261)
                qFatal("Domain defaults changed");
            if(attempt) {buttons->button(QDialogButtonBox::Ok)->click();return;}
            core->setCurrentIndex(1);
            if(left->isReadOnly() || right->isReadOnly() || depth->isReadOnly()) qFatal("Core fields locked");
            left->setText("-1000");right->setText("1100");depth->setText("1500");
            buttons->button(QDialogButtonBox::Ok)->click();
            if(!dialog->isVisible()) qFatal("Boundary through station accepted");
            left->setText("-1100");depth->setText("650");
            buttons->button(QDialogButtonBox::Ok)->click();
            if(!dialog->isVisible()) qFatal("Bottom touching anomaly accepted");
            depth->setText("1500");
            domain->click();stencil->click();
            x1->setText("-20000");x2->setText("20000");air->setText("20000");
            z->setText("1500");step->setText("1");
            buttons->button(QDialogButtonBox::Ok)->click();
            if(!dialog->isVisible()) qFatal("Touching domain accepted");
            z->setText("20000");step->setText("0");
            buttons->button(QDialogButtonBox::Ok)->click();
            if(!dialog->isVisible()) qFatal("Zero step accepted");
            step->setText("1");
            mode->setCurrentIndex(1);
            table->item(3,3)->setText("-1");
            buttons->button(QDialogButtonBox::Ok)->click();
            if(!dialog->isVisible()) qFatal("Invalid area accepted");
            table->item(3,3)->setText("500");
            table->item(3,4)->setText("300");
            for(int i=0;i<3;++i) {
                table->item(i,3)->setText(i==2?"500":"1000000");
                table->item(i,4)->setText(i==2?"300":"1000000");
            }
            grade->click();
            if(argc==2) dialog->grab().save(app.arguments()[1]);
            buttons->button(QDialogButtonBox::Ok)->click();
        });
        open->click();
        if(!attempt) {
            QApplication::processEvents();
            bool canFit=false;
            for(auto b:w.findChildren<QPushButton*>())
                if(b->text()=="全域" && b->isVisible()) {b->click();canFit=true;}
            ensure(canFit,"Cannot show the full core on the model page");
            if(argc==2) w.grab().save(QFileInfo(app.arguments()[1]).absolutePath()+"/core-preview.png");
        }
    }
    qInfo()<<"MeshSettingsCheck PASS";
    return 0;
} catch(const std::exception &e) {qCritical().noquote()<<e.what();return 1;}
