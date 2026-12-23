#include "window.h"
#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QDesktopServices>
#include <QUrl>
#include <QFileDialog>
#include <QLabel>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSystemTrayIcon>
#include <QVBoxLayout>

namespace {
QString destination(QWidget *parent,QString prompt,QString path={}) {
    return QFileDialog::getSaveFileName(parent,prompt,path,{},nullptr,QFileDialog::DontConfirmOverwrite);
}
QDialogButtonBox *buttons(QDialog &dialog,QVBoxLayout &layout,QString title) {
    auto row=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel);
    row->button(QDialogButtonBox::Ok)->setText(title);
    row->button(QDialogButtonBox::Cancel)->setText("取消");
    QObject::connect(row,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    QObject::connect(row,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    layout.addWidget(row);
    return row;
}
}

void Window::projectMenu(QMenu *menu) {
    menu->addAction("打开项目目录…",this,[this]{openFile(true);});
    auto save=menu->addAction("保存项目",this,[this]{if(!runner.busy()) saveProject();});
    save->setShortcut(QKeySequence::Save);
    addAction(save);
    menu->addAction("项目另存为…",this,[this]{saveProject(true);});
    menu->addAction("任务记录…",this,[this]{openHistory();});
    menu->addSeparator();
    menu->addAction("打包项目…",this,[this]{packProject();});
    menu->addAction("导入项目包…",this,[this]{importProject();});
    menu->addSeparator();
}

bool Window::saveProject(bool copy) {
    QString path=project.dir;
    if(path.isEmpty() || copy) path=destination(this,"保存项目 · 输入新文件夹名");
    if(path.isEmpty()) return false;
    try {
        project.save(path,draft);
        runner.setJobs(path+"/runs");
        title->setText(QDir(path).dirName().left(15));
        title->setToolTip(path);
        setWindowTitle("TS2DInver   ·   "+QDir(path).dirName());
        status->setText("项目已保存");
        status->setToolTip(path);
        return true;
    } catch(const std::exception &e) {
        QMessageBox::warning(this,"无法保存项目",QString::fromUtf8(e.what()));
        return false;
    }
}

void Window::openProject(const QString &dir) {
    Project loaded;
    auto model=loaded.open(dir);
    setModel(model,QDir(dir).dirName());
    title->setToolTip(dir);
    project=loaded;
    runner.setJobs(dir+"/runs");
    QString warning;
    for(auto it=project.runs.crbegin();it!=project.runs.crend();++it) {
        for(bool mesh:{false,true}) {
            auto &slot=mesh?runner.meshed:runner.solved;
            if(slot) continue;
            try {slot=Project::restore(*it,draft,mesh);}
            catch(const std::exception &e) {warning=QString::fromUtf8(e.what());}
        }
        if(runner.solved && runner.meshed) break;
    }
    openedFolder=dir;
    folder->setText("项目目录");
    folder->setEnabled(true);
    showPage(0);
    status->setText(warning.isEmpty()?QString("已打开项目 · %1 条任务记录").arg(project.runs.size()):"部分历史数据无法读取");
    status->setToolTip(warning.isEmpty()?dir:warning);
}

void Window::openHistory() {
    if(project.runs.isEmpty()) {
        QMessageBox::information(this,"任务记录","尚无任务记录。已打开的外部结果可通过保存项目归档。");
        return;
    }
    try {
        QDialog dialog(this);
        dialog.setWindowTitle("任务记录");
        QVBoxLayout layout(&dialog);
        auto list=new QComboBox;
        for(auto it=project.runs.crbegin();it!=project.runs.crend();++it)
            list->addItem(Project::taskName(*it),*it);
        layout.addWidget(list);
        layout.addWidget(new QLabel("查看只切换历史网格和正演结果，当前参数保持不变。"));
        auto row=buttons(dialog,layout,"查看");
        auto open=row->addButton("打开目录",QDialogButtonBox::ActionRole);
        connect(open,&QPushButton::clicked,&dialog,[&]{dialog.done(2);});
        int choice=dialog.exec();
        if(!choice) return;
        const auto root=list->currentData().toString();
        if(choice==2) {
            QDesktopServices::openUrl(QUrl::fromLocalFile(root));
            return;
        }
        auto mesh=Project::restore(root,draft,true);
        auto result=Project::restore(root,draft,false);
        if(!mesh && !result) {
            QMessageBox::information(this,"任务记录","这条记录没有可显示的完整网格或正演结果，请打开目录查看文件。");
            return;
        }
        if(mesh) runner.meshed=mesh;
        if(result) runner.solved=result;
        openedFolder=root;
        folder->setText("运行目录");folder->setEnabled(true);
        status->setText(Project::taskName(root));
        status->setToolTip(root);
        showPage(result?3:1);
    } catch(const std::exception &e) {QMessageBox::warning(this,"无法读取记录",QString::fromUtf8(e.what()));}
}

void Window::packProject() {
    if(!saveProject()) return;
    QDialog dialog(this);
    dialog.setWindowTitle("打包项目");
    QVBoxLayout layout(&dialog);
    layout.addWidget(new QLabel("包含当前模型、测点和频率。可选内容来自项目内所有任务。"));
    auto mesh=new QCheckBox("包含嵌套网格");
    auto results=new QCheckBox("包含计算结果和迭代文件");
    results->setChecked(true);
    layout.addWidget(mesh);layout.addWidget(results);
    layout.addWidget(new QLabel("勾选任一项会附带任务输入、观测数据和日志。"));
    buttons(dialog,layout,"选择保存位置");
    if(!dialog.exec()) return;
    auto zip=destination(this,"保存项目包 · 选择新文件名",project.dir+".zip");
    if(zip.isEmpty()) return;
    if(!zip.endsWith(".zip",Qt::CaseInsensitive)) zip+=".zip";
    try {
        project.pack(zip,mesh->isChecked(),results->isChecked());
        status->setText("已打包 · "+QFileInfo(zip).fileName());status->setToolTip(zip);
    } catch(const std::exception &e) {QMessageBox::warning(this,"打包失败",QString::fromUtf8(e.what()));}
}

void Window::importProject() {
    auto zip=QFileDialog::getOpenFileName(this,"选择项目包",{},"项目包 (*.zip)");
    if(zip.isEmpty()) return;
    auto dest=destination(this,"导入项目 · 输入新文件夹名",zip.chopped(4)+"-导入");
    if(dest.isEmpty()) return;
    try {Project::unpack(zip,dest);openProject(dest);}
    catch(const std::exception &e) {QMessageBox::warning(this,"导入失败",QString::fromUtf8(e.what()));}
}

bool Window::confirmInversion(QByteArray &observed) {
    QDialog dialog(this);
    dialog.setWindowTitle("确认反演");
    QVBoxLayout layout(&dialog);
    layout.addWidget(new QLabel(QString("%1　·　%2 个测点 × %3 个频率　·　TE + TM\n视电阻率和相位　·　不加噪声　·　30 轮")
                                .arg(draft.methodName()).arg(draft.xs.size()).arg(draft.hz.size())));
    auto source=new QComboBox;
    source->addItem("使用当前模型合成数据");
    if(runner.solved && runner.solved->matches(draft)) {
        auto path=runner.solved->dir+"/output/observed_data.txt";
        if(QFile::exists(path)) source->addItem("使用匹配的正演观测文件",path);
    }
    source->addItem("选择外部观测文件…","browse");
    layout.addWidget(source);
    layout.addWidget(new QLabel("外部数据需先 TE 后 TM，各组按频率、测点排列。\n请核对顺序，文件本身不含坐标和频率。\n反演可能需要较长时间和大量内存。"));
    auto row=buttons(dialog,layout,"确认开始反演");
    row->button(QDialogButtonBox::Cancel)->setDefault(true);
    if(!dialog.exec()) return false;
    auto path=source->currentData().toString();
    if(path.isEmpty()) return true;
    if(path=="browse") path=QFileDialog::getOpenFileName(this,"选择观测文件",{},"观测文件 (*.txt)");
    if(path.isEmpty()) return false;
    try {
        observed=readFile(path);
        validateObserved(observed,draft);
        return true;
    } catch(const std::exception &e) {
        QMessageBox::warning(this,"观测文件无效",QString::fromUtf8(e.what()));
        return false;
    }
}

void Window::setupTray() {
    QPixmap icon(64,64);
    icon.fill(Qt::transparent);
    QPainter p(&icon);
    p.setRenderHint(QPainter::Antialiasing);
    p.setBrush(QColor("#00787e"));p.setPen(Qt::NoPen);
    p.drawRoundedRect(0,0,64,64,14,14);
    p.setPen(QPen(Qt::white,5,Qt::SolidLine,Qt::RoundCap,Qt::RoundJoin));
    p.drawPolyline(QPolygon{{7,33},{18,33},{25,15},{36,49},{44,28},{49,33},{57,33}});
    p.end();
    setWindowIcon(QIcon(icon));
    tray=new QSystemTrayIcon(windowIcon(),this);
    auto menu=new QMenu(this);
    menu->addAction("恢复窗口",this,&Window::restoreWindow);
    menu->addAction("打开运行目录",folder,&QPushButton::click);
    menu->addAction("退出",this,[this]{restoreWindow();close();});
    tray->setContextMenu(menu);
    connect(tray,&QSystemTrayIcon::activated,this,[this](auto reason){
        if(reason==QSystemTrayIcon::Trigger || reason==QSystemTrayIcon::DoubleClick) restoreWindow();
    });
    connect(tray,&QSystemTrayIcon::messageClicked,this,&Window::restoreWindow);
}

void Window::restoreWindow() {
    background=false;
    tray->hide();
    showNormal();raise();activateWindow();
}

void Window::notifyFinished(bool ok,const QString &message) {
    if(exitAfterStop) {QTimer::singleShot(0,this,&Window::close);return;}
    if(!background) return;
    if(tray->isVisible() && tray->isSystemTrayAvailable() && tray->supportsMessages()) {
        tray->setToolTip(message);
        tray->showMessage("TS2DInver",message,ok?QSystemTrayIcon::Information:QSystemTrayIcon::Warning);
    } else restoreWindow();
}

void Window::closeEvent(QCloseEvent *event) {
    if(!runner.busy()) {tray->hide();event->accept();return;}
    event->ignore();
    if(exitAfterStop) return;
    QMessageBox box(QMessageBox::Question,"任务正在运行","关闭窗口后如何处理本次任务？",QMessageBox::NoButton,this);
    bool available=tray->isSystemTrayAvailable();
    auto keep=box.addButton(available?"后台运行（系统托盘）":"后台运行（最小化）",QMessageBox::AcceptRole);
    auto quit=box.addButton("停止并退出",QMessageBox::DestructiveRole);
    box.setDefaultButton(box.addButton("取消",QMessageBox::RejectRole));
    box.exec();
    if(box.clickedButton()!=keep && box.clickedButton()!=quit) return;
    if(!runner.busy()) {
        if(box.clickedButton()==quit) event->accept();
        return;
    }
    if(box.clickedButton()==quit) {
        exitAfterStop=true;
        runner.stop();
        return;
    }
    background=true;
    if(available) {
        tray->setToolTip(status->text());tray->show();hide();
    } else showMinimized();
}
