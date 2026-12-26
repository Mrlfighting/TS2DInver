// 主窗口协调模型编辑、页面切换和任务按钮。项目及确认对话框在 project_ui.cpp，计算进程由 Runner 管理。
#include "window.h"
#include "legacy.h"
#include "editor.h"
#include <QMenu>
#include <QCheckBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QDir>
#include <QSystemTrayIcon>
#include <QComboBox>
#include <QDesktopServices>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollArea>
#include <QScreen>
#include <QUrl>
#include <QVBoxLayout>

namespace {
constexpr auto windowStyle=R"(
QWidget { color:#20364d; }
QWidget#base { background:#eef3f7; }
QWidget#panel, QWidget#sheet, QWidget#header { background:#ffffff; }
QWidget#panel, QWidget#sheet { border:1px solid #d9e4eb; border-radius:9px; }
QLabel#brand { font-size:19px; font-weight:700; color:#153653; padding-right:12px; }
QLabel#heading { font-size:16px; font-weight:600; }
QLabel#muted { color:#546d81; font-size:13px; }
QLabel#readout { color:#1a5360; background:#eff7f8; border-radius:5px; padding:8px; font-size:13px; }
QLabel#state { color:#1a705c; }
QLabel#state[stale="true"] { color:#a54815; }
QPushButton, QComboBox, QDoubleSpinBox { border:1px solid #cfdae3; border-radius:5px; background:white; padding:6px 10px; }
QDoubleSpinBox { padding:5px; selection-background-color:#178487; selection-color:white; }
QComboBox { padding-right:25px; }
QComboBox QAbstractItemView { background:white; selection-background-color:#d3efee; selection-color:#164646; }
QPushButton:hover { background:#ebf5f6; border-color:#74b3b8; }
QPushButton:pressed { background:#d6eaec; }
QPushButton:focus, QDoubleSpinBox:focus, QComboBox:focus { border:1px solid #00858b; }
QPushButton#primary { color:white; background:#00787e; border-color:#00787e; font-weight:600; padding:8px 18px; }
QPushButton#primary:hover { background:#006068; }
QPushButton#nav { border:none; border-radius:0; border-bottom:3px solid transparent; color:#52687e; padding:13px 11px; }
QPushButton#nav:checked { border-bottom-color:#00787e; color:#006c71; font-weight:600; background:#eff8f8; }
QPushButton:disabled, QPushButton#primary:disabled { color:#8798a6; background:#e7edf1; border-color:#dce3e8; }
QProgressBar { background:#d5e1e7; border:0; border-radius:3px; max-height:6px; }
QProgressBar::chunk { background:#008589; border-radius:3px; }
)";
QPushButton *button(QBoxLayout *row,QString title,QString name={}) {
    auto b=new QPushButton(title);
    b->setObjectName(name); b->setCursor(Qt::PointingHandCursor);
    row->addWidget(b);
    return b;
}
QLabel *text(QBoxLayout *row,QString title,QString name="muted") {
    auto l=new QLabel(title); l->setObjectName(name);
    row->addWidget(l); return l;
}
}

Window::Window(const QString &root):Window(root,root+"/out/jobs") {}

// 离屏检查传入独立的任务目录，正常启动仍使用 out/jobs。
Window::Window(const QString &root,const QString &jobs)
    :runner(root+"/examples",jobs),
     temporaryJobs(jobs),defaults(Model::read(root+"/examples/models/lowblock")), draft(defaults) {
    setWindowTitle("TS2DInver   ·   lowblock   |   MT");
    resize(QSize(1210,785).boundedTo(screen()->availableGeometry().size()-QSize(28,56)));
    auto base=new QWidget;
    setCentralWidget(base); base->setObjectName("base");
    base->setStyleSheet(windowStyle);
    auto layout=new QVBoxLayout(base);
    layout->setContentsMargins(0,0,0,12); layout->setSpacing(12);
    auto header=new QWidget; header->setObjectName("header");
    auto nav=new QHBoxLayout(header);
    nav->setContentsMargins(20,0,16,0); nav->setSpacing(4);
    text(nav,"TS2DInver","brand");
    QStringList names={"01   模型剖面","02   嵌套网格","03   正演曲线","04   拟断面"};
    for(int i=0;i<names.size();++i) {
        tabs[i]=button(nav,names[i],"nav");
        tabs[i]->setCheckable(true);
        connect(tabs[i],&QPushButton::clicked,this,[this,i]{showPage(i);});
    }
    nav->addStretch();
    title=text(nav,"lowblock");
    title->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    nav->setStretch(nav->count()-1,2);
    title->setAlignment(Qt::AlignRight|Qt::AlignVCenter);
    method=new QComboBox;
    method->setObjectName("method");method->addItems({"MT","AMT"});
    method->setToolTip("MT 和 AMT 均使用 MT 求解器，关闭位移电流。切换时保留已设频点。");
    nav->addWidget(method);
    connect(method,&QComboBox::currentIndexChanged,this,[this](int i){
        if(loading) return;
        draft.method=i?Method::AMT:Method::MT;
        updatePanel();
        status->setText(i?"已保留频点，可在「频率」中填入 AMT 示例":"已保留当前频点");
    });
    file=button(nav,"项目");
    layout->addWidget(header);
    auto body=new QHBoxLayout;
    body->setSpacing(12); body->setContentsMargins(14,0,14,0);
    layout->addLayout(body,1);
    panel=new QWidget;
    panel->setObjectName("panel");
    auto left=new QVBoxLayout(panel);
    left->setContentsMargins(16,16,16,16);left->setSpacing(12);
    auto caption=new QHBoxLayout;
    text(caption,"模型参数","heading");caption->addStretch();
    auto reset=button(caption,"恢复默认");
    left->addLayout(caption);
    left->setSpacing(8);
    layers=button(left,"水平地层…");
    auto selectRow=new QHBoxLayout;
    bodyChoice=new QComboBox; bodyChoice->setMinimumContentsLength(6);
    bodyChoice->setSizePolicy(QSizePolicy::Expanding,QSizePolicy::Fixed);
    selectRow->addWidget(bodyChoice,1);
    addBody=button(selectRow,"新增");
    removeBody=button(selectRow,"删除");
    left->addLayout(selectRow);
    auto form=new QFormLayout;
    form->setVerticalSpacing(7);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    for(int i=0;i<7;++i) {
        auto field=new QDoubleSpinBox;
        fields[i]=field;
        field->setObjectName("parameter"+QString::number(i));
        field->setDecimals(i<2?4:2);
        field->setRange(i==2 || i==6?-100000:(i<2?.0001:.01),i<2?1.e9:100000);
        field->setSingleStep(i<2?1:i==6?5:10);
        field->setSuffix(i<2?" Ω·m":i==6?" °":" m");
        field->setButtonSymbols(QAbstractSpinBox::NoButtons);
        field->setAlignment(Qt::AlignRight);
        field->setMinimumWidth(144);
        field->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        labels[i]=new QLabel;
        form->addRow(labels[i],field);
        connect(field,&QDoubleSpinBox::valueChanged,this,[this,i](double v){if(!loading)updateParameter(i,v);});
    }
    left->addLayout(form);
    vertices=button(left,"编辑顶点…");
    bottom=text(left,""); bottom->setWordWrap(true);
    auto rule=new QFrame;rule->setFrameShape(QFrame::HLine); rule->setStyleSheet("color:#d9e4eb;");
    left->addWidget(rule);
    auto inputs=new QHBoxLayout;
    survey=button(inputs,"测点…");
    auto editHz=button(inputs,"频率…");
    left->addLayout(inputs);
    surveySummary=text(left,"");surveySummary->setWordWrap(true);
    policy=new QComboBox;
    policy->addItems({"保留旧区域和加密设置","按当前参数自适应剖分"});
    left->addWidget(policy);
    fixed=new QCheckBox("物性改变时固定原网格");left->addWidget(fixed);
    fixed->setToolTip("仅在几何、频率和测点不变时复用。大幅改变电阻率后请检查加密精度。");
    connect(fixed,&QCheckBox::toggled,this,[this](bool on){
        if(loading) return;
        draft.fixed=on;
        if(on) status->setText("固定网格前请检查测点附近的分辨率");
    });
    connect(policy,&QComboBox::currentIndexChanged,this,[this](int i){
        if(loading) return;
        if(i==0 && draft.legacy) {
            auto problem=draft.legacy->problem(draft);
            if(!problem.isEmpty()) {
                QMessageBox::warning(this,"不能直接还原旧分区",problem+"。可重新打开原文件。");
                updatePanel();return;
            }
        }
        if(!draft.mesh.empty() && QMessageBox::question(this,"切换分区",
           "分区编号将改变。是否清除当前网格设置并采用目标分区的默认设置？")!=QMessageBox::Yes) {
            updatePanel();return;
        }
        draft.mesh={};
        draft.preserve=i==0;draft.fixed=false;
        updatePanel();
    });
    connect(bodyChoice,&QComboBox::currentIndexChanged,this,[this](int i){
        if(!loading && i>=0) {selected=i;updatePanel();}
    });
    connect(removeBody,&QPushButton::clicked,this,[this]{
        if(selected>=0 && selected<draft.bodies.size()) draft.bodies.removeAt(selected);
        selected=0;showPage(0);updatePanel();
    });
    auto edit=[this](Edit mode){
        if(editTable(this,draft,mode,selected)) {plot->fit();updatePanel();}
    };
    connect(layers,&QPushButton::clicked,this,[edit]{edit(Edit::Layers);});
    connect(vertices,&QPushButton::clicked,this,[edit]{edit(Edit::Vertices);});
    connect(editHz,&QPushButton::clicked,this,[edit]{edit(Edit::Frequency);});
    connect(survey,&QPushButton::clicked,this,[edit]{edit(Edit::Survey);});
    auto meshSettings=button(left,"网格剖分设置…","meshSettings");
    connect(meshSettings,&QPushButton::clicked,this,&Window::editMeshSettings);
    meshSummary=text(left,"");
    meshSummary->setWordWrap(true);
    left->addStretch();
    panel->setMinimumWidth(300);
    auto scroll=new QScrollArea;scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true); scroll->setWidget(panel);scroll->setFixedWidth(322);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setStyleSheet("QScrollArea {background:transparent;}");
    body->addWidget(scroll);
    connect(reset,&QPushButton::clicked,this,[this]{setModel(defaults,"lowblock");});
    auto sheet=new QWidget; sheet->setObjectName("sheet"); body->addWidget(sheet,1);
    auto right=new QVBoxLayout(sheet);right->setContentsMargins(16,12,16,12);right->setSpacing(7);
    auto tools=new QHBoxLayout;right->addLayout(tools);
    fold=button(tools,"收起参数");
    connect(fold,&QPushButton::clicked,this,[this,scroll]{
        bool hide=scroll->isVisible();scroll->setVisible(!hide);
        fold->setText(hide?"展开参数":"收起参数");
    });
    tools->addStretch();
    meshChoice=new QComboBox;
    meshChoice->setObjectName("meshChoice");
    meshChoice->addItems({"正演网格","反演网格"});
    tools->addWidget(meshChoice);
    station=new QComboBox;
    station->setObjectName("station");
    station->setMinimumContentsLength(9);
    station->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    station->setMinimumWidth(186);station->setMaximumWidth(250);
    tools->addWidget(station);
    frequency=new QComboBox;
    frequency->setObjectName("frequency");
    frequency->setMinimumWidth(115);frequency->setMaximumWidth(175);
    tools->addWidget(frequency);
    mapOptions=new QWidget;
    auto mapRow=new QHBoxLayout(mapOptions);
    mapRow->setContentsMargins(0,0,0,0);
    quantity=new QComboBox;
    quantity->setObjectName("quantity");
    quantity->addItems({"TE · 视电阻率","TM · 视电阻率","TE · 相位","TM · 相位"});
    mapRow->addWidget(quantity);
    smooth=new QCheckBox("平滑显示");
    smooth->setObjectName("smooth");
    smooth->setChecked(true);
    smooth->setToolTip("只对颜色做插值。关闭后按邻近采样格显示，读数始终来自正演文件。");
    mapRow->addWidget(smooth);mapRow->addStretch();
    text(mapRow,"高频在上 · 对数频率轴");
    right->addWidget(mapOptions);
    zoomTools=new QWidget;
    auto z=new QHBoxLayout(zoomTools);z->setContentsMargins(0,0,0,0);
    auto minus=button(z,"−");auto plus=button(z,"＋");
    auto fit=button(z,"测区");all=button(z,"全域");
    tools->addWidget(zoomTools);
    state=text(right,"","state");
    state->setWordWrap(true);
    details=text(right,""); details->setWordWrap(true);
    plot=new Plot;
    plot->setObjectName("plot");
    right->addWidget(plot,1);
    readout=text(right,"","readout");readout->setWordWrap(true);
    plot->readout=[this](QString s){readout->setText(s);readout->setVisible(!s.isEmpty());};
    connect(minus,&QPushButton::clicked,this,[this]{plot->zoom(.8);});
    connect(plus,&QPushButton::clicked,this,[this]{plot->zoom(1.25);});
    connect(fit,&QPushButton::clicked,this,[this]{plot->fit();});
    connect(all,&QPushButton::clicked,this,[this]{plot->fit(true);});
    connect(meshChoice,&QComboBox::currentIndexChanged,this,[this]{refresh();});
    connect(station,&QComboBox::currentIndexChanged,this,[this]{refresh();});
    connect(frequency,&QComboBox::currentIndexChanged,this,[this]{refresh();});
    connect(quantity,&QComboBox::currentIndexChanged,this,[this]{refresh();});
    connect(smooth,&QCheckBox::toggled,this,[this]{refresh();});
    plot->pick=[this](int s,int f,bool openCurve) {
        QSignalBlocker a(station),b(frequency);
        station->setCurrentIndex(s);frequency->setCurrentIndex(f);
        if(openCurve) showPage(2); else refresh();
    };

    auto footer=new QHBoxLayout;
    footer->setContentsMargins(16,0,16,0);layout->addLayout(footer);
    status=text(footer,"就绪");status->setWordWrap(true);
    status->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    footer->setStretch(0,1);
    bar=new QProgressBar;bar->setTextVisible(false);bar->setFixedWidth(95);footer->addWidget(bar);
    preview=button(footer,"查看反演结果");
    preview->hide();
    connect(preview,&QPushButton::clicked,this,[this]{viewInversion(openedFolder);});
    folder=button(footer,"运行目录");folder->setEnabled(false);
    connect(folder,&QPushButton::clicked,this,[this]{QDesktopServices::openUrl(QUrl::fromLocalFile(openedFolder.isEmpty()?runner.directory():openedFolder));});
    stop=button(footer,"停止任务");
    connect(stop,&QPushButton::clicked,this,[this]{runner.stop();stop->setEnabled(false);});
    names={"生成模型","剖分网格","开始正演","开始反演"};
    for(int i=0;i<4;++i) {
        actions[i]=button(footer,names[i],i==2?"primary":"");
        connect(actions[i],&QPushButton::clicked,this,[this,i]{start(Action(i));});
    }
    runner.progress=[this](QString s,int percent){
        if(tray->isVisible()) tray->setToolTip(s);
        status->setText(s);bar->setValue(percent);stop->setVisible(runner.canStop());
    };
    // 任务状态与可预览性分开处理。手动停止仍保留已完成的轮次，后续可从任务记录再次打开。
    runner.finished=[this](bool ok,QString message){
        if(QFile::exists(runner.directory()+"/task.txt")) project.runs<<runner.directory();
        if(requested==Action::Invert && QDir(runner.directory()+"/case").exists()) {
            openedFolder=runner.directory()+"/case";
            folder->setText("反演目录");
            previewThrough=runner.stoppedSteps();
            preview->setVisible(ok || previewThrough>0);
        }
        busy(false);
        status->setText(message); status->setToolTip(runner.directory()+"/run.log");
        status->setStyleSheet(ok?"color:#00756b;":"color:#a54815;");
        if(ok && requested!=Action::Invert) showPage(int(requested)); else refresh();
        notifyFinished(ok,message);
    };
    setupTray();addMenus();busy(false);updatePanel();showPage(0);
}

void Window::showPage(int i) {
    page=i;
    for(int j=0;j<int(tabs.size());++j) tabs[j]->setChecked(j==i);
    meshChoice->setVisible(i==1);
    station->setVisible(i>=2);
    frequency->setVisible(i>=2);
    mapOptions->setVisible(i==3);
    zoomTools->setVisible(i<2);
    refresh();
}

void Window::refresh() {
    if(loading) return;
    const bool raw=draft.preserve && !draft.legacy->editable;
    all->setVisible(page==1 || (page==0 && (raw || draft.mesh.core || draft.mesh.domain)));
    if(raw) bottom->setText("复杂模型保留原边界，仅支持查看和计算");
    else if(draft.bodies.empty()) bottom->setText("无异常体");
    else {
        auto box=draft.bodies.value(selected).outline().boundingRect();
        bottom->setText(QString("底深 %1 m　·　x ∈ [%2, %3] m").arg(box.bottom()).arg(box.left()).arg(box.right()));
    }
    auto snapshot=page>=2?runner.solved:page==1?runner.meshed:nullptr;
    const auto &display=snapshot?snapshot->model:draft;
    const auto &xs=display.xs;
    if(page>=2 && xs!=stationXs) {
        QSignalBlocker block(station);
        stationXs=xs;station->clear();
        for(int i=0;i<xs.size();++i) station->addItem(QString("测点 %1  ·  %2 m").arg(i+1).arg(xs[i]));
        station->setCurrentIndex(xs.size()/2);
    }
    if(page>=2 && display.hz!=frequenciesHz) {
        QSignalBlocker block(frequency);
        frequenciesHz=display.hz;frequency->clear();
        for(double f:frequenciesHz) frequency->addItem(QString::number(f,'g',10)+" Hz");
        int first=frequenciesHz.indexOf(10.);
        frequency->setCurrentIndex(first<0?0:first);
    }
    station->setEnabled(bool(snapshot));frequency->setEnabled(bool(snapshot));
    mapOptions->setEnabled(bool(snapshot));
    auto error=draft.problem();
    if(error.isEmpty()) error=draft.coreProblem();
    for(auto b:actions) b->setEnabled(!runner.busy() && error.isEmpty());
    bool fine=meshChoice->currentIndex()==0;
    bool stale=snapshot && !snapshot->matches(draft);
    state->setProperty("stale",stale || !error.isEmpty());
    state->style()->unpolish(state);state->style()->polish(state);
    if(!page) {
        state->setText("实时预览　·　"+QString(draft.preserve?"原始分区":"参数化平地模型"));
        auto summary=draft.description();
        if(*std::max_element(draft.hz.cbegin(),draft.hz.cend())>10000)
            summary+="　·　超过 10 kHz，MT 高频精度未验证";
        details->setText(summary);
    } else if(!snapshot) {
        state->setText(page==1?"暂无网格":"暂无正演结果");
        details->clear();
    } else {
        auto source=stale?"参数已改变，以下为旧结果":display.method!=draft.method?"原计算方法":"当前模型";
        state->setText(QString("%1　·　%2　·　%3").arg(source,display.methodName(),display.description()));
        auto &mesh=fine?snapshot->fine:snapshot->coarse;
        details->setText(page==1?QString("%1 个节点　·　%2 个三角形").arg(mesh.nodes.size()-1).arg(mesh.cells.size()):
            page==3?QString("点选最近采样值，双击查看曲线　·　%1 × %2").arg(xs.size()).arg(display.hz.size()):
            QString("%1 条响应　·　移动预览，单击选定频率").arg(2*xs.size()*display.hz.size()));
        state->setToolTip(snapshot->dir);
    }
    if(!error.isEmpty()) state->setText((page && snapshot?"旧结果 · ":"")+error);
    plot->showData(page,draft,snapshot,fine,station->currentIndex(),frequency->currentIndex(),
                   quantity->currentIndex(),smooth->isChecked());
}

void Window::busy(bool running) {
    method->setEnabled(!running);file->setEnabled(!running);panel->setEnabled(!running);
    for(auto b:actions) b->setEnabled(!running);
    stop->setVisible(false);stop->setEnabled(true);
    bar->setVisible(running);
    folder->setEnabled(!runner.directory().isEmpty());
}

void Window::start(Action a) {
    if(runner.busy() || !draft.problem().isEmpty()) return;
    QByteArray observed;
    if(a==Action::Invert && !confirmInversion(observed)) return;
    if(!project.dir.isEmpty() && !saveProject()) return;
    preview->hide();
    openedFolder.clear();
    folder->setText("运行目录");
    requested=a;
    status->setStyleSheet("");
    busy(true);
    runner.start(a,draft,observed,initial);
    folder->setEnabled(true);
}

void Window::updateParameter(int i,double v) {
    if(!i) draft.layers[0].rho=v;
    else if(selected>=0 && selected<draft.bodies.size()) {
        auto &b=draft.bodies[selected];
        switch(i) {
        case 1:b.rho=v;break;
        case 2:b.center=v;break;
        case 3:b.width=v;break;
        case 4:b.depth=v;break;
        case 5:b.height=v;break;
        case 6:b.angle=v;break;
        }
    }
    refresh();
}

void Window::updatePanel() {
    loading=true;
    refreshMeshSettings();
    method->setCurrentIndex(draft.method==Method::AMT?1:0);
    const bool raw=draft.preserve && !draft.legacy->editable;
    bool has=!draft.bodies.empty();
    if(!has || selected>=draft.bodies.size()) selected=0;
    bodyChoice->clear();
    for(int i=0;i<draft.bodies.size();++i) bodyChoice->addItem(QString("%1 · %2").arg(i+1).arg(draft.bodies[i].name()));
    if(!has) bodyChoice->addItem("无异常体");
    bodyChoice->setCurrentIndex(selected);
    bodyChoice->setEnabled(has);
    addBody->setEnabled(!draft.preserve);
    removeBody->setEnabled(has && !draft.preserve);
    layers->setText(QString("水平地层 · %1 层…").arg(draft.layers.size()));
    layers->setVisible(!raw);
    survey->setEnabled(!draft.preserve);
    policy->setVisible(bool(draft.legacy));
    policy->setEnabled(!raw);
    policy->setCurrentIndex(draft.preserve?0:1);
    fixed->setVisible(draft.preserve);
    fixed->setChecked(draft.fixed);
    Body b=has?draft.bodies[selected]:Body{};
    bool rect=b.kind==Body::Rectangle,poly=b.kind==Body::Polygon,ellipse=b.kind==Body::Ellipse;
    QStringList names={draft.layers.size()==1?"背景电阻率":"首层电阻率","异常体电阻率","中心位置 x",
                       rect?"宽度":ellipse?"半轴 a":"半径",rect?"顶深":"中心深度",rect?"厚度":"半轴 b","旋转角"};
    double values[]={draft.layers[0].rho,b.rho,b.center,b.width,b.depth,b.height,b.angle};
    for(int i=0;i<7;++i) {
        bool use=!raw && (i==0 || (has && (i==1 || (!poly && (i<5 || (i==5 && rect) || ellipse)))));
        labels[i]->setText(names[i]);labels[i]->setVisible(use);fields[i]->setVisible(use);
        fields[i]->setValue(values[i]);
    }
    vertices->setVisible(has && poly);
    auto mm=std::minmax_element(draft.hz.cbegin(),draft.hz.cend());
    surveySummary->setText(QString("%1 个测点　x = %2 至 %3 m\n高程 %4 m　·　%5 个频率\n%6 – %7 Hz　·　%8 / TE + TM")
        .arg(draft.xs.size()).arg(draft.xs.first()).arg(draft.xs.last()).arg(draft.elevation)
        .arg(draft.hz.size()).arg(*mm.first).arg(*mm.second).arg(draft.methodName()));
    loading=false;refresh();
}
// 切换模型时清空旧任务引用并重置反演选项。历史输入的第 13 行只提供 Bostick 开关和 TM 权重。
void Window::setModel(Model model,QString name) {
    project={};runner.setJobs(temporaryJobs);folder->setText("运行目录");
    draft=std::move(model);selected=0;
    preview->hide();
    initial={};
    if(draft.preserve && draft.legacy) {
        const auto lines=draft.legacy->files.value("inversion_settings.txt").split('\n');
        const auto fields=lines.value(12).simplified().split(' ');
        bool valid=false;
        const double weight=fields.value(1).toDouble(&valid);
        if(fields.value(0)=="1" && valid && weight>=0 && weight<=1) initial={true,weight};
    }
    openedFolder.clear();
    title->setText(name.left(15));title->setToolTip(name);
    setWindowTitle("TS2DInver   ·   "+name);
    runner.generated.reset();runner.meshed.reset();runner.solved.reset();
    folder->setEnabled(false);status->setText("就绪");status->setStyleSheet("");
    page=0;updatePanel();showPage(0);plot->fit();
}

void Window::addMenus() {
    auto menu=new QMenu(file);file->setMenu(menu);
    projectMenu(menu);
    menu->addAction("打开模型文件…",this,[this]{openFile(false);});
    menu->addAction("打开正演结果…",this,[this]{
        auto csv=QFileDialog::getOpenFileName(this,"打开已完成任务的正演结果",{},"正演数据 (forward.csv)");
        if(csv.isEmpty()) return;
        try {openResult(csv);}
        catch(const std::exception &e) {QMessageBox::warning(this,"无法读取正演结果",QString::fromUtf8(e.what()));}
    });
    menu->addAction("参数另存为…",this,[this]{saveModel();});
    menu->addSeparator();
    menu->addAction("默认 lowblock",this,[this]{setModel(defaults,"lowblock");});
    menu->addAction("均匀半空间",this,[this]{
        Model m=defaults;m.method=draft.method;m.bodies.clear();setModel(m,"均匀半空间");
    });
    menu->addAction("三层模型",this,[this]{
        Model m=defaults;m.method=draft.method;m.bodies.clear();m.layers={{100,300},{10,500},{500,0}};setModel(m,"三层模型");
    });
    auto shapes=new QMenu(addBody);addBody->setMenu(shapes);
    QStringList names={"矩形","圆形","旋转椭圆","三角形","凸多边形"};
    for(int i=0;i<names.size();++i) shapes->addAction(names[i],this,[this,i]{
        auto span=draft.xs.last()-draft.xs.first();
        double unit=qMax(3.,std::round(span/20));
        double cx=std::round((draft.xs.first()+draft.xs.last())/2);
        double depth=std::max(2*unit,5.);
        for(auto &item:draft.bodies) depth=std::max(depth,std::ceil(item.outline().boundingRect().bottom()+2*unit));
        double interface=0;
        for(auto layer:draft.layers) interface+=layer.thickness;
        depth=std::max(depth,std::ceil(interface+2*unit));
        Body b;b.center=cx;b.depth=depth;b.width=2*unit;b.height=unit;
        if(i==1) { b.kind=Body::Circle;b.width=unit; }
        if(i==2) { b.kind=Body::Ellipse;b.angle=30; }
        if(i>=3) {
            b.kind=Body::Polygon;
            b.vertices={{cx-unit,depth},{cx,depth+unit},{cx+unit,depth}};
            if(i==4) b.vertices<<QPointF(cx+std::ceil(unit/2),depth-unit)<<QPointF(cx-std::ceil(unit/2),depth-unit);
        }
        draft.bodies<<b;selected=draft.bodies.size()-1;
        updatePanel();showPage(0);plot->fit();
    });
}

void Window::openFile(bool directory) {
    auto path=directory?QFileDialog::getExistingDirectory(this,"选择含输入文件的项目目录"):
        QFileDialog::getOpenFileName(this,"选择模型文件",{},"模型 (2D_model.txt *.poly)");
    if(path.isEmpty()) return;
    auto load=[&](QString p){
        if(QFile::exists(p+"/project.json")) return openProject(p);
        auto model=Model::open(p);auto info=QFileInfo(p);
        setModel(model,info.isDir()?info.fileName():info.fileName()=="2D_model.txt"?info.dir().dirName():info.completeBaseName());
    };
    try {load(path);}
    catch(const std::exception &e) {
        auto message=QString::fromUtf8(e.what());
        auto folder=QFileInfo(path).absolutePath();
        if(path.endsWith(".poly",Qt::CaseInsensitive) && QFile::exists(folder+"/2D_model.txt") &&
           QMessageBox::question(this,"旧模型无法直接读取",message+"\n是否改用同目录的参数文件重新生成？原加密设置将不再沿用。")==QMessageBox::Yes) {
            try {load(folder);return;} catch(const std::exception &other) {message=QString::fromUtf8(other.what());}
        } else if(path.endsWith(".poly",Qt::CaseInsensitive) && QFile::exists(folder+"/2D_model.txt")) return;
        QMessageBox::warning(this,"打开失败",message);
    }
}
void Window::saveModel() {
    auto path=QFileDialog::getSaveFileName(this,"新建参数目录（输入新目录名）",{}, {},nullptr,QFileDialog::DontConfirmOverwrite);
    if(path.isEmpty()) return;
    try {
        ensure(!QFileInfo::exists(path),"请选择未使用的目录名，不覆盖原有文件");
        draft.write(path);status->setText("参数已另存");status->setToolTip(path);
    } catch(const std::exception &e) {QMessageBox::warning(this,"保存失败",QString::fromUtf8(e.what()));}
}

void Window::openResult(const QString &csv) {
    ensure(!runner.busy(),"请等待当前任务完成");
    auto output=QFileInfo(csv).absoluteDir();
    ensure(output.dirName()=="output" && QFileInfo(csv).fileName()=="forward.csv",
           "请选择已完成任务的 output/forward.csv");
    auto dir=output.absoluteFilePath("..");
    dir=QDir::cleanPath(dir);
    const auto input=QDir::cleanPath(dir+"/../input");
    bool desktop=QFileInfo(dir).fileName()=="case" && QDir(input).exists();
    auto result=std::make_shared<Run>();
    result->dir=dir;
    result->model=Model::open(desktop?input:dir);
    ensure(frequencies(dir+"/frequency.txt")==result->model.hz,"频率表与输入快照不一致");
    result->responses=readResponses(csv,result->model);
    // Loaded data may be inspected but must not seed the live solver's mesh cache.
    setModel(result->model,desktop?QFileInfo(dir).absoluteDir().dirName():QDir(dir).dirName());
    project.external=result;
    runner.solved=result;
    openedFolder=dir;
    folder->setEnabled(true);status->setText("已读取历史正演结果");
    showPage(3);
}
