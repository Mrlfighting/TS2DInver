// 仅供项目测试使用。按可执行文件名模拟各计算阶段，可在最后的计时标记写出前暂停以复现手动停止。
// Isolated test double. No solver is linked or launched.
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QThread>
#include <QProcess>
#include <cstdio>

int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    if(app.arguments().contains("--child")) {
        QThread::msleep(1700);
        QFile("child-survived.txt").open(QFile::WriteOnly);
        return 0;
    }
    auto name=app.applicationName();
    const auto fixture=qEnvironmentVariable("TS2D_FIXTURE");
    if(fixture.isEmpty()) return 10;
    if(name=="modelgen") {
        const auto dir=app.arguments().last();
        if(!QDir().mkdir(dir)) return 11;
        for(auto &file:QDir(fixture).entryList(QDir::Files))
            if(!QFile::copy(fixture+"/"+file,dir+"/"+file)) return 12;
        return 0;
    }
    if(name=="mesh") return 0;
    if(name=="forward") {
        std::puts("[1/29] 10 Hz");std::fflush(stdout);
        QThread::msleep(800);
        if(!QDir().mkdir("output")) return 13;
        for(QString file:{"forward.csv","observed_data.txt"})
            if(!QFile::copy(fixture+"/output/"+file,"output/"+file)) return 14;
        return 0;
    }
    if(name!="iag") return 15;
    const int limit=app.arguments().value(2).toInt();
    if(app.arguments().value(1)!="--max-iterations" || limit<=0) return 26;
    QFile settings("inversion_settings.txt");
    if(!settings.open(QFile::ReadOnly)) return 16;
    const auto config=settings.readAll();
    if(config.contains("# observed\n1\n")!=QFile::exists("observed_data.txt")) return 16;
    settings.close();
    std::puts("TEST INVERSION");std::fflush(stdout);
    QProcess child;
    const int pauseAt=QFile::exists(app.applicationDirPath()+"/stop-second")?2:
                      QFile::exists(app.applicationDirPath()+"/stop-first")?1:0;
    if(pauseAt) {
        child.start(app.applicationFilePath(),{"--child"});
        if(!child.waitForStarted()) return 17;
    }
    if(!QDir().mkdir("input")) return 18;
    for(auto &file:QDir().entryList({"*.ele","*.node","*.neigh","*.poly"},QDir::Files))
        if(!QFile::rename(file,"input/"+file)) return 19;
    auto write=[](QString path,QByteArray bytes) {
        QFile file(path);
        return file.open(QFile::WriteOnly) && file.write(bytes)==bytes.size();
    };
    if(!write("input/inversion_settings.txt",config)) return 22;
    if(config.contains("# initial\n1 ")) {
        if(!write("input/initial_model.dat","80\n") ||
           !write("input/bostick_points.dat","0 -100 80\n")) return 23;
    }
    for(int i=1;i<=limit;i++) {
        auto step=QString::number(i);
        if(!QDir().mkdir(step) || !write(step+"/x_INV_model.dat","0 10 0\n") ||
           !write(step+"/y_INV_model.dat","0 0 -10\n") ||
           !write(step+"/color_INV_res.dat","100\n")) return 24;
        QFile rms("RMS.txt");
        if(!rms.open(QFile::Append)) return 20;
        if(i==1) rms.write(" The initial RMS is 1.778\nIterations     RMS\n");
        rms.write(QByteArray::number(i)+" 0.12\n");
        // Pause just before the final iteration marker, with a torn log tail.
        if(pauseAt==i) {
            rms.write(QByteArray::number(i+1)+" 0.");
            rms.close();
            if(!write("paused.txt","ready")) return 27;
            QThread::sleep(20);
        }
        rms.close();
        if(!write(step+"/time-iter.txt","done\n")) return 28;
        QThread::msleep(45);
    }
    if(!QDir().mkdir("output") || !QFile::rename("RMS.txt","output/RMS.txt")) return 21;
    if(!write("output/time.txt","initial model resistivity 100\n")) return 25;
    return 0;
}
