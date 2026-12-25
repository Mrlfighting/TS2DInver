#include "project.h"
#include "legacy.h"
#include <QDirIterator>
#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QTemporaryDir>
#include <QUuid>
#include <QtCore/private/qzipreader_p.h>
#include <QtCore/private/qzipwriter_p.h>

namespace {
const QRegularExpression id(R"(^[0-9]{8}-[0-9]{6}-[a-f0-9]{8}$)");
const QRegularExpression revision("^[a-f0-9]{32}$");
const QRegularExpression parameters(R"(^(2D_model\.(txt|poly)|f\.poly|ts2d-(method|mesh)\.txt|model_(attribute|refinement)\.poly|frequency\.txt|inversion_settings\.txt|observed_data\.txt)$)");
const QRegularExpression grid(R"(^(input/)?((forward|inversion)\.(ele|node|neigh)|(x|y|color)_FWD_model\.dat)$)");
const QRegularExpression output(R"(^(forward\.tmp/(forward\.csv|observed_data\.txt)|output/(forward\.csv|observed_data\.txt|RMS\.txt|time\.txt)|RMS\.txt|time\.txt|input/(r0_obs\.txt|initial_model\.dat|bostick_points\.dat)|[1-9][0-9]{0,9}/(output_resistivity\.vtk|[xy]_INV_model\.dat|color_INV_res\.dat|r0_fwd\.txt|time-iter\.txt))$)");
// 项目另存、打包和导入共用文件白名单。仅保留可恢复的输入、任务信息和选定的数据，HTML 及 SVG 可按需重建。
bool allowed(QString path,bool meshes=true,bool results=true) {
    if(path.contains('\\') || path.contains("..") || path.contains('\n') || path.contains('\r')) return false;
    if(path=="project.json") return true;
    auto parts=path.split('/');
    if(parts.size()<3) return false;
    if(parts[0]=="draft") return parts.size()==3 && revision.match(parts[1]).hasMatch() &&
                                parameters.match(parts[2]).hasMatch();
    if(parts[0]!="runs" || !id.match(parts[1]).hasMatch() || (!meshes && !results)) return false;
    path=parts.mid(2).join('/');
    if(path=="task.txt" || path=="run.log") return true;
    if(path.startsWith("input/")) return parameters.match(path.mid(6)).hasMatch();
    if(!path.startsWith("case/")) return false;
    path.remove(0,5);
    if((meshes && grid.match(path).hasMatch()) || (results && output.match(path).hasMatch())) return true;
    if(path.startsWith("input/")) path.remove(0,6);
    return parameters.match(path).hasMatch();
}

QString draftPath(const QString &dir,bool &fixed) {
    const auto info=QJsonDocument::fromJson(readFile(dir+"/project.json")).object();
    const auto key=info.value("draft").toString();
    ensure(info.value("format")=="TS2DInver/1" && revision.match(key).hasMatch(),"项目格式或版本错误");
    fixed=info.value("fixed").toBool();
    const auto path=dir+"/draft/"+key;
    ensure(QFile::exists(path+"/2D_model.txt") || QFile::exists(path+"/2D_model.poly"),"缺少项目参数");
    return path;
}

void writeDraft(const QString &dir,const Model &model) {
    if(QFile::exists(dir+"/project.json")) {
        bool fixed=false;
        const auto prior=Model::open(draftPath(dir,fixed));
        if(fixed==model.fixed && prior.method==model.method && prior.input()==model.input() &&
           prior.hz==model.hz && prior.preserve==model.preserve && prior.mesh==model.mesh &&
           (!model.preserve || prior.legacy->files==model.legacy->files)) return;
    }
    const auto key=QUuid::createUuid().toString(QUuid::Id128);
    model.write(dir+"/draft/"+key,true);
    QJsonObject info{{"format","TS2DInver/1"},{"draft",key},{"fixed",model.fixed}};
    const auto bytes=QJsonDocument(info).toJson();
    QSaveFile file(dir+"/project.json");
    ensure(file.open(QFile::WriteOnly) && file.write(bytes)==bytes.size() && file.commit(),"无法保存项目清单");
}

template<class Visitor>
void visit(const QString &source,QString prefix,bool meshes,bool results,Visitor visitFile) {
    QDirIterator it(source,QDir::Files|QDir::NoSymLinks,QDirIterator::Subdirectories);
    while(it.hasNext()) {
        QString from=it.next();
        auto name=prefix+QDir(source).relativeFilePath(from);
        if(allowed(name,meshes,results)) visitFile(from,name);
    }
}

QString stagingPath(const QString &dest) {
    ensure(!QFileInfo::exists(dest),"目标已存在，请选择新名称");
    return QFileInfo(dest).absolutePath()+"/ts2d-XXXXXX";
}
void publish(QTemporaryDir &stage,const QString &dest) {
    ensure(QDir().rename(stage.path(),dest),"无法创建项目目录，请检查名称和权限");
    stage.setAutoRemove(false);
}
QString meshDir(const QString &run) {
    const auto dir=run+"/case";
    return QFile::exists(dir+"/forward.node")?dir:dir+"/input";
}
constexpr qint64 maxFile=64LL*1024*1024,maxTotal=2LL*1024*1024*1024;
void checkSize(qint64 size,qint64 &total,int &count) {
    ensure(size>=0 && size<=maxFile && (total+=size)<=maxTotal && ++count<=20000,
           "项目包过大，单文件限 64 MiB，合计限 2 GiB，最多 20000 个文件");
}
}

// 从清单指向的草稿版本读取模型，再枚举 runs 下的任务。打开项目时保留历史记录，恢复计算数据时另行核对状态。
Model Project::open(const QString &path) {
    bool fixed=false;
    auto model=Model::open(draftPath(path,fixed));
    model.fixed=fixed && model.preserve;
    QStringList history;
    QDir folder(path+"/runs");
    for(auto &name:folder.entryList(QDir::Dirs|QDir::NoDotAndDotDot|QDir::NoSymLinks,QDir::Name)) {
        auto run=folder.filePath(name);
        if(id.match(name).hasMatch() && QFile::exists(run+"/task.txt")) history<<run;
    }
    dir=path;
    runs=history;
    external.reset();
    return model;
}

void Project::save(const QString &path,const Model &draft) {
    ensure(!path.isEmpty(),"请选择项目目录");
    if(path==dir) {
        writeDraft(path,draft);
        return;
    }
    QTemporaryDir stage(stagingPath(path));
    ensure(stage.isValid(),"无法创建项目临时目录");
    writeDraft(stage.path(),draft);
    for(auto &run:runs) {
        visit(run,"runs/"+QDir(run).dirName()+"/",true,true,[&](QString from,QString name) {
            const auto to=stage.filePath(name);
            ensure(QDir().mkpath(QFileInfo(to).absolutePath()) && QFile::copy(from,to),"保存任务失败 "+name);
        });
    }
    if(external) {
        const auto job=stage.filePath("runs/"+QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-")+
                                    QUuid::createUuid().toString(QUuid::Id128).left(8));
        external->model.write(job+"/input");
        ensure(QDir().mkpath(job+"/case/output"),"无法归档历史正演");
        for(QString file:{"frequency.txt","output/forward.csv","output/observed_data.txt"}) {
            if(file=="output/observed_data.txt" && !QFile::exists(external->dir+"/"+file)) continue;
            ensure(QFile::copy(external->dir+"/"+file,job+"/case/"+file),"无法保存历史正演 "+file);
        }
        readResponses(job+"/case/output/forward.csv",external->model);
        saveFile(job+"/task.txt","2 complete\n");
    }
    publish(stage,path);
    open(path);
}

void Project::pack(const QString &zip,bool meshes,bool results) const {
    QTemporaryDir stage(stagingPath(zip));
    ensure(stage.isValid() && !dir.isEmpty(),"请先保存项目");
    QString file=stage.filePath("project.zip");
    QZipWriter writer(file);
    qint64 total=0;
    int count=0;
    auto add=[&](QString from,QString name) {
        checkSize(QFileInfo(from).size(),total,count);
        writer.addFile(name,readFile(from));
        ensure(writer.status()==QZipWriter::NoError,"无法打包 "+name);
    };
    bool fixed=false;
    auto active=draftPath(dir,fixed);
    add(dir+"/project.json","project.json");
    visit(active,"draft/"+QDir(active).dirName()+"/",true,true,add);
    if(meshes || results) for(auto &run:runs)
        visit(run,"runs/"+QDir(run).dirName()+"/",meshes,results,add);
    writer.close();
    ensure(writer.status()==QZipWriter::NoError && QFile::rename(file,zip),"无法保存项目包");
}

void Project::unpack(const QString &zip,const QString &destination) {
    QTemporaryDir stage(stagingPath(destination));
    ensure(stage.isValid(),"不能创建临时目录");
    QZipReader reader(zip);
    const auto files=reader.fileInfoList();
    ensure(reader.isReadable() && !files.isEmpty(),"无法读取项目包");
    qint64 total=0;
    int count=0;
    QSet<QString> names;
    for(const auto &entry:files) {
        auto name=entry.filePath;
        ensure(entry.isFile && !entry.isSymLink && allowed(name) && !names.contains(name.toLower()),
               "项目包包含未知或重复文件 "+name);
        names.insert(name.toLower());
        checkSize(entry.size,total,count);
        const auto data=reader.fileData(name);
        ensure(data.size()==entry.size && reader.status()==QZipReader::NoError,"损坏的文件 "+name);
        auto path=stage.filePath(name);
        ensure(QDir().mkpath(QFileInfo(path).absolutePath()),"无法创建目录");
        saveFile(path,data);
    }
    Project check;
    const auto draft=check.open(stage.path());
    for(const auto &run:check.runs) {
        auto record=readFile(run+"/task.txt").trimmed();
        static const QRegularExpression task("^[0-3] (complete|failed|stopped|running)$");
        ensure(task.match(QString::fromLatin1(record)).hasMatch(),"无效的任务记录");
        if(!record.endsWith(" complete")) continue;
        Model::open(run+"/input");
        restore(run,draft,true);
        restore(run,draft,false);
    }
    publish(stage,destination);
}

QString Project::taskName(const QString &root) {
    auto fields=readFile(root+"/task.txt").trimmed().split(' ');
    QStringList actions={"生成","剖分","正演","反演"};
    auto state=fields.value(1);
    return QDir(root).dirName()+"   "+actions.value(fields.value(0).toInt())+" · "+
        (state=="complete"?"完成":state=="stopped"?"已停止":state=="failed"?"失败":"未完成");
}

// 仅恢复正常完成的网格或正演快照。已停止的反演由任务记录直接打开其完整轮次，不能作为计算缓存。
std::shared_ptr<Run> Project::restore(const QString &root,const Model &draft,bool mesh) {
    auto state=readFile(root+"/task.txt").trimmed();
    if(!state.endsWith(" complete")) return {};
    auto dir=root+"/case";
    auto source=meshDir(root);
    if(mesh ? !QFile::exists(source+"/forward.node") :
       (state!="2 complete" || !QFile::exists(dir+"/output/forward.csv"))) return {};
    auto result=std::make_shared<Run>();
    result->dir=dir;
    result->archived=true;
    auto &model=result->model;
    model=Model::open(root+"/input");
    if(model.preserve && draft.preserve && model.legacy->files==draft.legacy->files)
        model.legacy=draft.legacy;
    if(mesh) {
        result->coarse=Mesh::read(source+"/inversion");
        result->fine=Mesh::read(source+"/forward");
    } else {
        ensure(frequencies(dir+"/frequency.txt")==model.hz,"结果频率与快照不一致");
        result->responses=readResponses(dir+"/output/forward.csv",model);
    }
    return result;
}
