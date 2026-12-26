#pragma once
#include "plot.h"
#include "project.h"
class QSystemTrayIcon;
#include <QMainWindow>

class QLabel;
class QCheckBox;
class QComboBox;
class QPushButton;
class QDoubleSpinBox;
class QProgressBar;
class Window : public QMainWindow {
public:
    explicit Window(const QString &root);
    Window(const QString &root,const QString &jobs);
    void openResult(const QString &csv);
protected:
    void closeEvent(QCloseEvent *event) override;
private:
    Runner runner;
    Project project;
    QString temporaryJobs;
    QSystemTrayIcon *tray=nullptr;
    bool background=false,exitAfterStop=false;
    void setupTray();
    void restoreWindow();
    void notifyFinished(bool ok,const QString &message);
    InversionOptions initial;
    bool confirmInversion(QByteArray &observed);
    void viewInversion(const QString &dir);
    void projectMenu(QMenu *menu);
    bool saveProject(bool copy=false);
    void openProject(const QString &dir);
    void openHistory();
    void packProject();
    void importProject();
    Model defaults, draft;
    Plot *plot;
    QLabel *title,*surveySummary;
    QPushButton *addBody,*removeBody,*vertices,*layers,*survey,*file;
    QCheckBox *fixed;
    QComboBox *bodyChoice,*policy;
    QVector<double> stationXs,frequenciesHz;
    QComboBox *method,*frequency,*quantity;
    QCheckBox *smooth;
    QWidget *mapOptions;
    QString openedFolder;
    // 仅在预览已停止任务时设置最后完整轮号，正常结束的任务用 0 表示读取全部。
    int previewThrough=0;
    std::array<QLabel*,7> labels{};
    int selected=0;
    bool loading=false;
    void updatePanel();
    void editMeshSettings();
    void refreshMeshSettings();
    QLabel *meshSummary;
    void updateParameter(int i,double v);
    void setModel(Model model,QString name);
    void addMenus();
    void openFile(bool directory);
    void saveModel();
    QWidget *panel,*zoomTools;
    QLabel *status,*readout,*details,*state,*bottom;
    QComboBox *meshChoice,*station;
    QProgressBar *bar;
    QPushButton *fold,*stop,*folder,*preview,*all;
    std::array<QDoubleSpinBox*,7> fields{};
    std::array<QPushButton*,4> tabs{};
    std::array<QPushButton*,4> actions{};
    int page=0;
    Action requested{};
    void showPage(int i);
    void refresh();
    void start(Action a);
    void busy(bool enabled);
};
