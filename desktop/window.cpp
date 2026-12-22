#include "window.h"
#include <QCloseEvent>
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
QPushButton#nav { border:none; border-radius:0; border-bottom:3px solid transparent; color:#52687e; padding:13px 17px; }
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

Window::Window(const QString &root)
    :runner(root+"/examples",root+"/out/jobs"),
     defaults(Model::read(root+"/examples/models/lowblock")), draft(defaults) {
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
    QStringList names={"01   模型剖面","02   嵌套网格","03   正演曲线"};
    for(int i=0;i<3;++i) {
        tabs[i]=button(nav,names[i],"nav");
        tabs[i]->setCheckable(true);
        connect(tabs[i],&QPushButton::clicked,this,[this,i]{showPage(i);});
    }
    nav->addStretch();
    text(nav,"lowblock    /    MT   ·   TE + TM");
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
    const QStringList labels={"背景电阻率","异常体电阻率","中心位置 x","宽度","顶深","厚度"};
    const std::array<double Model::*,6> props={&Model::background,&Model::resistivity,
        &Model::center,&Model::width,&Model::depth,&Model::thickness};
    auto form=new QFormLayout;
    form->setVerticalSpacing(10);
    form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    for(int i=0;i<6;++i) {
        auto field=new QDoubleSpinBox;
        fields[i]=field;
        field->setObjectName("parameter"+QString::number(i));
        field->setDecimals(i<2?3:1);
        field->setRange(i==2?-100000:(i<2?.001:1),i<2?1.e7:100000);
        field->setSingleStep(i<2?1:10);
        field->setSuffix(i<2?" Ω·m":" m");
        field->setButtonSymbols(QAbstractSpinBox::NoButtons);
        field->setFocusPolicy(Qt::StrongFocus);
        field->setValue(draft.*props[i]);
        field->setAlignment(Qt::AlignRight);
        field->setMinimumWidth(148);
        field->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Fixed);
        form->addRow(labels[i],field);
        connect(field,&QDoubleSpinBox::valueChanged,this,[this,prop=props[i]](double v){
            draft.*prop=v;refresh();
        });
    }
    left->addLayout(form);
    bottom=text(left,""); bottom->setWordWrap(true);
    auto rule=new QFrame;rule->setFrameShape(QFrame::HLine); rule->setStyleSheet("color:#d9e4eb;");
    left->addWidget(rule);
    text(left,"测线与频率","heading");
    text(left,QString("%1 个测点　间距 %2 m\n%3 个频率　%4 – %5 Hz\nMT　位移电流关闭")
         .arg(draft.stations).arg(draft.spacing).arg(draft.hz.size()).arg(draft.hz.first()).arg(draft.hz.last()));
    left->addStretch();
    panel->setMinimumWidth(300);
    auto scroll=new QScrollArea;scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true); scroll->setWidget(panel);scroll->setFixedWidth(322);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setStyleSheet("QScrollArea {background:transparent;}");
    body->addWidget(scroll);
    connect(reset,&QPushButton::clicked,this,[this,props]{
        for(int i=0;i<6;++i) fields[i]->setValue(defaults.*props[i]);
        plot->fit();
    });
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
    meshChoice->addItems({"正演网格","反演网格"});
    tools->addWidget(meshChoice);
    station=new QComboBox;
    for(int i=0;i<draft.stations;++i)
        station->addItem(QString("测点 %1    x = %2 m").arg(i+1).arg(draft.x(i)));
    station->setCurrentIndex(draft.stations/2);tools->addWidget(station);
    zoomTools=new QWidget;
    auto z=new QHBoxLayout(zoomTools);z->setContentsMargins(0,0,0,0);
    auto minus=button(z,"−");auto plus=button(z,"＋");
    auto fit=button(z,"测区");all=button(z,"全域");
    tools->addWidget(zoomTools);
    state=text(right,"","state");
    state->setWordWrap(true);
    details=text(right,""); details->setWordWrap(true);
    plot=new Plot;
    right->addWidget(plot,1);
    readout=text(right,"","readout");readout->setWordWrap(true);
    plot->readout=[this](QString s){readout->setText(s);readout->setVisible(!s.isEmpty());};
    connect(minus,&QPushButton::clicked,this,[this]{plot->zoom(.8);});
    connect(plus,&QPushButton::clicked,this,[this]{plot->zoom(1.25);});
    connect(fit,&QPushButton::clicked,this,[this]{plot->fit();});
    connect(all,&QPushButton::clicked,this,[this]{plot->fit(true);});
    connect(meshChoice,&QComboBox::currentIndexChanged,this,[this]{refresh();});
    connect(station,&QComboBox::currentIndexChanged,this,[this]{refresh();});

    auto footer=new QHBoxLayout;
    footer->setContentsMargins(16,0,16,0);layout->addLayout(footer);
    status=text(footer,"就绪");status->setWordWrap(true);
    status->setSizePolicy(QSizePolicy::Ignored,QSizePolicy::Preferred);
    footer->setStretch(0,1);
    bar=new QProgressBar;bar->setTextVisible(false);bar->setFixedWidth(95);footer->addWidget(bar);
    folder=button(footer,"运行目录");folder->setEnabled(false);
    connect(folder,&QPushButton::clicked,this,[this]{QDesktopServices::openUrl(QUrl::fromLocalFile(runner.directory()));});
    stop=button(footer,"停止正演");
    connect(stop,&QPushButton::clicked,this,[this]{runner.stop();stop->setEnabled(false);});
    names={"生成模型","剖分网格","开始正演"};
    for(int i=0;i<3;++i) {
        actions[i]=button(footer,names[i],i==2?"primary":"");
        connect(actions[i],&QPushButton::clicked,this,[this,i]{start(Action(i));});
    }
    runner.progress=[this](QString s,int percent){
        status->setText(s);bar->setValue(percent);stop->setVisible(runner.canStop());
    };
    runner.finished=[this](bool ok,QString message){
        busy(false);
        status->setText(message); status->setToolTip(runner.directory()+"/run.log");
        status->setStyleSheet(ok?"color:#00756b;":"color:#a54815;");
        if(ok) showPage(int(requested)); else refresh();
    };
    busy(false);showPage(0);
}

void Window::showPage(int i) {
    page=i;
    for(int j=0;j<3;++j) tabs[j]->setChecked(j==i);
    meshChoice->setVisible(i==1);
    station->setVisible(i==2);
    zoomTools->setVisible(i!=2);
    all->setVisible(i==1);
    refresh();
}

void Window::refresh() {
    bottom->setText(QString("底深 %1 m　 ·　 x ∈ [%2, %3] m").arg(draft.bottom()).arg(draft.left()).arg(draft.right()));
    auto snapshot=page==2?runner.solved:page==1?runner.meshed:nullptr;
    bool fine=meshChoice->currentIndex()==0;
    bool stale=snapshot && !snapshot->matches(draft);
    state->setProperty("stale",stale);
    state->style()->unpolish(state);state->style()->polish(state);
    if(!page) {
        state->setText("实时预览　·　平地矩形异常体");
        details->setText(draft.description());
    } else if(!snapshot) {
        state->setText(page==1?"暂无网格":"暂无正演结果");
        details->clear();
    } else {
        state->setText((stale?"参数已改变，以下为旧结果　·　":"当前模型　·　")+snapshot->model.description());
        auto &mesh=fine?snapshot->fine:snapshot->coarse;
        details->setText(page==1?QString("%1 个节点　·　%2 个三角形").arg(mesh.nodes.size()-1).arg(mesh.cells.size()):
            QString("%1 条响应　·　移动鼠标读取对应频率的数值").arg(2*snapshot->model.stations*snapshot->model.hz.size()));
        state->setToolTip(snapshot->dir);
    }
    plot->showData(page,draft,snapshot,fine,station->currentIndex());
}

void Window::busy(bool running) {
    panel->setEnabled(!running);
    for(auto b:actions) b->setEnabled(!running);
    stop->setVisible(false);stop->setEnabled(true);
    bar->setVisible(running);
    folder->setEnabled(!runner.directory().isEmpty());
}

void Window::start(Action a) {
    if(runner.busy()) return;
    requested=a;
    status->setStyleSheet("");
    busy(true);
    runner.start(a,draft);
    folder->setEnabled(true);
}

void Window::closeEvent(QCloseEvent *event) {
    if(!runner.busy()) return;
    event->ignore();
    if(!runner.canStop()) {
        status->setText("正在准备模型或网格，请稍后关闭");
        return;
    }
    if(QMessageBox::question(this,"正演正在运行","停止当前正演并保留已经完成的结果？",
        QMessageBox::Yes|QMessageBox::No,QMessageBox::No)==QMessageBox::Yes) runner.stop();
}
