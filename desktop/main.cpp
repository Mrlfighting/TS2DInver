#include "window.h"
#include <QApplication>
#include <QDir>
#include <QMessageBox>

int main(int argc,char **argv) {
    QApplication app(argc,argv);
    app.setApplicationName("TS2DInver");
    app.setStyle("Fusion");
    app.setFont(QFont("Microsoft YaHei UI",10));
    const auto bin=app.applicationDirPath();
    const auto root=QFile::exists(bin+"/examples/forward.exe")?bin:QDir::cleanPath(bin+"/../..");
    const bool check=app.arguments().contains("--smoke-test");
    try {
        Window window(root);
        if(check) {
            for(QString name:{"mesh","modelgen","triangle","forward","iag","plot"})
                if(!QFile::exists(root+"/examples/"+name+".exe")) return 2;
            return window.grab().isNull()?3:0;
        }
        window.show();
        return app.exec();
    } catch(const std::exception &e) {
        if(check) return 1;
        QMessageBox::critical(nullptr,"无法启动 TS2DInver",QString::fromUtf8(e.what()));
        return 1;
    }
}
