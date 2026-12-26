// 离屏操作实际窗口和计算程序，检查从模型编辑到结果显示的界面流程。
// Exercise the actual widgets and solver without a visible window.
#include "window.h"
#include "check_paths.h"
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QLabel>
#include <QPushButton>
#include <QThread>
#include <QMenu>
#include <QTimer>
#include <QTableWidget>
#include <QDialog>
#include <cstdio>

int main(int argc,char **argv) try {
    QApplication app(argc,argv);
    app.setStyle("Fusion");
    app.setFont(QFont("Microsoft YaHei UI",10));
    QString root=QDir::cleanPath(app.applicationDirPath()+"/../..");
    const auto output=checkDirectory("window");
    Window w(root,output+"/jobs");
    w.setAttribute(Qt::WA_DontShowOnScreen);
    w.show();
    auto click=[&](QString name) {
        for(auto b:w.findChildren<QPushButton*>())
            if(b->text()==name && b->isEnabled() && b->isVisible()) {b->click();return;}
        ensure(false,"Missing button "+name);
    };
    auto capture=[&](QString name) {
        app.processEvents();
        ensure(w.grab().save(output+"/"+name+".png"),"Screenshot failed");
    };
    auto state=w.findChild<QLabel*>("state");
    auto depth=w.findChild<QDoubleSpinBox*>("parameter4");
    auto readout=w.findChild<QLabel*>("readout");
    auto solve=w.findChild<QPushButton*>("primary");
    ensure(state && depth && readout && solve,"Missing controls");
    auto wait=[&]{
        QElapsedTimer timer;timer.start();
        while(!solve->isEnabled()) {
            app.processEvents();
            ensure(timer.elapsed()<600000,"Solver timeout");
            QThread::msleep(15);
        }
    };
    capture("model");
    const auto normalSize=w.size();
    w.resize(1024,575);
    capture("compact");
    w.resize(normalSize);
    auto menu=[&](QString button,QString choice) {
        for(auto b:w.findChildren<QPushButton*>()) if(b->text()==button && b->menu()) {
            for(auto action:b->menu()->actions()) if(action->text()==choice) {action->trigger();return;}
        }
        ensure(false,"Missing menu "+choice);
    };
    menu("项目","三层模型");
    capture("layers");
    menu("新增","旋转椭圆");
    menu("新增","三角形");
    capture("multiple");
    bool edited=false;
    QTimer::singleShot(100,[&]{
        auto dialog=qobject_cast<QDialog*>(app.activeModalWidget());
        if(!dialog) return;
        auto grid=dialog->findChild<QTableWidget*>();
        if(!grid || grid->rowCount()!=29) {dialog->reject();return;}
        grid->item(0,0)->setText("0.5");
        dialog->grab().save(output+"/frequency.png");
        for(auto b:dialog->findChildren<QPushButton*>()) if(b->text()=="应用") {
            b->click();edited=true;return;
        }
        dialog->reject();
    });
    click("频率…");
    ensure(edited,"frequency dialog");
    click("恢复默认");
    if(app.arguments().contains("--preview-only")) return 0;
    depth->setValue(600);
    ensure(depth->value()==600 && state->text().contains("实时预览"),"Depth");
    click("恢复默认");
    click("剖分网格");wait();
    ensure(state->text().contains("450"),"Mesh stage failed");
    capture("mesh");
    click("＋");
    click("测区");
    click("全域");
    w.findChild<QComboBox*>("meshChoice")->setCurrentIndex(1);
    capture("coarse");
    click("开始正演");wait();
    ensure(readout->text().contains("53.141") && readout->text().contains("43.497"),"TE readout");
    capture("curves");
    click("收起参数");
    ensure(!depth->isVisible(),"Fold");
    click("展开参数");
    depth->setValue(600);
    ensure(state->property("stale").toBool() && state->text().contains("450"),"Old result");
    auto old=readout->text();
    w.findChild<QComboBox*>("station")->setCurrentIndex(0);
    ensure(old!=readout->text(),"Station selector");
    click("01   模型剖面");
    ensure(depth->value()==600,"Draft lost");
    capture("edited");
    std::puts("WindowCheck PASS");
    return 0;
} catch(const std::exception &e) { std::fprintf(stderr,"%s\n",e.what());return 1; }
