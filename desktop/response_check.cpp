// 用已有 forward.csv 离屏检查正演曲线与拟断面的联动，避免重复运行求解器。
// Offline checks of the two views. This executable never starts the solver.
#include "window.h"
#include "check_paths.h"
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QLabel>
#include <QMouseEvent>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTimer>
#include <QDialog>
#include <QTableWidget>
#include <cstdio>

int main(int argc,char **argv) try {
    QApplication app(argc,argv);
    app.setStyle("Fusion"); app.setFont(QFont("Microsoft YaHei UI",10));
    const auto root=QDir::cleanPath(app.applicationDirPath()+"/../..");
    ensure(argc>=2,"ResponseCheck <lowblock/output/forward.csv> [other/output/forward.csv ...]");
    const auto screenshots=checkDirectory("response");
    Window w(root);
    w.setAttribute(Qt::WA_DontShowOnScreen);
    w.resize(1200,790);w.show();
    auto capture=[&](QString name) {
        app.processEvents();
        ensure(w.grab().save(screenshots+"/"+name+".png"),"Screenshot failed");
    };
    auto click=[&](const QString &text){
        for(auto button:w.findChildren<QPushButton*>())
            if(button->text()==text && button->isVisible()) {button->click();return;}
        ensure(false,text);
    };
    auto quantity=w.findChild<QComboBox*>("quantity");
    auto station=w.findChild<QComboBox*>("station");
    auto frequency=w.findChild<QComboBox*>("frequency");
    auto method=w.findChild<QComboBox*>("method");
    auto smooth=w.findChild<QCheckBox*>("smooth");
    auto readout=w.findChild<QLabel*>("readout");
    auto plot=w.findChild<QWidget*>("plot");
    ensure(quantity && station && frequency && method && smooth && readout && plot,"Controls");
    const auto csv=app.arguments()[1];
    auto m=Model::read(root+"/examples/models/lowblock");
    auto rows=readResponses(csv,m);
    QTemporaryDir dir(screenshots+"/case-XXXXXX");
    ensure(dir.isValid(),"Workspace");
    m.method=Method::AMT;
    m.write(dir.path());
    auto restored=Model::open(dir.path());
    ensure(restored.method==Method::AMT && restored.hz==m.hz && restored.input()==m.input(),"AMT round trip");
    ensure(restored.frequencyFile().endsWith("\n0\n"),"Displacement flag");
    Pseudosection grid;
    grid.prepare(m,rows);
    w.openResult(csv);
    capture("section-te");
    for(int field=0;field<4;++field) {
        quantity->setCurrentIndex(field);
        ensure(grid.legend(field,0)<grid.legend(field,1),"Scale");
        for(int s=0;s<m.xs.size();++s) for(int f=0;f<m.hz.size();++f) {
            auto pos=grid.position(s,f);
            ensure(grid.nearest(pos)==qMakePair(s,f),"Sample position");
            station->setCurrentIndex(s);frequency->setCurrentIndex(f);
            auto expected=rows[s][f][field%2];
            QString record=QString("%1  %2 Ω·m  /  %3°").arg(field%2?"TM":"TE")
                             .arg(expected.rho,0,'f',3).arg(expected.phase,0,'f',3);
            ensure(readout->text().contains(record),"Readout "+record);
        }
    }
    station->setCurrentIndex(10);frequency->setCurrentIndex(5);
    capture("section-phase");
    smooth->setChecked(false);quantity->setCurrentIndex(1);
    capture("section-cells");
    auto sample=grid.position(7,12);
    auto area=QRectF(plot->rect()).adjusted(71,34,-111,-53);
    QPointF p(area.x()+sample.x()*area.width(),area.y()+sample.y()*area.height());
    auto pick=[&](QEvent::Type type){
        QMouseEvent event(type,p,plot->mapToGlobal(p),Qt::LeftButton,Qt::LeftButton,Qt::NoModifier);
        QApplication::sendEvent(plot,&event);
    };
    pick(QEvent::MouseButtonPress);
    ensure(station->currentIndex()==7 && frequency->currentIndex()==12,"Map click");
    auto selected=readout->text();
    pick(QEvent::MouseButtonDblClick);
    ensure(!quantity->isVisible() && readout->text()==selected,"Map to curve");
    capture("section-linked-curve");
    click("04   拟断面");
    ensure(readout->text()==selected,"Curve to map");
    method->setCurrentIndex(1);
    ensure(readout->text()==selected && frequency->count()==m.hz.size(),"Method changed samples");
    bool preset=false;
    QTimer::singleShot(50,[&]{
        auto dialog=qobject_cast<QDialog*>(app.activeModalWidget());
        if(!dialog) return;
        for(auto b:dialog->findChildren<QPushButton*>()) if(b->text().startsWith("填入 AMT")) {
            b->click();
            auto table=dialog->findChild<QTableWidget*>();
            preset=table && table->rowCount()==31 && table->item(0,0)->text().toDouble()==10
                && table->item(30,0)->text().toDouble()==10000;
        }
        dialog->reject();
    });
    click("频率…");
    ensure(preset && frequency->count()==m.hz.size(),"AMT example or cancel");
    w.findChild<QDoubleSpinBox*>("parameter4")->setValue(600);
    ensure(w.findChild<QLabel*>("state")->property("stale").toBool() && readout->text()==selected,"Stale result");
    w.resize(920,610);capture("section-compact");
    for(int i=2;i<argc;++i) {
        w.openResult(app.arguments()[i]);
        smooth->setChecked(true);
        capture("section-other-"+QString::number(i));
        auto value=readout->text();
        click("03   正演曲线");
        ensure(readout->text()==value,"Additional case");
    }
    std::puts("ResponseCheck PASS");
    return 0;
} catch(const std::exception &e) {std::fprintf(stderr,"%s\n",e.what());return 1;}
