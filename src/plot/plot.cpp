#include "data.h"
#include "viewer.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace plot {
namespace {
// Store cell order exactly as output_resistivity wrote it. Only the displayed
// colour saturates at the limits of flipud(jet(256)), CLim [1 3].
std::string jet(int i) {
    double x=(256-i)/64.0;
    std::ostringstream hex;
    hex<<'#'<<std::hex<<std::setfill('0');
    for (int j : {3,2,1})
        hex<<std::setw(2)<<int(std::round(255*std::clamp(1.5-std::abs(x-j),0.,1.)));
    return hex.str();
}

std::string quote(const std::string& value) {
    std::ostringstream out;
    out << '"';
    for (unsigned char c : value) {
        if (c=='"' || c=='\\') out << '\\' << c;
        else if (c<' ' || c=='<') out << "\\u00" << std::hex << std::setfill('0') << std::setw(2) << int(c);
        else out << c;
    }
    out << '"';
    return out.str();
}

double tick_spacing(double span, double target) {
    const double decade=std::pow(10.,std::floor(std::log10(span/target)));
    for (int n : {1,2,5,10}) if (n*decade>=span/target) return n*decade;
    return span;
}

struct Layout {
    std::string geometry, annotations;
    double xmin, ymax, scale;
    int width, height;
};
constexpr int left=142,top=70;

Layout layout(const Run& run,const Mesh& mesh) {
    auto lo=mesh.front()[0],hi=lo;
    for (const auto& cell : mesh) for (auto p : cell) {
        lo.x=std::min(lo.x,p.x); lo.y=std::min(lo.y,p.y);
        hi.x=std::max(hi.x,p.x); hi.y=std::max(hi.y,p.y);
    }
    const double dx=hi.x-lo.x, dy=hi.y-lo.y;
    if (!(dx>0 && dy>0 && std::isfinite(dx+dy))) throw std::runtime_error("Invalid plot bounds");
    const double scale=std::min(950./dx,720./dy);
    const double w=scale*dx, h=scale*dy, right=left+w, bottom=top+h;
    const double bar=right+41,barH=std::max(180.,h);
    int W=int(std::ceil(bar+90)), H=int(std::ceil(top+barH+94));
    auto X=[&](double x){return left+(x-lo.x)*scale;};
    auto Y=[&](double y){return top+(hi.y-y)*scale;};
    std::ostringstream s,paper;
    s<<std::fixed<<std::setprecision(5);
    paper<<std::fixed<<std::setprecision(5);
    s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\""<<W<<"pt\" height=\""<<H
     <<"pt\" viewBox=\"0 0 "<<W<<' '<<H<<"\">"
     <<"<rect width=\"100%\" height=\"100%\" fill=\"white\"/>"
     <<"<g stroke=\"white\" stroke-linejoin=\"round\" stroke-width=\"@edge@\">";
    for (size_t i=0;i<mesh.size();++i) {
        s<<"<polygon data-cell=\""<<i<<"\" fill=\"@fill@\" points=\"";
        for (auto v : mesh[i]) s<<X(v.x)<<','<<Y(v.y)<<' ';
        s<<"\"/>\n";
    }
    s<<"</g>@paper@";
    if (!run.boundaries.empty()) {
        paper<<"<clipPath id=\"extent\"><rect x=\""<<left<<"\" y=\""<<top<<"\" width=\""<<w
             <<"\" height=\""<<h<<"\"/></clipPath><g clip-path=\"url(#extent)\" fill=\"none\" "
             <<"stroke=\"black\" stroke-width=\"1.3\" stroke-dasharray=\"4 2.5\">";
        for (const auto& line : run.boundaries) {
            paper<<"<path d=\"M";
            for (auto v : line) paper<<X(v.x)<<' '<<Y(v.y)<<' ';
            paper<<"\"/>";
        }
        paper<<"</g>";
    }
    for (auto v : run.stations) {
        if (v.x<lo.x || v.x>hi.x || v.y<lo.y || v.y>hi.y) continue;
        paper<<"<path transform=\"translate("<<X(v.x)<<' '<<Y(v.y)
             <<")\" d=\"M0,-35V-4 M-5,-14L0,-3L5,-14\" stroke=\"black\" stroke-width=\"1.5\" fill=\"none\"/>";
    }
    auto text=[&](double x,double y,const std::string& label,const char* anchor="middle") {
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" text-anchor=\""<<anchor<<"\">"<<label<<"</text>";
    };
    auto tick=[](double x) {std::ostringstream out;out<<x;return out.str();};
    s<<"<g font-family=\"Times New Roman,serif\" font-size=\"30\" fill=\"#111\">"
     <<"<path d=\"M"<<left<<' '<<top<<"V"<<bottom<<"H"<<right<<"\" fill=\"none\" stroke=\"#191919\"/>";
    double tx=tick_spacing(dx,std::max(1.,w/220)),ty=tick_spacing(dy,std::max(1.,h/210));
    for (double i=std::ceil(lo.x/tx);i<=std::floor(hi.x/tx);++i) {
        double x=i==0?0:i*tx;
        s<<"<path d=\"M"<<X(x)<<' '<<bottom<<"v-9\" stroke=\"#222\"/>";
        text(X(x),bottom+34,tick(x));
    }
    for (double i=std::ceil(lo.y/ty);i<=std::floor(hi.y/ty);++i) {
        double y=i==0?0:i*ty;
        s<<"<path d=\"M"<<left<<' '<<Y(y)<<"h9\" stroke=\"#222\"/>";
        text(left-13,Y(y)+10,tick(y),"end");
    }
    text(left+w/2,bottom+76,"x in m");
    s<<"<text text-anchor=\"middle\" transform=\"translate(42 "<<top+h/2<<") rotate(-90)\">Depth in m</text>"
     <<"<g shape-rendering=\"crispEdges\">";
    for (int i=0;i<256;++i)
        s<<"<rect x=\""<<bar<<"\" y=\""<<top+i*barH/256<<"\" width=\"15\" height=\""<<barH/256+.001
         <<"\" fill=\""<<jet(255-i)<<"\"/>";
    s<<"</g><rect x=\""<<bar<<"\" y=\""<<top<<"\" width=\"15\" height=\""<<barH
     <<"\" fill=\"none\" stroke=\"#333\" stroke-width=\"0.65\"/>";
    for (int i=0;i<=4;++i) {
        double y=top+barH*i/4;
        s<<"<path d=\"M"<<bar+15<<' '<<y<<"h-5\" stroke=\"#333\" stroke-width=\"0.7\"/>";
        text(bar+25,y+10,tick(3-i*.5),"start");
    }
    text(bar+7.5,top-26,"lg(<tspan font-style=\"italic\">ρ</tspan>)");
    s<<"</g></svg>";
    return {s.str(),paper.str(),lo.x,hi.y,scale,W,H};
}

// The standalone files and the embedded viewer share one SVG template per
// distinct mesh. No interpolation or browser-side resistivity calculation.
void render(const fs::path& file,const Layout& grid,const std::string& colours,bool paper) {
    std::ofstream out;
    out.exceptions(std::ios::failbit|std::ios::badbit);
    out.open(file,std::ios::binary);
    std::string_view svg=grid.geometry;
    size_t offset=0;
    while (true) {
        const auto pos=svg.find('@');
        out<<svg.substr(0,pos);
        if (pos==svg.npos) break;
        svg.remove_prefix(pos);
        auto end=svg.find('@',1);
        if (end==svg.npos) throw std::logic_error("Unclosed SVG placeholder");
        auto token=svg.substr(1,end-1);
        if (token=="fill") {
            if (offset+7>colours.size()) throw std::logic_error("Missing SVG cell colour");
            out.write(colours.data()+offset,7);
            offset+=7;
        } else if (token=="edge") out<<(paper?"0.45":"1");
        else if (token=="paper") {
            if (paper) out<<grid.annotations;
        } else throw std::logic_error("Invalid SVG placeholder");
        svg.remove_prefix(end+1);
    }
    if (offset!=colours.size()) throw std::logic_error("SVG cell count mismatch");
    out.close();
}
} // namespace

// 所有轮次和网格数据写入离线 HTML。独立 SVG 只导出初始模型、最后五轮和最小 RMS 轮，重叠轮次只写一次。
size_t write_plots(const Run& run,const fs::path& out) {
    if (fs::exists(out/"index.html")) {
        std::ifstream old(out/"index.html");
        std::string line;
        if (!std::getline(old,line) || line.find("TS2DInver preview")==std::string::npos)
            throw std::runtime_error("An unrelated index.html already exists. Choose a separate output directory.");
    }
    fs::create_directories(out/"svg");
    std::array<std::string,256> palette;
    for (int i=0;i<256;++i) palette[i]=jet(i);
    std::vector<Layout> layouts;
    std::ostringstream json;
    json<<std::setprecision(17)<<"{\"name\":"<<quote(run.name)<<",\"mode\":"<<quote(run.mode)
        <<",\"initial\":"<<quote(run.initial)<<",\"stations\":"<<run.stations.size()
        <<",\"boundary\":"<<(run.boundaries.empty()?"false":"true")<<",\"meshes\":[";
    for (const auto& mesh : run.meshes) {
        if (!layouts.empty()) json<<',';
        layouts.push_back(layout(run,mesh));
        const auto& g=layouts.back();
        json<<"{\"svg\":"<<quote(g.geometry)<<",\"overlay\":"<<quote(g.annotations)
            <<",\"width\":"<<g.width<<",\"height\":"<<g.height<<",\"xmin\":"<<g.xmin
            <<",\"ymax\":"<<g.ymax<<",\"scale\":"<<g.scale<<",\"left\":"<<left<<",\"top\":"<<top<<"}";
    }
    // read_run supplies completed iterations in order, with an optional
    // initial model first. Match the viewer's first minimum on RMS ties.
    const auto& frames=run.frames;
    const auto first=frames.begin()+(frames.front().step==0 ? 1 : 0);
    const auto best=std::min_element(first,frames.end(),
        [](const Frame& a,const Frame& b){ return a.rms<b.rms; });
    constexpr size_t tailCount=5;
    size_t written=0;
    json<<"],\"frames\":[";
    for (size_t index=0;index<frames.size();++index) {
        const auto& frame=frames[index];
        const auto& grid=layouts.at(frame.mesh);
        std::string colours;
        colours.reserve(frame.rho.size()*7);
        if (index) json<<',';
        json<<"{\"step\":"<<frame.step<<",\"mesh\":"<<frame.mesh<<",\"rms\":"<<frame.rms<<",\"rho\":[";
        for (size_t i=0;i<frame.rho.size();++i) {
            if (i) json<<',';
            json<<frame.rho[i];
            int bin=int(std::floor(128*(std::log10(frame.rho[i])-1)));
            colours+=palette[std::clamp(bin,0,255)];
        }
        json<<"],\"colours\":\""<<colours<<"\"}";
        // All frames above remain available for offline viewing and downloads.
        if (frame.step!=0 && frame.step!=best->step && frames.size()-index>tailCount) continue;
        auto suffix=(frame.step?std::to_string(frame.step):"initial")+".svg";
        render(out/"svg"/("matlab-"+suffix),grid,colours,false);
        render(out/"svg"/("paper-"+suffix),grid,colours,true);
        written+=2;
    }
    json<<"]}";
    auto pos=viewer.find("/*PLOT_DATA*/");
    if (pos==viewer.npos) throw std::logic_error("Missing data slot");
    std::ofstream html;
    html.exceptions(std::ios::failbit|std::ios::badbit);
    html.open(out/"index.html",std::ios::binary);
    html<<viewer.substr(0,pos)<<json.str()<<viewer.substr(pos+std::string_view("/*PLOT_DATA*/").size());
    html.close();
    return written;
}
} // namespace plot

int wmain(int argc,wchar_t** argv) try {
    namespace fs=std::filesystem;
    int through=0;
    if (argc==4 && std::wstring_view(argv[1])==L"--through") {
        const std::wstring value=argv[2];
        size_t end=0;
        through=std::stoi(value,&end);
        if (end!=value.size() || through<1) throw std::runtime_error("Invalid iteration limit");
        argv+=2;
        argc-=2;
    }
    if (argc>3) throw std::runtime_error("Usage: plot.exe [run-directory [output-directory]] or plot.exe --through N run-directory");
    const auto dir=argc>1?fs::absolute(argv[1]):fs::current_path();
    const auto out=argc>2?fs::absolute(argv[2]):dir/"plots";
    const auto run=plot::read_run(dir,through);
    for (const auto& issue : run.warnings) std::cerr<<"plot: optional input: "<<issue<<'\n';
    const auto written=plot::write_plots(run,out);
    std::cout<<"Created "<<written<<" SVGs and "<<(out/"index.html").u8string()<<'\n';
    return 0;
} catch (const std::exception& e) {
    std::cerr<<"plot: "<<e.what()<<'\n';
    return 1;
}
