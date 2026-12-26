// 2D_model_generation.f90 (Yuan, 2026). Default REAL is binary32, not
// the double precision used by iag. Keep integer anomaly vertices and
// per-vertex integer division when computing polygon region seeds.
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
namespace {
using std::string;
using std::vector;
static_assert(sizeof(float) == 4);
constexpr float pi = 3.14159265358979323846f;
constexpr int circleNodes = 40;

void require(bool ok, const string& message) {
    if (!ok) throw std::runtime_error(message);
}

// Keep record boundaries for point and layer tables. Frequency and shape
// lists, like the original list-directed reads, may span several records.
class Records {
    std::ifstream in;
    string file;
    int line = 0;
    std::istringstream row;

    bool next() {
        for (string s; std::getline(in, s); ) {
            ++line;
            if (line == 1 && s.compare(0, 3, "\xef\xbb\xbf") == 0) s.erase(0, 3);
            s = s.substr(0, s.find_first_of("#!"));
            std::replace(s.begin(), s.end(), ',', ' ');
            if (s.find_first_not_of(" \r\t") == string::npos) continue;
            row.clear();
            row.str(s);
            return true;
        }
        return false;
    }
public:
    explicit Records(const fs::path& path) : in(path), file(path.filename().u8string()) {
        require(in.is_open(), "Cannot open " + path.u8string());
    }
    string where() const { return file + ":" + std::to_string(line) + ": "; }
    void begin() { if (!next()) throw std::runtime_error(where() + "unexpected end of file"); }
    void end() {
        row >> std::ws;
        require(row.eof(), where() + "unexpected extra fields (check count or add # before comments)");
    }
    void finish() {
        if (next()) throw std::runtime_error(where() + "unexpected record");
    }
    string optionalLine(const string& fallback) {
        return next() ? row.str() : fallback;
    }
    string token() {
        string t;
        if (!(row >> t)) throw std::runtime_error(where() + "missing field");
        return t;
    }
    template<class T> T number() {
        auto t = token();
        for (char& c : t) if (c == 'D' || c == 'd') c = 'E';
        std::istringstream s(t);
        T value{};
        require(bool(s >> value) && s.eof() && std::isfinite(value), where() + "invalid number " + t);
        return value;
    }
    template<class... T> void read(T&... values) {
        begin();
        ((values = number<T>()), ...);
        end();
    }
    template<class T> vector<T> list(int n) {
        vector<T> v;
        while (int(v.size()) < n) {
            begin();
            while (row >> std::ws && !row.eof()) v.push_back(number<T>());
            require(int(v.size()) <= n, where() + "more values than declared");
        }
        return v;
    }
    int count(int minimum) {
        int n;
        read(n);
        require(n >= minimum, where() + "invalid count");
        return n;
    }
    bool lineSpec() {
        row >> std::ws;
        return row.peek() == 'L';
    }
};

struct Point { float x, z; int mark = 0; };
struct Layer { float rho, thickness; };
struct Body { float rho; Point seed{}; vector<Point> vertices; };
struct Region { float x, z, area, rho; double forwardArea = 0, customArea = 0; };
struct Edge { int from, to, mark; };
struct Model {
    vector<double> frequencies; // original precision for frequency.txt
    int displacement;
    vector<Point> surface, stations;
    vector<Layer> layers;
    vector<Body> bodies;
};

Point vertex(float x, float z) {
    require(std::abs(x) < 2147483648.f && std::abs(z) < 2147483648.f,
            "Anomaly coordinates exceed INTEGER range");
    return {float(int(x)), float(int(z))};
}

Body readBody(Records& in, int type) {
    Body body;
    float id;
    in.read(id, body.rho);
    require(body.rho > 0, in.where() + "anomaly resistivity must be positive");
    if (type == 1 || type == 2) {
        float a, b, theta = 0;
        auto& p = body.seed;
        if (type == 1) {
            // Some archived inputs label this a circle but append two
            // ellipse parameters. Fortran reads only the first three.
            in.begin();
            p.x = in.number<float>();
            p.z = in.number<float>();
            a = b = in.number<float>();
        } else {
            in.read(p.x, p.z, a, b, theta);
        }
        require(a > 0 && b > 0, in.where() + "invalid radius or semi-axis");
        const float rad = theta * pi / 180.f;
        const float step = -2.f * pi / circleNodes;
        for (int j = 0; j < circleNodes; ++j) {
            float angle = j * step;
            float xp = a * std::cos(angle), zp = b * std::sin(angle);
            body.vertices.push_back(vertex(p.x + xp * std::cos(rad) - zp * std::sin(rad),
                                           p.z + xp * std::sin(rad) + zp * std::cos(rad)));
        }
    } else {
        require(type >= 3, in.where() + "expected 1, 2 or polygon vertex count >= 3");
        for (int j = 0; j < type; ++j) {
            int x, z;
            in.read(id, x, z);
            body.vertices.push_back({float(x), float(z)});
            body.seed.x += x / type;
            body.seed.z += z / type;
        }
    }
    return body;
}

Model load(const fs::path& dir) {
    Model m;
    Records f(dir / "f.poly");
    m.frequencies = f.list<double>(f.count(1));
    for (double hz : m.frequencies)
        require(float(hz) > 0 && std::isfinite(float(hz)), "f.poly: expected positive frequencies");
    float flag;
    f.read(flag);
    require(flag == 0 || flag == 1, f.where() + "expected displacement switch 0/1");
    m.displacement = int(flag);
    f.finish();

    Records in(dir / "2D_model.txt");
    float id;
    for (int n = in.count(0); n > 0; --n) {
        Point p;
        in.read(id, p.x, p.z);
        m.surface.push_back(p);
    }
    in.begin();
    if (in.lineSpec()) {
        require(in.token() == "LINE", in.where() + "expected LINE count start_x dx z");
        int n = in.number<int>();
        float x = in.number<float>(), dx = in.number<float>(), z = in.number<float>();
        in.end();
        require(n >= 1 && dx > 0, in.where() + "invalid LINE count or spacing");
        for (int j = 0; j < n; ++j) m.stations.push_back({x + j * dx, z, 99});
    } else {
        int n = in.number<int>();
        in.end();
        require(n > 0, in.where() + "no stations");
        for (int j = 0; j < n; ++j) {
            Point p;
            in.read(id, p.x, p.z);
            p.mark = 99;
            m.stations.push_back(p);
        }
    }
    m.surface.insert(m.surface.end(), m.stations.begin(), m.stations.end());
    std::stable_sort(m.surface.begin(), m.surface.end(), [](Point a, Point b) {
        return a.x != b.x ? a.x < b.x : a.mark > b.mark;
    });
    for (size_t i = 1; i < m.surface.size(); ++i)
        require(m.surface[i].x != m.surface[i-1].x || m.surface[i].mark != m.surface[i-1].mark,
                "2D_model.txt: duplicate station or terrain x");
    m.surface.erase(std::unique(m.surface.begin(), m.surface.end(),
                    [](Point a, Point b) { return a.x == b.x; }), m.surface.end());
    require(m.surface.size() >= 2, "Need a non-zero surface span");
    float previous = -std::numeric_limits<float>::infinity();
    for (auto p : m.surface) if (p.mark == 99) {
        require(p.x - previous >= 0.0001f, "Stations too close for preprocess_for_surface");
        previous = p.x;
    }

    int nl = in.count(1);
    for (int i = 0; i < nl; ++i) {
        Layer l{};
        if (nl == 1) in.read(l.rho);
        else in.read(id, l.rho, l.thickness);
        require(l.rho > 0 && (i+1 == nl ? l.thickness == 0 : l.thickness > 0),
                in.where() + "invalid layer resistivity/thickness (last thickness must be 0)");
        m.layers.push_back(l);
    }
    for (int type : in.list<int>(in.count(0))) m.bodies.push_back(readBody(in, type));
    in.finish();
    return m;
}

struct Geometry {
    vector<Point> nodes;
    vector<Edge> edges;
    vector<Region> regions;
    size_t surfaceEnd;
    float spacing = 0;
    bool grade = false;
};

struct CoreBounds { float left, right, depth; };
struct DomainBounds { float left, right, depth, air; };
struct MeshOverrides {
    int grade = -1;
    vector<std::pair<double,double>> areas;
    std::optional<CoreBounds> core;
    std::optional<DomainBounds> domain;
    std::optional<float> stencil;
};

// 面积表后允许独立指定内框、外框和辅助节点间距。省略的设置仍按原流程计算。
MeshOverrides readOverrides(const fs::path& input, const Model& m) {
    MeshOverrides result;
    auto file=input/"ts2d-mesh.txt";
    if (!fs::exists(file)) return result;
    Records in(file);
    int count;
    in.read(result.grade,count);
    require(result.grade>=-1 && result.grade<=1 &&
            (count==0 || size_t(count)==3*m.layers.size()+m.bodies.size()),
            "ts2d-mesh.txt: invalid grading flag or region count");
    for (int i=0;i<count;++i) {
        int id;
        double inv,fwd;
        in.read(id,inv,fwd);
        require(id==i+1 && inv>0 && fwd>0,
                in.where()+"expected consecutive region ID and two positive areas");
        result.areas.emplace_back(inv,fwd);
    }
    while (!in.optionalLine("").empty()) {
        auto key=in.token();
        if (key=="CORE" && !result.core)
            result.core=CoreBounds{in.number<float>(),in.number<float>(),in.number<float>()};
        else if (key=="DOMAIN" && !result.domain)
            result.domain=DomainBounds{in.number<float>(),in.number<float>(),in.number<float>(),in.number<float>()};
        else if (key=="STENCIL" && !result.stencil)
            result.stencil=in.number<float>();
        else throw std::runtime_error(in.where()+"unknown or repeated mesh setting: "+key);
        in.end();
    }
    in.finish();
    return result;
}

Geometry generate(const Model& m, bool adaptive, const MeshOverrides& overrides) {
    const auto& core=overrides.core;
    const auto& domain=overrides.domain;
    require(adaptive || (!core && !domain && !overrides.stencil),
            "CORE, DOMAIN and STENCIL require adaptive MT geometry");
    // Retain the original skin depth as a lower bound on domain size.
    float rho = m.layers.front().rho;
    for (auto l : m.layers) rho = std::min(rho, l.rho);
    float hz = float(*std::min_element(m.frequencies.begin(), m.frequencies.end()));
    float skin = 503.f * std::sqrt(rho / hz);
    float extent = 10 * skin;
    float outerLeft=-extent,outerRight=extent,bottomDepth=extent;
    float pad = std::abs(m.surface.front().x - m.surface.back().x) / 4;
    float left = m.surface.front().x - pad, right = m.surface.back().x + pad;
    float space = m.displacement ? 2.f : 10.f;
    float coreDepth = 2*skin, ceiling = 5*skin, airZ = 2*skin, coreZ = -1.8f*skin;
    float outerZ = -8*skin, seedX = 0, scale = skin;
    if (adaptive) {
        // The longest period sets the background domain. The shortest period
        // and most conductive material control the station stencil.
        float minRho = rho, depth = 0, peak = 0, trough = 0;
        for (size_t i = 1; i < m.layers.size(); ++i) depth += m.layers[i-1].thickness;
        for (auto p : m.surface) {
            peak = std::max(peak, p.z);
            trough = std::min(trough, p.z);
        }
        for (const auto& body : m.bodies) {
            minRho = std::min(minRho,body.rho);
            for (auto p : body.vertices) {
                left = std::min(left,p.x-pad);
                right = std::max(right,p.x+pad);
                depth = std::max(depth,-p.z);
            }
        }
        double high = *std::max_element(m.frequencies.begin(),m.frequencies.end());
        // Resolve the shortest skin depth without moving the three auxiliary
        // samples into a different layer. Keep the original 10 m upper bound.
        space = std::min(space,float(503.0*std::sqrt(minRho/high)/64));
        if (overrides.stencil)
            require(*overrides.stencil>0 && std::isfinite(3*(*overrides.stencil)),
                    "STENCIL must be positive and finite");
        if (m.layers.size()>1) {
            space = std::min(space,(m.layers.front().thickness+trough)/4);
            if (overrides.stencil)
                require(m.stations.front().z-3*(*overrides.stencil)>-m.layers.front().thickness,
                        "STENCIL crosses the first layer interface");
        }
        for (const auto& body : m.bodies) {
            float xmin=body.vertices.front().x, xmax=xmin, roof=body.vertices.front().z;
            for (auto p:body.vertices) {
                xmin=std::min(xmin,p.x);
                xmax=std::max(xmax,p.x);
                roof=std::max(roof,p.z);
            }
            for (auto p:m.stations) if (xmin<=p.x && p.x<=xmax && p.z>roof) {
                space=std::min(space,(p.z-roof)/4);
                if (overrides.stencil)
                    require(p.z-3*(*overrides.stencil)>roof,
                            "STENCIL intersects the depth range of an anomaly");
            }
        }
        require(std::isfinite(space) && space>0, "Invalid station spacing or upper interface");
        const float materialDepth=depth;
        depth = std::max(depth,3*space-trough);
        coreDepth = std::max(coreDepth,depth+std::max(skin,depth/4));
        ceiling = std::max(ceiling,peak+2*skin);
        extent = std::max({extent, std::max(-left,right)+5*skin, coreDepth+5*skin});
        seedX = (left+right)/2;
        airZ = (peak+ceiling)/2;
        coreZ = -(depth+coreDepth)/2;
        outerZ = -(coreDepth+extent)/2;
        // Keep the initial mesh manageable for deep interfaces and wide lines.
        scale = std::max({skin,coreDepth/2,(right-left)/3});
        // 先保留自动尺度和未覆盖的参数。边界变化只需同步移动区域标记和分层端点。
        outerLeft=-extent;outerRight=extent;bottomDepth=extent;
        const float surface=m.stations.front().z;
        if (domain || overrides.stencil)
            for (auto p:m.surface) require(p.z==surface,"DOMAIN and STENCIL require a level surface");
        if (domain) {
            outerLeft=domain->left;outerRight=domain->right;
            bottomDepth=domain->depth-surface;
            ceiling=domain->air+surface;
            require(domain->depth>0 && domain->air>0 && ceiling>peak && std::isfinite(ceiling),
                    "DOMAIN requires positive underground depth and air height");
            airZ=(peak+ceiling)/2;
            require(airZ>peak && airZ<ceiling,"Insufficient space for the air region seed");
        }
        if (overrides.stencil) {
            space=*overrides.stencil;
            depth=std::max(materialDepth,3*space-trough);
        }
        if (core) {
            // 用户输入相对测线的正深度。生成器以 z=0 为基准，内部底边坐标为 -coreDepth。
            for (auto p:m.surface)
                require(p.z==surface,"CORE requires a level surface");
            left=core->left;
            right=core->right;
            coreDepth=core->depth-surface;
            require(left<m.surface.front().x && right>m.surface.back().x,
                    "CORE must enclose the entire survey line");
            require(core->depth>0 && coreDepth>depth,
                    "CORE bottom must lie below interfaces, anomalies and station nodes");
            for (const auto& body:m.bodies)
                for (auto p:body.vertices)
                    require(left<p.x && p.x<right,"CORE must enclose all anomalies");
            seedX=(left+right)/2;
        }
        if (core || domain || overrides.stencil) {
            require(outerLeft<left && outerRight>right && bottomDepth>coreDepth && coreDepth>depth,
                    "Outer boundary must enclose CORE, which must contain all stencil nodes");
            if (m.layers.size()>1)
                require(outerLeft+1<left && outerRight-1>right,"No space for layer region seeds");
            coreZ=-(depth+coreDepth)/2;
            outerZ=-(coreDepth+bottomDepth)/2;
            require(-bottomDepth<outerZ && outerZ<-coreDepth && -coreDepth<coreZ && coreZ<-depth,
                    "CORE bottom leaves insufficient space for region seeds");
        }
    }
    require(std::isfinite(extent) && left > outerLeft && right < outerRight,
            "Surface span plus padding exceeds the outer boundary");
    Geometry g;
    g.spacing = space;
    g.grade = adaptive;
    g.nodes = {{outerLeft,0}, {outerLeft,-bottomDepth}, {outerRight,-bottomDepth}, {outerRight,0},
               {outerRight,ceiling}, {outerLeft,ceiling}, {left,0}, {left,-coreDepth},
               {right,-coreDepth}, {right,0}};
    g.nodes.insert(g.nodes.end(), m.surface.begin(), m.surface.end());
    g.surfaceEnd = g.nodes.size();

    // Segment IDs are implicit in insertion order. In the Fortran source
    // num_node_anomaly and total are undefined/stale for layers alone.
    for (int i = 1; i <= 6; ++i) g.edges.push_back({i, i%6+1, 2});
    for (int i = 7; i <= 9; ++i) g.edges.push_back({i, i+1, 0});
    g.edges.push_back({1,7,3});
    g.edges.push_back({7,11,3});
    for (int i = 12; i <= int(g.surfaceEnd); ++i) g.edges.push_back({i-1,i,3});
    g.edges.push_back({int(g.surfaceEnd),10,3});
    g.edges.push_back({10,4,3});
    for (const auto& body : m.bodies) {
        int start = int(g.nodes.size())+1;
        int n = int(body.vertices.size());
        g.nodes.insert(g.nodes.end(), body.vertices.begin(), body.vertices.end());
        for (int j = 0; j < n; ++j) g.edges.push_back({start+j,start+(j+1)%n,0});
    }
    for (int i = 1; i <= 3; ++i)
        for (auto p : m.stations) {
            float z=p.z-i*space;
            if (adaptive)
                require(std::abs((double(p.z)-z)-i*space)<=0.001*space,
                        "Insufficient vertical precision for MT auxiliary nodes");
            g.nodes.push_back({p.x,z,999});
        }

    // 2D_model_generation.f90:371-421. The region index is also the
    // attribute for Triangle -A and the row in both property tables.
    auto area = [](float side) { return side * side * std::sqrt(3.f) / 4; };
    float outer = area(scale), inner = area(scale/10);
    float basement = m.layers.back().rho;
    g.regions = {{seedX,airZ,outer,1.e16f}, {seedX,outerZ,outer,basement},
                 {seedX,coreZ,inner,basement}};
    for (const auto& body : m.bodies) {
        float side = scale/20;
        if (adaptive) {
            auto byX = [](Point a,Point b){return a.x<b.x;};
            auto byZ = [](Point a,Point b){return a.z<b.z;};
            auto& v = body.vertices;
            auto x = std::minmax_element(v.begin(),v.end(),byX);
            auto z = std::minmax_element(v.begin(),v.end(),byZ);
            side = std::min(side,std::min(x.second->x-x.first->x,z.second->z-z.first->z)/2);
        }
        g.regions.push_back({body.seed.x,body.seed.z,area(side),body.rho});
    }
    float depth = 0;
    for (size_t i = 0; i+1 < m.layers.size(); ++i) {
        depth += m.layers[i].thickness;
        int first = int(g.nodes.size()) + 1;
        for (float x : {outerLeft,left,right,outerRight}) g.nodes.push_back({x,-depth});
        for (int j = 0; j < 3; ++j) g.edges.push_back({first+j, first+j+1, 0});
        float r = m.layers[i].rho;
        g.regions.push_back({outerLeft+1,1-depth,outer,r});
        g.regions.push_back({m.surface.front().x,1-depth,inner,r});
        g.regions.push_back({outerRight-1,1-depth,outer,r});
    }
    return g;
}

double cross(Point a, Point b, Point p) {
    return (double(b.x)-a.x)*(double(p.z)-a.z) - (double(b.z)-a.z)*(double(p.x)-a.x);
}

bool intersects(Point a, Point b, Point c, Point d) {
    if (std::max(a.x,b.x) < std::min(c.x,d.x) || std::max(c.x,d.x) < std::min(a.x,b.x) ||
        std::max(a.z,b.z) < std::min(c.z,d.z) || std::max(c.z,d.z) < std::min(a.z,b.z))
        return false;
    return cross(a,b,c)*cross(a,b,d) <= 0 && cross(c,d,a)*cross(c,d,b) <= 0;
}

bool inside(const vector<Point>& polygon, Point p) {
    bool hit = false;
    Point a = polygon.back();
    for (Point b : polygon) {
        if (intersects(a,b,p,p)) throw std::runtime_error("Region seed on anomaly boundary");
        if ((a.z > p.z) != (b.z > p.z) && (cross(a,b,p) > 0) == (b.z > a.z)) hit = !hit;
        a = b;
    }
    return hit;
}

// Reject geometry that would lose station markers or leave regions unlabelled.
// Never change the user's model to make it mesh.
void checkGeometry(const Model& m, const Geometry& g) {
    std::set<std::pair<float,float>> xy;
    for (auto p : g.nodes) {
        require(std::isfinite(p.x) && std::isfinite(p.z), "Non-finite node coordinates");
        require(xy.emplace(p.x,p.z).second, "Coincident nodes at " + std::to_string(p.x) +
                ", " + std::to_string(p.z) + " (check touching bodies, integer truncation and auxiliary points)");
    }
    float left = g.nodes[6].x, right = g.nodes[9].x;
    require(left < g.regions[2].x && right > g.regions[2].x, "Region seed outside the calculation area");
    float lowest = 0;
    for (auto p : m.surface) {
        require(p.z < g.regions[0].z && p.z > g.regions[2].z, "Surface outside region seed limits");
        lowest = std::min(lowest,p.z);
    }
    float depth = 0;
    for (size_t i = 0; i+1 < m.layers.size(); ++i) {
        depth += m.layers[i].thickness;
        require(-depth+1 < lowest && -depth > g.regions[2].z,
                "Interface conflicts with surface or region seeds at depth " + std::to_string(depth));
        lowest = -depth;
    }
    vector<Point> domain{g.nodes[6],g.nodes[7],g.nodes[8],g.nodes[9]};
    domain.insert(domain.end(),m.surface.rbegin(),m.surface.rend());
    for (size_t i = 0; i < m.bodies.size(); ++i) {
        const auto& vertices = m.bodies[i].vertices;
        for (auto p : vertices) require(inside(domain,p), "Anomaly outside the calculation area");
        for (size_t j = 0; j < g.regions.size(); ++j) {
            auto r = g.regions[j];
            require(inside(vertices,{r.x,r.z}) == (j == 3+i),
                    "Region seed misplaced: check anomaly overlap and integer centre");
        }
    }
    // Interfaces intentionally end on vertical boundary segments. Only
    // anomaly edges must be disjoint from all non-adjacent constraints.
    const size_t layerStart = g.edges.size() - 3*(m.layers.size()-1);
    for (size_t i = g.surfaceEnd+2; i < layerStart; ++i) {
        auto a = g.edges[i];
        for (size_t j = 0; j < g.edges.size(); ++j) {
            auto b = g.edges[j];
            if (i == j || a.to == b.from || a.from == b.to) continue;
            require(!intersects(g.nodes[a.from-1],g.nodes[a.to-1],g.nodes[b.from-1],g.nodes[b.to-1]),
                    "Anomaly boundary intersects another body, the surface or a layer");
        }
    }
}

std::ofstream output(const fs::path& path) {
    std::ofstream out;
    out.exceptions(std::ios::failbit | std::ios::badbit);
    out.open(path);
    out << std::setprecision(7);
    return out;
}

void writeModel(const fs::path& dir, const Geometry& g, bool legacy, bool adaptive) {
    auto poly = output(dir / "2D_model.poly");
    if (adaptive) poly << std::setprecision(std::numeric_limits<float>::max_digits10);
    poly << "# node part\n" << g.nodes.size() << " 2 0 1\n";
    for (size_t i = 0; i < g.nodes.size(); ++i) {
        auto p = g.nodes[i];
        if (i == 10) poly << "# node on surface\n";
        if (i == g.surfaceEnd) poly << "# node for anomalous body\n";
        poly << i+1 << ' ' << p.x << ' ' << p.z << ' ' << p.mark << '\n';
    }
    poly << "# segment part\n" << g.edges.size() << (legacy ? " 2 0 1\n" : " 1\n");
    for (size_t i = 0; i < g.edges.size(); ++i) {
        auto e = g.edges[i];
        poly << i+1 << ' ' << e.from << ' ' << e.to << ' ' << e.mark << '\n';
    }
    poly << "# hole part\n0\n# region part\n" << g.regions.size() << '\n';
    poly << std::setprecision(7);
    auto attr = output(dir / "model_attribute.poly");
    attr << "# this file discribe the attributes of model\n# number of region number of attributes\n"
         << g.regions.size() << " 3\n# region resistivity dielectric_permittivity permeability\n";
    for (size_t i = 0; i < g.regions.size(); ++i) {
        auto r = g.regions[i];
        poly << i+1 << ' ' << r.x << ' ' << r.z << ' ';
        if (!legacy) poly << i+1 << ' ';
        // Intel list-directed REAL writes an extra digit in E notation.
        if (r.customArea>0) poly << std::setprecision(17) << r.customArea;
        else poly << std::setprecision(r.area >= 1.e7f || r.area < 0.1f ? 8 : 7) << r.area;
        poly << std::setprecision(7) << '\n';
        attr << i+1 << ' ' << r.rho << " 1 1\n";
    }
    poly.close();
    attr.close();
}

// For a user-supplied settings file the method is independent of the
// displacement switch. Do not rewrite its selection from f.poly.
struct Settings {
    string method, mode = "TEM";
    int phase = 1, observed = 0, noise = 0;
    string initial = "0 0.5";
};

Settings readSettings(const fs::path& dir, const Model& m, bool simulation) {
    Settings s;
    s.method = m.displacement ? "RMT" : "MT";
    auto file = dir / "inversion_settings.txt";
    if (fs::exists(file)) {
        Records in(file);
        in.begin(); s.method = in.token(); in.end();
        in.begin(); s.mode = in.token(); in.end();
        in.read(s.phase);
        in.read(s.observed);
        in.read(s.noise);
        // Preserve optional initial-model fields even though iag stops
        // reading after noise in the current version.
        s.initial = in.optionalLine(s.initial);
        require((s.method == "MT" || s.method == "RMT") &&
                (s.mode == "TE" || s.mode == "TM" || s.mode == "TEM") &&
                (s.phase == 0 || s.phase == 1) && (s.observed == 0 || s.observed == 1) &&
                s.noise >= 0 && s.noise <= 2, "Invalid inversion_settings.txt");
    }
    // Keep the user's settings, but simulation alone needs no field data.
    if (s.observed && !simulation) {
        Records obs(dir / "observed_data.txt");
        size_t n = m.frequencies.size() * m.stations.size() * (s.mode == "TEM" ? 2 : 1);
        require(size_t(obs.count(1)) == n, "observed_data.txt: unexpected observation count");
        for (size_t i = 0; i < n; ++i) {
            double rho, phase;
            if (s.phase) obs.read(rho, phase);
            else obs.read(rho);
            require(rho > 0, obs.where() + "expected positive apparent resistivity");
        }
        obs.finish();
    }
    return s;
}

void writeInputs(const fs::path& dest, const Model& m,
                 const Geometry& g, const Settings& s) {
    auto f = output(dest / "frequency.txt");
    f << "# frequencies in Hz\n# number of frequencies\n" << m.frequencies.size()
      << "\n# frequencies\n" << std::setprecision(17);
    for (auto hz : m.frequencies) f << hz << ' ';
    f << "\n# displacement_current\n" << m.displacement << '\n';
    f.close();
    auto rf = output(dest / "model_refinement.poly");
    if (g.grade) rf << "# MT_STATIONS_V1 " << std::setprecision(9) << g.spacing << '\n';
    else rf << "# parameters for region part refinement\n";
    rf << g.regions.size() << '\n';
    rf << std::setprecision(g.regions.front().customArea>0 ? 17 : 15);
    for (size_t i = 0; i < g.regions.size(); ++i) rf << i+1 << ' ' << g.regions[i].forwardArea << '\n';
    rf.close();
    auto settings = output(dest / "inversion_settings.txt");
    settings << "# inversion settings\n# method: MT or RMT\n" << s.method
             << "\n# mode: TE, TM or TEM\n" << s.mode
             << "\n# resistivity only (0) or with phase (1)\n" << s.phase
             << "\n# synthetic (0) or observed (1)\n" << s.observed
             << "\n# noise: none (0), Gaussian (1), random (2)\n" << s.noise
             << "\n# initial model and weight (legacy fields)\n" << s.initial << '\n';
    settings.close();
}

void configureAreas(const fs::path& input, const Model& m, Geometry& g,const MeshOverrides& overrides) {
    // Classic lowblock uses 300/500. Adaptive MT sets tighter interior
    // caps and lets mesh.exe grade the individual parent triangles.
    // The layer triples are left exterior, calculation region, right exterior.
    size_t firstLayer = 3 + m.bodies.size();
    for (size_t i = 0; i < g.regions.size(); ++i) {
        auto& r = g.regions[i];
        bool refine = i < firstLayer ? i >= 2 : (i-firstLayer)%3 == 1;
        r.forwardArea = r.area * (refine ? (g.grade ? 0.15 : 0.6) : 1.0);
    }
    auto path = input / "model_refinement.poly";
    if (fs::exists(path)) {
        g.grade = false; // explicit per-region limits take precedence
        Records rf(path);
        require(size_t(rf.count(1)) == g.regions.size(), "model_refinement.poly: region count mismatch");
        for (size_t i = 0; i < g.regions.size(); ++i) {
            int id;
            rf.read(id, g.regions[i].forwardArea);
            require(id == int(i+1), rf.where() + "expected consecutive region IDs from 1");
        }
        rf.finish();
    }
    // Qt 可覆盖两次剖分的面积上限。测点加密只改变第二次剖分的局部约束，
    // 所以先按原算法算完各区默认面积，再处理独立开关。
    if (overrides.grade==1) require(g.grade, "Station grading requires adaptive MT geometry");
    if (overrides.grade>=0) g.grade=overrides.grade==1;
    for (size_t i=0;i<overrides.areas.size();++i) {
        g.regions[i].customArea=overrides.areas[i].first;
        g.regions[i].forwardArea=overrides.areas[i].second;
    }
    for (auto r : g.regions)
        require(r.area > 0 && std::isfinite(r.area) && r.forwardArea > 0 && std::isfinite(r.forwardArea),
                "Invalid region area");
}

// modelgen.exe 把参数化地层、异常体、测点与频率转换成 Triangle 输入和配套物性文件。
// 显式的 model_refinement.poly 优先于自动加密。只写入新目录，后续两次实际剖分由 mesh.exe 执行。
int generateCase(const fs::path& input, const fs::path& dest, bool legacy, bool classic, bool simulation) {
    auto model = load(input);
    Settings settings;
    if (!legacy) settings = readSettings(input, model, simulation);
    bool adaptive = !legacy && !classic && settings.method=="MT" && !model.displacement;
    auto overrides=legacy?MeshOverrides{}:readOverrides(input,model);
    auto geometry = generate(model,adaptive,overrides);
    if (!legacy) {
        checkGeometry(model, geometry);
        configureAreas(input, model, geometry,overrides);
    }
    require(fs::create_directories(dest), "Output directory already exists. Choose a new directory.");
    writeModel(dest, geometry, legacy, adaptive);
    if (!legacy) {
        writeInputs(dest, model, geometry, settings);
        if (settings.observed && !simulation)
            fs::copy_file(input / "observed_data.txt", dest / "observed_data.txt");
    }
    if (adaptive && settings.mode != "TE" &&
        std::any_of(model.surface.begin(), model.surface.end(),
                    [&](Point p){ return p.z != model.surface.front().z; })) {
        std::cerr << "Warning: TM responses on relief can be sensitive to the vertical "
                     "sampling interval. Check convergence at slope changes.\n";
    }
    std::cout << (legacy ? "Legacy geometry only" : settings.method + " / " + settings.mode)
              << " | " << model.frequencies.size() << " frequencies, " << model.stations.size()
              << " stations, " << geometry.nodes.size() << " nodes, " << geometry.edges.size()
              << " segments, " << geometry.regions.size() << " regions, "
              << geometry.spacing << " m stencil\n";
    return 0;
}
} // namespace

#ifdef _WIN32
int wmain(int argc, wchar_t** argv) try {
#else
int main(int argc, char** argv) try {
#endif
    bool legacy = argc > 1 && fs::path(argv[1]) == "--legacy";
    bool classic = argc > 1 && fs::path(argv[1]) == "--classic";
    bool simulation = argc > 1 && fs::path(argv[1]) == "--simulation";
    if (argc != (legacy || classic || simulation ? 4 : 3)) {
        std::cerr << "Usage: modelgen [--legacy|--classic|--simulation] INPUT_FOLDER NEW_OUTPUT_FOLDER\n";
        return 2;
    }
    return generateCase(argv[argc-2], argv[argc-1], legacy, classic, simulation);
} catch (const std::exception& e) {
    std::cerr << "modelgen: " << e.what() << '\n';
    return 1;
}
