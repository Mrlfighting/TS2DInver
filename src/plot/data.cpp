#include "data.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

namespace plot {
namespace {
// Read only complete records. Comments occur in Triangle data and in settings.
class Rows {
    fs::path file;
    std::ifstream in;
    int line = 0;
public:
    explicit Rows(const fs::path& p) : file(p), in(p) {
        if (!in) throw std::runtime_error("Cannot read " + p.u8string());
    }
    bool next(std::string& s) {
        while (std::getline(in,s)) {
            ++line;
            if (line == 1 && s.compare(0,3,"\xEF\xBB\xBF")==0) s.erase(0,3);
            s = s.substr(0,s.find('#'));
            if (s.find_first_not_of(" \t\r") == std::string::npos) continue;
            std::replace(s.begin(),s.end(),',',' ');
            return true;
        }
        if (in.bad()) fail();
        return false;
    }
    [[noreturn]] void fail() const {
        throw std::runtime_error("Invalid record " + file.u8string() + " at line " + std::to_string(line));
    }
    template<class... T> void get(T&... values) {
        std::string s;
        if (!next(s)) fail();
        std::istringstream row(s);
        if (!(row >> ... >> values)) fail();
    }
};

template<size_t N>
std::vector<std::array<double,N>> table(const fs::path& file) {
    Rows rows(file);
    std::string s;
    std::vector<std::array<double,N>> result;
    while (rows.next(s)) {
        std::istringstream row(s);
        std::array<double,N> a;
        for (double& v : a) if (!(row >> v) || !std::isfinite(v)) rows.fail();
        if (!(row >> std::ws).eof()) rows.fail();
        result.push_back(a);
    }
    if (result.empty()) rows.fail();
    return result;
}

std::vector<double> values(const fs::path& file, size_t count) {
    auto data = table<1>(file);
    if (data.size()!=count) throw std::runtime_error("Cell count mismatch in " + file.u8string());
    std::vector<double> result;
    for (auto v : data) {
        if (v[0]<=0) throw std::runtime_error("Non-positive resistivity in " + file.u8string());
        result.push_back(v[0]);
    }
    return result;
}

size_t read_mesh(Run& run, const fs::path& dir) {
    auto x=table<3>(dir/"x_INV_model.dat"), y=table<3>(dir/"y_INV_model.dat");
    if (x.size()!=y.size()) throw std::runtime_error("X/Y count mismatch in " + dir.u8string());
    Mesh mesh(x.size());
    for (size_t i=0;i<x.size();++i)
        for (int j=0;j<3;++j) mesh[i][j]={x[i][j],y[i][j]};
    // Never assume that a later output mask has the same cells as the first.
    for (size_t k=0;k<run.meshes.size();++k) {
        const auto& ref=run.meshes[k];
        if (ref.size()!=mesh.size()) continue;
        bool same=true;
        for (size_t i=0;i<mesh.size() && same;++i)
            for (int j=0;j<3;++j)
                if (mesh[i][j].x!=ref[i][j].x || mesh[i][j].y!=ref[i][j].y) same=false;
        if (same) return k;
    }
    run.meshes.push_back(std::move(mesh));
    return run.meshes.size()-1;
}

using Nodes = std::map<int,Point>;
Nodes nodes(const fs::path& file, std::vector<Point>* stations=nullptr) {
    Rows rows(file);
    int n,dim,attributes,markers;
    rows.get(n,dim,attributes,markers);
    if (n<1 || dim!=2 || attributes<0 || (stations && markers!=1)) rows.fail();
    Nodes result;
    for (int i=0;i<n;++i) {
        std::string s;
        if (!rows.next(s)) rows.fail();
        std::istringstream row(s);
        int id,marker;
        Point p;
        if (!(row>>id>>p.x>>p.y) || !std::isfinite(p.x) || !std::isfinite(p.y)) rows.fail();
        if (!stations) {
            if (!result.emplace(id,p).second) rows.fail();
            continue;
        }
        double ignored;
        for (int a=0;a<attributes;++a) if (!(row>>ignored)) rows.fail();
        if (!(row>>marker)) rows.fail();
        if (marker==99) stations->push_back(p);
    }
    return result;
}

// Only synthetic cases have a known true model. Trace edges shared by
// two non-air elements with distinct input resistivities, joining adjacent
// segments so the dashed line does not restart at each small triangle.
std::vector<std::vector<Point>> outlines(const fs::path& input) {
    Rows props(input/"model_attribute.poly");
    int regions,attrs;
    props.get(regions,attrs);
    std::map<int,double> rho;
    for (int i=0;i<regions;++i) {
        int id; double r;
        props.get(id,r);
        if (!std::isfinite(r) || r<=0) props.fail();
        rho[id]=r;
    }
    auto xy=nodes(input/"inversion.node");
    Rows cells(input/"inversion.ele");
    int count,nodesPerCell;
    cells.get(count,nodesPerCell,attrs);
    if (nodesPerCell!=3 || attrs<1) cells.fail();
    std::map<std::pair<int,int>,double> seen;
    std::map<int,std::set<int>> links;
    for (int i=0;i<count;++i) {
        int id,v[3],region;
        cells.get(id,v[0],v[1],v[2],region);
        if (!rho.count(region)) cells.fail();
        double r=rho.at(region);
        if (r>=1e10) continue;
        for (int j=0;j<3;++j) {
            int a=v[j],b=v[(j+1)%3];
            if (!xy.count(a) || !xy.count(b) || a==b) cells.fail();
            auto [it,first]=seen.emplace(std::minmax(a,b),r);
            if (!first && it->second!=r) {
                links[a].insert(b);
                links[b].insert(a);
            }
        }
    }
    std::vector<std::vector<Point>> lines;
    for (auto& [start,edges] : links) {
        while (!edges.empty()) {
            int a=start;
            std::vector<Point> line{xy.at(a)};
            while (!links[a].empty()) {
                int b=*links[a].begin();
                links[a].erase(b);
                links[b].erase(a);
                line.push_back(xy.at(b));
                a=b;
            }
            lines.push_back(std::move(line));
        }
    }
    return lines;
}

void load_initial(Run& run, const fs::path& input, const fs::path& logs) {
    if (run.frames.front().step!=1) return;
    auto mesh=run.frames.front().mesh;
    size_t n=run.meshes[mesh].size();
    std::vector<double> rho;
    if (fs::exists(input/"initial_model.dat")) {
        rho=values(input/"initial_model.dat",n);
        run.initial="Bostick";
    } else if (fs::exists(logs/"time.txt")) {
        Rows rows(logs/"time.txt");
        std::string s;
        while (rows.next(s)) {
            auto pos=s.find("initial model resistivity");
            if (pos==std::string::npos) continue;
            std::istringstream row(s.substr(pos+std::string("initial model resistivity").size()));
            double r;
            if (!(row>>r) || !std::isfinite(r) || r<=0) rows.fail();
            rho.assign(n,r);
            run.initial="均匀";
            break;
        }
    }
    if (!rho.empty()) run.frames.insert(run.frames.begin(), Frame{0,0,mesh,std::move(rho)});
}
} // namespace

// 按 RMS 记录定位各轮绘图数据。正常结束后日志位于 output，提前停止时通常还留在运行根目录。
// through 为 Qt 核实的最后完整轮号，零表示读取全部记录。初始模型另行插入第 0 帧。
Run read_run(const fs::path& dir,int through) {
    Run run;
    auto logs=fs::exists(dir/"output"/"RMS.txt") ? dir/"output" : dir;
    auto input=dir/"input";
    Rows rows(logs/"RMS.txt");
    std::string s;
    bool header=false;
    while (rows.next(s)) {
        if (!header) {
            header=s.find("Iterations")!=std::string::npos && s.find("RMS")!=std::string::npos;
            continue;
        }
        std::istringstream row(s);
        int step; double rms;
        if (!(row>>step>>rms) || step<=0 || !std::isfinite(rms) || rms<0 ||
            (!run.frames.empty() && run.frames.back().step>=step)) rows.fail();
        const auto folder=dir/std::to_string(step);
        auto mesh=read_mesh(run,folder);
        run.frames.push_back({step,rms,mesh,values(folder/"color_INV_res.dat",run.meshes[mesh].size())});
        // A stopped run can end in the middle of the next RMS line.
        if (through && step==through) break;
    }
    if (run.frames.empty()) throw std::runtime_error("No completed iterations in RMS.txt");
    if (through && run.frames.back().step!=through) throw std::runtime_error("Incomplete RMS history");
    run.name=dir.filename().u8string();
    if (fs::is_directory(input)) {
        for (const auto& e : fs::directory_iterator(input)) {
            auto f=e.path().filename();
            if (f.extension()==".poly" && f!="model_attribute.poly" && f!="model_refinement.poly") {
                run.name=f.stem().u8string();
                break;
            }
        }
    }
    // Optional annotations may be missing in partially retained archives.
    try { load_initial(run,input,logs); }
    catch (const std::exception& e) { run.warnings.push_back(e.what()); }
    try {
        std::vector<Point> stations;
        nodes(input/"forward.node",&stations);
        run.stations=std::move(stations);
    } catch (const std::exception& e) { run.warnings.push_back(e.what()); }
    try {
        Rows settings(input/"inversion_settings.txt");
        std::string method,mode;
        int phase,observed;
        settings.get(method); settings.get(mode); settings.get(phase); settings.get(observed);
        run.mode=method+" · "+mode;
        if (observed==0) run.boundaries=outlines(input);
    } catch (const std::exception& e) { run.warnings.push_back(e.what()); }
    return run;
}
} // namespace plot
