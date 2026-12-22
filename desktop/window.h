#pragma once
#include "plot.h"
#include <QMainWindow>

class QLabel;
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
    QWidget *panel,*zoomTools;
    QLabel *status,*readout,*details,*state,*bottom;
    QComboBox *meshChoice,*station;
    QProgressBar *bar;
    QPushButton *fold,*stop,*folder,*all;
    std::array<QDoubleSpinBox*,6> fields{};
    std::array<QPushButton*,3> tabs{},actions{};
    int page=0;
    Action requested{};
    void showPage(int i);
    void refresh();
    void start(Action a);
    void busy(bool enabled);
};
