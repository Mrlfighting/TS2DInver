#include "window.h"
#include <QApplication>
#include <QDir>
#include <QMessageBox>

int main(int argc,char **argv) {
    QApplication app(argc,argv);
    app.setApplicationName("TS2DInver");
    app.setStyle("Fusion");
    app.setFont(QFont("Microsoft YaHei UI",10));
    const auto root=QDir::cleanPath(app.applicationDirPath()+"/../..");
    try {
        Window window(root);
        window.show();
        return app.exec();
    } catch(const std::exception &e) {
        QMessageBox::critical(nullptr,"无法启动 TS2DInver",QString::fromUtf8(e.what()));
        return 1;
    }
}
