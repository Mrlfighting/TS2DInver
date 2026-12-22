#pragma once
#include "plot.h"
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
protected:
    void closeEvent(QCloseEvent *event) override;
private:
    Runner runner;
    Model defaults, draft;
    Plot *plot;
    QLabel *title,*surveySummary;
    QPushButton *addBody,*removeBody,*vertices,*layers,*survey,*file;
    QCheckBox *fixed;
    QComboBox *bodyChoice,*policy;
    QVector<double> stationXs;
    std::array<QLabel*,7> labels{};
    int selected=0;
    bool loading=false;
    void updatePanel();
    void updateParameter(int i,double v);
    void setModel(Model model,QString name);
    void addMenus();
    void openFile(bool directory);
    void saveModel();
    QWidget *panel,*zoomTools;
    QLabel *status,*readout,*details,*state,*bottom;
    QComboBox *meshChoice,*station;
    QProgressBar *bar;
    QPushButton *fold,*stop,*folder,*all;
    std::array<QDoubleSpinBox*,7> fields{};
    std::array<QPushButton*,3> tabs{},actions{};
    int page=0;
    Action requested{};
    void showPage(int i);
    void refresh();
    void start(Action a);
    void busy(bool enabled);
};
