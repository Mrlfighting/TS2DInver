// 模型读写与几何校验测试，覆盖多种异常体、层界面和历史模型的兼容性。
#include "legacy.h"
#include "runner.h"
#include "tables.h"
#include <QtCore/private/qzipwriter_p.h>
#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QUuid>
#include <QDebug>

int main(int argc,char **argv) try {
    QCoreApplication app(argc,argv);
    QString root=QDir::cleanPath(app.applicationDirPath()+"/../..");
    auto bin=root+"/examples",out=root+"/out/checks/"+QUuid::createUuid().toString(QUuid::Id128);
    ensure(QDir().mkpath(out),"check directory");
    Runner runner(bin,out);
    auto execute=[&](Action action,Model m) {
        QEventLoop loop;bool end=false,pass=false;QString error;
        runner.progress=[](QString,int){};
        runner.finished=[&](bool ok,QString s){pass=ok;error=s;end=true;loop.quit();};
        runner.start(action,m);
        if(!end) loop.exec();
        qInfo().noquote()<<runner.directory()<<error;
        ensure(pass,error);
        if(action==Action::Forward) ensure(runner.solved && runner.solved->matches(m),"response");
        return runner.directory()+"/case";
    };
    auto roundtrip=[&](Model m) {
        auto dir=out+"/"+QUuid::createUuid().toString(QUuid::Id128);
        m.write(dir);
        Model saved=Model::open(dir);
        ensure(saved.input()==m.input() && saved.hz==m.hz,"round trip "+dir);
    };
    const QString xlsx=out+"/test.xlsx";
    QZipWriter zip(xlsx);
    zip.addFile("xl/_rels/workbook.xml.rels",QByteArray(R"(<Relationships><Relationship Id="r1" Type="a/worksheet" Target="worksheets/sheet1.xml"/><Relationship Id="r2" Type="a/worksheet" Target="/xl/worksheets/sheet2.xml"/></Relationships>)"));
    zip.addFile("xl/workbook.xml",QByteArray(R"(<workbook xmlns:r="urn:r"><sheets><sheet name="A" r:id="r1"/><sheet name="测线" r:id="r2"/></sheets></workbook>)"));
    zip.addFile("xl/sharedStrings.xml",QByteArray("<sst><si><t>距离</t></si></sst>"));
    zip.addFile("xl/worksheets/sheet2.xml",QByteArray(R"(<worksheet><sheetData><row><c r="B1" t="s"><v>0</v></c></row><row><c r="B2"><v>-200</v></c><c r="D2"><v>10</v></c></row></sheetData></worksheet>)"));
    zip.close();
    auto book=sheets(xlsx);ensure(book.size()==2 && book.last().name=="测线","sheets");
    auto data=loadSheet(xlsx,book.last().entry);
    ensure(data.size()==2 && data.first().value(1)=="距离" && data.last().value(3)=="10","xlsx");
    ensure(delimited("A,B\n\"1\",2").last()==QStringList{"1","2"} &&
           delimited("1\t\t3").first().size()==3 && delimited("-200   0").first().size()==2,"text");
    Model m=Model::read(bin+"/models/lowblock");
    roundtrip(m);
    if(argc==3 && app.arguments()[1]=="--tables") {
        auto dir=app.arguments()[2];
        auto workbook=dir+"/survey.xlsx";
        auto pages=sheets(workbook);
        ensure(pages.size()==2,"expected two worksheets");
        for(int i=0;i<2;++i) {
            auto excel=loadSheet(workbook,pages[i].entry);
            auto stem=dir+"/"+pages[i].name;
            auto csv=delimited(QString::fromUtf8(readFile(stem+".csv")));
            auto txt=delimited(QString::fromUtf8(readFile(stem+".txt")));
            auto reference=i?m.hz:m.xs;
            ensure(excel.size()==reference.size()+1 && excel.size()==csv.size() && csv.size()==txt.size(),"table size");
            for(int j=0;j<reference.size();++j)
                for(const auto *t:{&csv,&txt,&excel}) {
                    bool ok=false;
                    auto value=t->at(j+1).value(1).toDouble(&ok);
                    ensure(ok && value==reference[j],"table value");
                }
        }
        qInfo()<<"Tables PASS";
        return 0;
    }
    auto old=Model::open(bin+"/lowblock.poly");
    ensure(old.legacy->editable && old.bodies.size()==1 && old.bodies[0].depth==450,"legacy block");
    auto preserved=execute(Action::Generate,old);
    for(auto name:old.legacy->files.keys()) ensure(readFile(preserved+"/"+name)==old.legacy->files[name],"copy "+name);
    old.bodies[0].depth=600; old.hz={10};
    roundtrip(old);
    execute(Action::Mesh,old);
    old.fixed=true;old.bodies[0].rho=12;
    auto fixed=execute(Action::Forward,old);
    ensure(readFile(fixed+"/../run.log").contains("Reusing mesh"),"material-only reuse");
    old.preserve=false;old.fixed=false;
    auto adaptive=execute(Action::Forward,old);
    ensure(readFile(adaptive+"/model_refinement.poly").contains("MT_STATIONS_V1"),"adaptive");
    m.bodies.clear(); m.hz={100,1,10};m.xs={-500,-250,-50,0,200,500};
    roundtrip(m);execute(Action::Forward,m);
    m.layers={{50,300},{200,0}};
    roundtrip(m);
    auto layered=execute(Action::Forward,m);
    auto fromPoly=Model::open(layered+"/2D_model.poly");
    ensure(fromPoly.legacy->editable && fromPoly.layers.size()==2,"layer detection");
    fromPoly.layers[0].thickness=350;fromPoly.layers[1].rho=120;
    roundtrip(fromPoly);
    execute(Action::Mesh,fromPoly);
    m.hz=logarithmic(1,1000,5);
    m.bodies={{Body::Circle,20,-240,130,60,60,0,{}},
              {Body::Ellipse,35,100,510,140,70,30,{}},
              Body::polygon({{125,80},{200,190},{275,80}},300)};
    roundtrip(m);
    execute(Action::Mesh,m);
    m.bodies[0].depth=300;ensure(!m.problem().isEmpty(),"crossing");
    m.bodies[0].depth=130;m.bodies[0].center=200;ensure(!m.problem().isEmpty(),"overlap");
    if(argc>1) for(QString name:{"layer","ellipse"}) {
        auto archive=Model::read(app.arguments()[1]+"/"+name);
        roundtrip(archive);execute(Action::Generate,archive);
    }
    if(argc>1) {
        bool rejected=false;
        try { Model::read(app.arguments()[1]+"/anomaly3"); }
        catch(const std::exception &e) { rejected=QString::fromUtf8(e.what()).contains("相交"); }
        ensure(rejected,"archived anomaly3 touching corner");
    }
    qInfo()<<"ModelCheck PASS";
    return 0;
} catch(const std::exception &e) {qCritical().noquote()<<e.what();return 1;}
