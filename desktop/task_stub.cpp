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
    QFile settings("inversion_settings.txt");
    if(!settings.open(QFile::ReadOnly) ||
       settings.readAll().contains("# observed\n1\n")!=QFile::exists("observed_data.txt")) return 16;
    std::puts("TEST INVERSION");std::fflush(stdout);
    QProcess child;
    if(qEnvironmentVariableIsSet("TS2D_TEST_STOP")) {
        child.start(app.applicationFilePath(),{"--child"});
        if(!child.waitForStarted()) return 17;
    }
    if(!QDir().mkdir("input")) return 18;
    for(auto &file:QDir().entryList({"*.ele","*.node","*.neigh","*.poly"},QDir::Files))
        if(!QFile::rename(file,"input/"+file)) return 19;
    for(int i=1;i<=30;i++) {
        QFile rms("RMS.txt");
        if(!rms.open(QFile::Append)) return 20;
        if(i==1) rms.write("Iterations     RMS\n");
        rms.write(QByteArray::number(i)+" 0.12\n");
        rms.close();
        QThread::msleep(45);
    }
    if(!QDir().mkdir("output") || !QFile::rename("RMS.txt","output/RMS.txt")) return 21;
    return 0;
}
