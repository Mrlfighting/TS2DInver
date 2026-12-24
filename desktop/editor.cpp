#include "editor.h"
#include "legacy.h"
#include "tables.h"
#include <QApplication>
#include <QClipboard>
#include <QDialogButtonBox>
#include <QComboBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QShortcut>
#include <QSpinBox>
#include <QTableWidget>
#include <cmath>

namespace {
QString str(double x) {return QString::number(x,'g',QLocale::FloatingPointShortest);}
double number(QString s,QString name) {
    bool ok;
    double v=s.trimmed().toDouble(&ok);
    ensure(ok && std::isfinite(v),name+" 需要有效数字");
    return v;
}

QDialogButtonBox *buttons(QDialog &d,QVBoxLayout *layout) {
    auto b=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    b->button(QDialogButtonBox::Ok)->setText("应用");
    b->button(QDialogButtonBox::Cancel)->setText("取消");
    QObject::connect(b,&QDialogButtonBox::rejected,&d,&QDialog::reject);
    layout->addWidget(b);
    return b;
}

Table chooseColumns(QWidget *parent,Table rows,QStringList labels,QString xlsx={}) {
    QDialog d(parent);
    d.setWindowTitle("导入预览 · 选择对应列");d.resize(670,460);
    auto layout=new QVBoxLayout(&d);
    QComboBox *sheet=nullptr;
    QVector<Sheet> book;
    if(!xlsx.isEmpty()) {
        sheet=new QComboBox;
        book=sheets(xlsx);
        for(auto item:book) sheet->addItem(item.name);
        layout->addWidget(sheet);
    }
    auto preview=new QTableWidget;
    preview->setEditTriggers(QAbstractItemView::NoEditTriggers);
    layout->addWidget(preview);
    QFormLayout *map=new QFormLayout;
    layout->addLayout(map);
    auto first=new QSpinBox;
    map->addRow("起始数据行（非空行）",first);
    QVector<QComboBox*> columns;
    bool allowMissing=labels.last()=="高程 z (m)";
    for(auto name:labels) {
        auto b=new QComboBox;
        columns<<b;map->addRow(name,b);
    }
    auto ok=buttons(d,layout);
    Table result;
    auto fill=[&] {
        if(sheet) rows=loadSheet(xlsx,book[sheet->currentIndex()].entry);
        int n=0;
        for(const auto &r:rows) n=qMax(n,int(r.size()));
        ensure(n>0 && n<=1024 && rows.size()<=100000,"表格为空或超出可导入范围");
        preview->clear();
        preview->setColumnCount(n);preview->setRowCount(qMin(12,int(rows.size())));
        for(int i=0;i<preview->rowCount();++i) for(int j=0;j<rows[i].size();++j)
            preview->setItem(i,j,new QTableWidgetItem(rows[i][j]));
        first->setRange(1,rows.size());
        bool numeric=false;rows[0].value(0).toDouble(&numeric);
        first->setValue(numeric?1:2);
        for(int i=0;i<columns.size();++i) {
            auto c=columns[i];c->clear();
            for(int j=0;j<n;++j) c->addItem(QString("第 %1 列").arg(j+1),j);
            if(allowMissing && i==1) c->addItem("使用当前统一高程",-1);
            c->setCurrentIndex(qMin(i,c->count()-1));
        }
        ok->button(QDialogButtonBox::Ok)->setEnabled(true);
    };
    auto refresh=[&]{
        try {fill();}
        catch(const std::exception &e) {
            ok->button(QDialogButtonBox::Ok)->setEnabled(false);
            QMessageBox::warning(&d,"无法读取工作表",QString::fromUtf8(e.what()));
        }
    };
    if(sheet) QObject::connect(sheet,&QComboBox::currentIndexChanged,&d,refresh);
    QObject::connect(ok,&QDialogButtonBox::accepted,&d,[&] {
        result.clear();
        if(columns.size()>1 && columns[0]->currentData()==columns[1]->currentData()) {
            QMessageBox::warning(&d,"检查列","请分别选择两个不同的数据列");return;
        }
        for(int i=first->value()-1;i<rows.size();++i) {
            QStringList r;bool empty=true;
            for(auto col:columns) {
                int j=col->currentData().toInt();
                if(j<0) continue;
                auto val=rows[i].value(j).trimmed();
                if(!val.isEmpty()) empty=false;
                r<<val;
            }
            if(!empty) result<<r;
        }
        if(result.isEmpty()) {QMessageBox::warning(&d,"导入","所选列无数据");return;}
        d.accept();
    });
    if(sheet) refresh(); else fill();
    return d.exec()==QDialog::Accepted?result:Table{};
}
}

// 测点、频率、地层和多边形顶点共用表格编辑器。先在模型副本上应用整张表，校验通过后再替换当前模型。
bool editTable(QWidget *parent,Model &model,Edit type,int selected) {
    QDialog d(parent);
    d.setMinimumWidth(585);d.resize(680,555);
    bool survey=type==Edit::Survey,freq=type==Edit::Frequency,layers=type==Edit::Layers;
    QStringList labels;
    Table rows;
    QString hint;
    if(survey) {
        d.setWindowTitle("测点坐标");labels={"位置 x (m)","高程 z (m)"};
        for(double x:model.xs) rows.append(QStringList{str(x),str(model.elevation)});
        hint="按 x 递增排列。平地模型要求测点高程一致，导入时保留原值供核对。";
    } else if(freq) {
        d.setWindowTitle(model.methodName()+" 频率");labels={"频率 (Hz)"};
        for(double f:model.hz) rows.append(QStringList{str(f)});
        hint="保留输入顺序。每行一个正频率，不得重复。";
    } else if(layers) {
        d.setWindowTitle("水平地层");labels={"电阻率 (Ω·m)","厚度 (m)"};
        for(auto l:model.layers) rows.append(QStringList{str(l.rho),str(l.thickness)});
        hint="从地表往下排列，最后一层厚度填 0。仅保留一行即为均匀半空间背景。";
    } else {
        d.setWindowTitle("凸多边形顶点");labels={"位置 x (m)","深度 (m)"};
        for(auto p:model.bodies[selected].vertices) rows.append(QStringList{str(p.x()),str(p.y())});
        hint="沿边界顺时针或逆时针输入，不重复首点。深度向下为正，顶点 x、z 为整米。";
    }
    auto layout=new QVBoxLayout(&d);
    auto help=new QLabel(hint);help->setWordWrap(true);layout->addWidget(help);
    auto table=new QTableWidget(0,labels.size());
    table->setHorizontalHeaderLabels(labels);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    auto show=[&](const Table &input) {
        table->setRowCount(0);
        table->setRowCount(input.size());
        for(int i=0;i<input.size();++i) for(int j=0;j<labels.size();++j) {
            auto s=input[i].value(j);
            if(survey && j==1 && input[i].size()==1) s=str(model.elevation);
            table->setItem(i,j,new QTableWidgetItem(s));
        }
    };
    auto safe=[&](auto fn) {
        try {fn();} catch(const std::exception &e) { QMessageBox::warning(&d,"检查输入",QString::fromUtf8(e.what())); }
    };
    auto row=new QHBoxLayout;
    if(survey || freq) {
        auto make=[&](QString label,double initial) {
            row->addWidget(new QLabel(label));
            auto field=new QLineEdit(str(initial)); row->addWidget(field); return field;
        };
        auto start=make(survey?"起点":"起始 Hz",survey?model.xs.first():*std::min_element(model.hz.begin(),model.hz.end()));
        auto step=make(survey?"间距":"截止 Hz",survey?model.xs[1]-model.xs[0]:*std::max_element(model.hz.begin(),model.hz.end()));
        auto count=make("数量",rows.size());
        auto z=survey?make("高程",model.elevation):nullptr;
        auto generate=new QPushButton(survey?"等距生成":"对数生成"); row->addWidget(generate);
        layout->addLayout(row);
        if(freq && model.method==Method::AMT) {
            auto preset=new QPushButton("填入 AMT 示例频率 · 10 – 10,000 Hz，31 个对数等距频点");
            layout->addWidget(preset);
            QObject::connect(preset,&QPushButton::clicked,&d,[start,step,count,generate]{
                start->setText("10");step->setText("10000");count->setText("31");
                generate->click();
            });
        }
        QObject::connect(generate,&QPushButton::clicked,&d,[&,start,step,count,z]{safe([&]{
            int n=count->text().toInt();
            ensure(n>=2 && n<=100000,"生成数量应在 2 至 100000 之间");
            double a=number(start->text(),"起点"),b=number(step->text(),"间距或截止值");
            Table next;
            if(survey) {
                ensure(b>0,"间距应为正数");
                for(int i=0;i<n;++i) next.append(QStringList{str(a+i*b),z->text()});
            } else for(auto f:logarithmic(a,b,n)) next.append(QStringList{str(f)});
            show(next);
        });});
    } else delete row;
    show(rows);layout->addWidget(table);
    auto tools=new QHBoxLayout;
    layout->addLayout(tools);
    auto add=[&](QString name,auto fn){
        auto b=new QPushButton(name);tools->addWidget(b);
        QObject::connect(b,&QPushButton::clicked,&d,[&,fn]{safe(fn);});
    };
    bool locked=layers && model.preserve;
    if(!locked) {
        add("插入行",[&]{
            int i=table->currentRow();
            if(i<0) i=layers?qMax(0,table->rowCount()-1):table->rowCount();
            table->insertRow(i);table->setCurrentCell(i,0);
        });
        add("删除行",[&]{table->removeRow(table->currentRow());});
    }
    tools->addStretch();
    auto paste=[&]{
        auto input=chooseColumns(&d,delimited(QApplication::clipboard()->text()),labels);
        if(!input.empty()) show(input);
    };
    add("粘贴整表",paste);
    auto shortcut=new QShortcut(QKeySequence::Paste,table);
    QObject::connect(shortcut,&QShortcut::activated,&d,[&]{safe(paste);});
    add("导入文件…",[&]{
        auto file=QFileDialog::getOpenFileName(&d,"选择表格",{},"数据 (*.xlsx *.csv *.txt *.poly)");
        if(file.isEmpty()) return;
        auto name=QFileInfo(file).fileName().toLower();
        Table input;
        if(freq && (name=="f.poly" || (name=="frequency.txt" && readFile(file).trimmed().startsWith('#')))) {
            for(auto f:frequencies(file)) input.append(QStringList{str(f)});
        } else if(name.endsWith(".xlsx")) input=chooseColumns(&d,{},labels,file);
        else input=chooseColumns(&d,delimited(QString::fromUtf8(readFile(file))),labels);
        if(!input.empty()) show(input);
    });
    auto ok=buttons(d,layout);
    QObject::connect(ok,&QDialogButtonBox::accepted,&d,[&]{safe([&]{
        Model next=model;
        if(survey) next.xs.clear();
        if(freq) next.hz.clear();
        if(layers) next.layers.clear();
        QPolygonF pts;
        for(int i=0;i<table->rowCount();++i) {
            auto get=[&](int j) {
                auto item=table->item(i,j);
                return number(item?item->text():"",QString("第 %1 行 %2").arg(i+1).arg(labels[j]));
            };
            double v=get(0);
            if(survey) {
                double h=get(1);if(i==0) next.elevation=h;
                ensure(h==next.elevation,"测点高程不一致。请检查原值或手动设置统一高程。");
                next.xs<<v;
            } else if(freq) next.hz<<v;
            else if(layers) next.layers.append(Layer{v,get(1)});
            else pts<<QPointF(v,get(1));
        }
        if(type==Edit::Vertices) next.bodies[selected].vertices=pts;
        auto issue=next.problem();
        ensure(issue.isEmpty(),issue);
        model=next;
        d.accept();
    });});
    return d.exec()==QDialog::Accepted;
}
