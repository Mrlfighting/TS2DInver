#include "window.h"
#include "legacy.h"
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QVBoxLayout>
#include <cmath>

namespace {
QString number(double v) {
    return QString::number(v,'g',QLocale::FloatingPointShortest);
}

// 显示真实生成器算出的区域上限。预览只在临时目录写几何输入，不剖分、不启动求解器。
std::shared_ptr<const Legacy> defaultsFor(const Model &model,const QString &program) {
    if(model.preserve) return model.legacy;
    QTemporaryDir tmp;
    ensure(tmp.isValid(),"无法创建网格设置预览目录");
    auto base=model;
    base.mesh={};
    base.write(tmp.filePath("input"));
    QProcess gen;
    gen.start(program,{"--simulation",tmp.filePath("input"),tmp.filePath("case")});
    ensure(gen.waitForStarted(),"无法启动 modelgen.exe，请检查计算程序目录");
    if(!gen.waitForFinished()) {
        gen.kill();gen.waitForFinished();
        throw std::runtime_error("modelgen.exe timeout");
    }
    ensure(gen.exitStatus()==QProcess::NormalExit && gen.exitCode()==0,
           "无法计算区域面积，请检查模型参数。\n"+QString::fromUtf8(gen.readAllStandardError()));
    auto input=Legacy::read(tmp.filePath("case/2D_model.poly")).legacy;
    ensure(input->regions.size()==model.regionCount(),"自动分区数量与当前模型不符");
    return input;
}

QString regionLabel(const Model &model,const Legacy &base,int row) {
    if(row+1==base.airRegion) return "空气";
    if(model.preserve) {
        int body=base.rectangles.indexOf(row);
        if(body>=0) return QString("矩形异常体 %1").arg(body+1);
        if(base.originalCore) return row==base.coreRegion?"内部背景":"外围背景";
        const auto &r=base.regions[row];
        return QString("区域点 (%1, %2) m").arg(r[1],r[2]);
    }
    if(row==1) return "外围背景（底层）";
    if(row==2) return "内部背景（底层）";
    const int index=row-3;
    if(index<model.bodies.size())
        return QString("异常体 %1 · %2").arg(index+1).arg(model.bodies[index].name());
    const int band=index-model.bodies.size();
    const QStringList parts={"左侧外围","内部","右侧外围"};
    return QString("第 %1 层 · %2").arg(band/3+1).arg(parts[band%3]);
}

double resistivity(const Model &model,const Legacy &base,int row) {
    if(model.preserve && base.editable) {
        int body=base.rectangles.indexOf(row);
        if(body>=0) return model.bodies[body].rho;
        int layer=base.materialLayers[row];
        if(layer>=0) return model.layers[layer].rho;
    }
    return base.attributes[row][1].toDouble();
}
}

void Window::refreshMeshSettings() {
    // 增删异常体或地层会重新编号，不能把旧面积套到新区域。
    if(!draft.mesh.areas.isEmpty() && draft.mesh.areas.size()!=draft.regionCount()) {
        draft.mesh.areas.clear();
        status->setText("区域数量已改变，面积已恢复自动计算，请重新核对网格设置");
    }
    bool grade=draft.mesh.grade<0?(!draft.preserve || draft.legacy->graded):draft.mesh.grade==1;
    QString mode=!draft.mesh.areas.isEmpty()?"自定义面积":draft.preserve?"原文件面积":"自动面积";
    QString range=draft.preserve?"原文件范围":"自适应范围";
    if(auto b=draft.mesh.core)
        range=QString("加密区 x %1 至 %2 m，深 %3 m").arg(number(b->left),number(b->right),number(b->depth));
    if(draft.mesh.domain) range+="\n自定义外框";
    if(draft.mesh.stencil) range+=QString("\n辅助节点间距 %1 m").arg(number(*draft.mesh.stencil));
    meshSummary->setText(range+"\n"+mode+QString(" · %1 个区域 · 测点加密%2").arg(draft.regionCount()).arg(grade?"开":"关"));
}

void Window::editMeshSettings() try {
    const auto issue=draft.problem();
    ensure(issue.isEmpty(),issue);
    const auto base=defaultsFor(draft,runner.modelProgram());
    QDialog dialog(this);
    dialog.setWindowTitle("网格剖分设置");
    dialog.resize(880,625);
    QVBoxLayout layout(&dialog);
    layout.setContentsMargins(20,18,20,18);
    layout.setSpacing(12);
    // 自动模型的第 7～10 号节点由 modelgen 写出。保留旧文件时按连线识别，不能套用该编号。
    auto original=base->originalCore;
    auto outer=base->originalDomain;
    if(!draft.preserve) {
        ensure(base->points.size()>=10,"无法读取自动加密区边界");
        original=CoreBounds{base->points[6][1].toDouble(),base->points[9][1].toDouble(),
                            draft.elevation-base->points[7][2].toDouble()};
        outer=DomainBounds{base->points[0][1].toDouble(),base->points[2][1].toDouble(),
                           draft.elevation-base->points[1][2].toDouble(),
                           base->points[4][2].toDouble()-draft.elevation};
    }
    auto range=new QHBoxLayout;
    auto coreMode=new QComboBox;
    coreMode->setObjectName("coreMode");
    coreMode->addItems({draft.preserve?"沿用原文件范围":"自适应加密范围","自定义加密范围"});
    coreMode->setEnabled(original.has_value());
    coreMode->setCurrentIndex(draft.mesh.core?1:0);
    range->addWidget(coreMode);
    auto field=[](QHBoxLayout *row,const QString &label,const QString &id) {
        row->addSpacing(5);
        row->addWidget(new QLabel(label));
        auto edit=new QLineEdit;
        edit->setObjectName(id);
        edit->setMinimumWidth(70);
        edit->setAlignment(Qt::AlignRight);
        row->addWidget(edit,1);
        return edit;
    };
    auto left=field(range,"左边界 (m)","coreLeft");
    auto right=field(range,"右边界 (m)","coreRight");
    auto depth=field(range,"底部深度 (m)","coreDepth");
    layout.addLayout(range);
    auto rangeHint=new QLabel(original?
        "内部加密区须包围测线和异常体。底部深度从地表向下量取，须低于所有地层界面和测点辅助节点。":
        "无法唯一识别可移动的单层矩形分区，保留原边界。可编辑模型可切换至按当前参数自适应剖分。");
    rangeHint->setWordWrap(true);
    layout.addWidget(rangeHint);
    auto showBounds=[&](std::optional<CoreBounds> b) {
        if(!b) return;
        left->setText(number(b->left));
        right->setText(number(b->right));
        depth->setText(number(b->depth));
    };
    showBounds(draft.mesh.core?draft.mesh.core:original);
    QStringList previous;
    auto enableFields=[](const QList<QLineEdit*> &fields,bool custom) {
        for(auto edit:fields) {
            edit->setReadOnly(!custom);
            edit->setStyleSheet(custom?
                "padding:4px;color:#00787e;background:white;border:1px solid #81b6b8;border-radius:3px;":
                "padding:4px;color:#4b6277;background:#eef2f5;border:1px solid #d0dce5;border-radius:3px;");
        }
    };
    enableFields({left,right,depth},coreMode->currentIndex()==1);
    connect(coreMode,&QComboBox::currentIndexChanged,&dialog,[&](int index) {
        if(!index) {
            previous={left->text(),right->text(),depth->text()};
            showBounds(original);
        } else if(!previous.isEmpty()) {
            left->setText(previous[0]);right->setText(previous[1]);depth->setText(previous[2]);
        }
        enableFields({left,right,depth},index==1);
    });
    auto domainRow=new QHBoxLayout;
    auto useDomain=new QCheckBox("自定义外围计算域");
    useDomain->setObjectName("customDomain");
    useDomain->setEnabled(outer.has_value());
    domainRow->addWidget(useDomain);
    auto outerLeft=field(domainRow,"左界 (m)","domainLeft");
    auto outerRight=field(domainRow,"右界 (m)","domainRight");
    auto bottom=field(domainRow,"地下深度 (m)","domainDepth");
    auto air=field(domainRow,"空气高度 (m)","domainAir");
    layout.addLayout(domainRow);
    auto stepRow=new QHBoxLayout;
    auto useStep=new QCheckBox("自定义辅助节点间距");
    useStep->setObjectName("customStencil");
    useStep->setEnabled(!draft.preserve || (base->originalCore && !base->stationNodes.isEmpty()));
    stepRow->addWidget(useStep);
    auto step=field(stepRow,"垂直间距 h (m)","stencilStep");
    stepRow->addSpacing(8);
    stepRow->addWidget(new QLabel("每个测点下方有 3 个辅助节点，深度为 h、2h、3h。"));
    layout.addLayout(stepRow);
    auto info=new QLabel(draft.preserve?
        "未勾选时沿用原文件。无法确认外框或辅助节点排列的旧模型会锁定相应选项。":
        "未勾选时由生成器自动计算。地下深度和空气高度均以测线地表为基准，通常保留默认值。");
    info->setWordWrap(true);
    layout.addWidget(info);
    // 切换自动值时暂存未应用的输入；“恢复默认”同时丢弃暂存值。
    const QList<QLineEdit*> domainFields={outerLeft,outerRight,bottom,air};
    const QList<QLineEdit*> stepFields={step};
    auto bindFields=[&](QCheckBox *box,const QList<QLineEdit*> &fields,QStringList defaults,QStringList custom) {
        box->setChecked(!custom.isEmpty());
        for(int i=0;i<fields.size();++i)
            fields[i]->setText((box->isChecked()?custom:defaults).value(i));
        enableFields(fields,box->isChecked());
        connect(box,&QCheckBox::toggled,&dialog,[fields,defaults,enableFields](bool on){
            for(int i=0;i<fields.size();++i) {
                auto edit=fields[i];
                if(!on) edit->setProperty("saved",edit->text());
                edit->setText(on && edit->property("saved").isValid()?edit->property("saved").toString():defaults.value(i));
            }
            enableFields(fields,on);
        });
    };
    auto domainText=[](const std::optional<DomainBounds> &b) {
        return b?QStringList{number(b->left),number(b->right),number(b->depth),number(b->air)}:QStringList{};
    };
    bindFields(useDomain,domainFields,domainText(outer),domainText(draft.mesh.domain));
    bindFields(useStep,stepFields,{base->stationStep>0?number(base->stationStep):QString()},
               draft.mesh.stencil?QStringList{number(*draft.mesh.stencil)}:QStringList{});
    auto options=new QHBoxLayout;
    auto mode=new QComboBox;
    mode->setObjectName("areaMode");
    mode->addItems({draft.preserve?"沿用原文件面积":"自动计算网格面积","自定义网格面积"});
    mode->setCurrentIndex(draft.mesh.areas.isEmpty()?0:1);
    options->addWidget(mode);
    options->addStretch();
    auto grade=new QCheckBox("测点附近自适应加密");
    grade->setObjectName("stationGrading");
    grade->setChecked(draft.mesh.grade<0?base->graded:draft.mesh.grade==1);
    bool supported=base->graded || (base->airRegion>0 && base->stationStep>0);
    grade->setEnabled(supported);
    options->addWidget(grade);
    layout.addLayout(options);
    auto hint=new QLabel("正演网格从反演网格继续细分。选自定义后，双击最后两列修改面积。面积越小，计算开销通常越大。");
    hint->setWordWrap(true);
    layout.addWidget(hint);
    auto table=new QTableWidget(base->regions.size(),5);
    table->setObjectName("areaTable");
    table->setHorizontalHeaderLabels({"编号","区域","电阻率 (Ω·m)","反演最大面积 (m²)","正演最大面积 (m²)"});
    table->verticalHeader()->hide();
    table->verticalHeader()->setDefaultSectionSize(34);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(0,QHeaderView::Fixed);
    table->setColumnWidth(0,54);
    table->setAlternatingRowColors(true);
    table->setStyleSheet("QTableWidget{border:1px solid #d9e4eb;gridline-color:#e1e9ee;alternate-background-color:#f5f8fa;}"
                         "QHeaderView::section{background:#ebf3f5;color:#20425c;border:none;padding:8px 2px;}");
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    layout.addWidget(table,1);
    QVector<QStringList> defaults,edited;
    for(int i=0;i<table->rowCount();++i) {
        QStringList labels={QString::number(i+1),regionLabel(draft,*base,i),number(resistivity(draft,*base,i))};
        defaults.append({base->regions[i][4],number(base->forwardAreas[i])});
        edited.append(draft.mesh.areas.isEmpty()?defaults.last():
                      QStringList{number(draft.mesh.areas[i][0]),number(draft.mesh.areas[i][1])});
        for(int j=0;j<5;++j) {
            auto cell=new QTableWidgetItem(labels.value(j));
            cell->setTextAlignment(Qt::AlignCenter);
            cell->setFlags(cell->flags() & ~Qt::ItemIsEditable);
            if(j==1) cell->setToolTip(labels[j]);
            table->setItem(i,j,cell);
        }
    }
    auto note=new QLabel;
    note->setWordWrap(true);
    note->setStyleSheet("background:#eef6f6;color:#235860;padding:9px;border-radius:5px;");
    layout.addWidget(note);
    auto update=[&] {
        if(!supported) note->setText("无法确认唯一空气区或统一的测点差分间距，保留原区域加密方式。");
        else note->setText(grade->isChecked()?
            "正演时在测点附近进一步加密。实际面积约束取区域上限和局部上限中的较小值。":
            "正演仅按区域上限加密。关闭此项不会删除原有测点和辅助节点。");
    };
    auto fill=[&] {
        const bool custom=mode->currentIndex()==1;
        for(int i=0;i<table->rowCount();++i) for(int j=0;j<2;++j) {
            auto cell=table->item(i,3+j);
            cell->setText((custom?edited:defaults)[i][j]);
            cell->setFlags(cell->flags().setFlag(Qt::ItemIsEditable,custom));
            cell->setForeground(QColor(custom?"#00787e":"#546d81"));
        }
    };
    connect(mode,&QComboBox::currentIndexChanged,&dialog,[&](int index) {
        if(!index) for(int i=0;i<table->rowCount();++i)
            for(int j=0;j<2;++j) edited[i][j]=table->item(i,3+j)->text();
        fill();
    });
    connect(grade,&QCheckBox::toggled,&dialog,update);
    connect(coreMode,&QComboBox::currentIndexChanged,&dialog,update);
    for(auto edit:{left,right,depth,outerLeft,outerRight,bottom,air,step})
        connect(edit,&QLineEdit::textChanged,&dialog,update);
    connect(table,&QTableWidget::cellChanged,&dialog,update);
    fill();update();
    auto buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    auto ok=buttons->button(QDialogButtonBox::Ok);
    ok->setText("应用");ok->setObjectName("primary");
    ok->setStyleSheet("background:#00787e;color:white;padding:6px 20px;");
    buttons->button(QDialogButtonBox::Cancel)->setText("取消");
    auto reset=buttons->addButton(QDialogButtonBox::Reset);
    reset->setText("恢复默认");
    connect(reset,&QPushButton::clicked,&dialog,[&] {
        coreMode->setCurrentIndex(0);previous.clear();showBounds(original);
        useDomain->setChecked(false);useStep->setChecked(false);
        for(auto edit:domainFields+stepFields) edit->setProperty("saved",QVariant());
        mode->setCurrentIndex(0);edited=defaults;grade->setChecked(base->graded);fill();update();
    });
    layout.addWidget(buttons);
    connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    connect(buttons,&QDialogButtonBox::accepted,&dialog,[&] {
        MeshSettings next;
        for(auto edit:{left,right,depth,outerLeft,outerRight,bottom,air,step}) {
            if(edit->isReadOnly()) continue;
            bool ok=false;
            const double v=edit->text().trimmed().toDouble(&ok);
            if(!ok || !std::isfinite(v)) {
                note->setText("边界、深度、高度和间距须填写有效数值。");
                edit->setFocus();return;
            }
        }
        if(useDomain->isChecked())
            next.domain=DomainBounds{outerLeft->text().toDouble(),outerRight->text().toDouble(),
                                     bottom->text().toDouble(),air->text().toDouble()};
        if(useStep->isChecked()) next.stencil=step->text().toDouble();
        if(coreMode->currentIndex())
            next.core=CoreBounds{left->text().toDouble(),right->text().toDouble(),depth->text().toDouble()};
        if(next.core || next.domain || next.stencil) {
            auto check=draft;
            check.mesh=next;
            if(!draft.preserve && !check.mesh.core) check.mesh.core=original;
            const auto issue=check.coreProblem();
            if(!issue.isEmpty()) {note->setText(issue);return;}
            if(!draft.preserve) {
                const auto &b=*check.mesh.core;
                const auto d=next.domain.value_or(*outer);
                if(b.left<=d.left || b.right>=d.right || b.depth>=d.depth || d.air+draft.elevation<=0) {
                    note->setText("外围计算域须包含整个内部加密区和 z = 0 平面。");return;
                }
                if(b.depth<=std::max(draft.elevation,3*next.stencil.value_or(base->stationStep))) {
                    note->setText("底部须低于 z = 0 和最深的测点辅助节点。");return;
                }
            }
        }
        if(grade->isChecked()!=base->graded) next.grade=grade->isChecked()?1:0;
        if(mode->currentIndex()==1) {
            for(int i=0;i<table->rowCount();++i) {
                std::array<double,2> pair{};
                for(int j=0;j<2;++j) {
                    bool valid=false;
                    pair[j]=table->item(i,3+j)->text().trimmed().toDouble(&valid);
                    if(!valid || !std::isfinite(pair[j]) || pair[j]<=0) {
                        table->setCurrentCell(i,3+j);
                        note->setText(QString("第 %1 区的%2面积必须是有限正数，单位为 m²。").arg(i+1).arg(j?"正演":"反演"));
                        return;
                    }
                }
                next.areas.append(pair);
            }
        }
        if(!(draft.mesh==next)) {
            const bool boundsChanged=!(draft.mesh.core==next.core && draft.mesh.domain==next.domain);
            draft.mesh=next;
            status->setText("网格设置已更新 · 下次计算按新设置剖分");
            updatePanel();
            if(page==0 && boundsChanged) plot->fit(next.core && !next.domain);
        }
        dialog.accept();
    });
    dialog.exec();
} catch(const std::exception &e) {
    QMessageBox::warning(this,"网格剖分设置",QString::fromUtf8(e.what()));
}
