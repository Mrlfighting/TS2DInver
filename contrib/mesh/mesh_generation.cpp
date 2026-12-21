// mesh_generation.f90 — Triangle two-pass mesh, separate executable.
#include "runtime.h"
#include <process.h>
#include <windows.h>
using namespace f90;
using LongArray=Array<int64_t>;

static void triangle(const char* flags,const std::string& name) {
    wchar_t module[32768];
    if(!GetModuleFileNameW(nullptr,module,32768)) throw std::runtime_error("mesh.exe path");
    auto exe=fs::path(module).parent_path()/"triangle.exe";
    if(_wspawnl(_P_WAIT,exe.c_str(),L"triangle.exe",fs::path(flags).c_str(),fs::path(name).c_str(),nullptr)!=0)
        throw std::runtime_error("Triangle failed for "+name);
}
static void vtk(const char* file,int64_t nodes,int64_t cells,LongArray& xy,LongArray& elements) {
    auto out=output(file);
    out<<"# vtk DataFile Version 2.0\nUnstructured Grid Example\nASCII\n\nDATASET UNSTRUCTURED_GRID\n";
    record(out,"POINTS",nodes,"double");
    for(int i=1;i<=nodes;i++) record(out,xy(i,2),xy(i,3),0);
    out<<'\n';
    record(out,"CELLS",cells,cells*3+cells);
    for(int i=1;i<=cells;i++) record(out,3,elements(i,2)-1,elements(i,3)-1,elements(i,4)-1);
    out<<'\n'; record(out,"CELL_TYPES",cells);
    for(int i=1;i<=cells;i++) record(out,5);
    out<<'\n'; record(out,"CELL_DATA",cells);
    out<<"SCALARS model-grid int 1\nLOOKUP_TABLE default\n";
    for(int i=1;i<=cells;i++) record(out,elements(i,5));
}
int main() try {
    std::string filename;
    std::cout<<"Please input model filename:\n";
    if(!(std::cin>>filename) || filename.find_first_of("/\\:*?\"<>|")!=std::string::npos || filename.front()=='-')
        throw std::runtime_error("Expected model basename, e.g. lowblock");
    double time_begain=cpu_time();
    auto copy=[](auto src,auto dst){fs::copy_file(src,dst,fs::copy_options::overwrite_existing);};
    triangle("-pq30Aane",filename);
    copy(filename+".1.ele","inversion.ele");
    copy(filename+".1.node","inversion.node");
    copy(filename+".1.neigh","inversion.neigh");

    int64_t num_rf,num_ele,num_edge,num_f_ele,num_f_node,num_i_ele,num_i_node;
    Input refinement("model_refinement.poly");
    refinement.skip(); refinement.read(num_rf);
    R temp1(num_rf,2),mesh_rf(num_rf);
    for(int i=1;i<=num_rf;i++) refinement.list(temp1,2,i);
    for(int i=1;i<=num_rf;i++) mesh_rf(i)=temp1(i,2);
    temp1.release();
    Input ele(filename+".1.ele"); ele.read(num_ele);
    LongArray temp(num_ele,5),element_attribute(num_ele);
    for(int i=1;i<=num_ele;i++) ele.list(temp,5,i);
    ele.close();
    for(int i=1;i<=num_ele;i++) element_attribute(i)=temp(i,5);
    temp.release();
    auto area=output(filename+".1.area");
    record(area,num_ele);
    for(int i=1;i<=num_ele;i++) record(area,i,mesh_rf(element_attribute(i)));
    area.close();

    Input edge(filename+".1.edge"); edge.read(num_edge);
    temp.allocate(num_edge,4);
    for(int i=1;i<=num_edge;i++) edge.list(temp,4,i);
    edge.close();
    auto poly=output(filename+".1.poly");
    record(poly,0,2,0,1);
    record(poly,num_edge,1);
    for(int i=1;i<=num_edge;i++) {
        for(int j=1;j<=4;j++) poly<<"  "<<std::setw(10)<<temp(i,j);
        poly<<'\n';
    }
    record(poly,0); record(poly,0);
    poly.close(); temp.release();
    triangle("-rpq30Aae",filename+".1");
    copy(filename+".2.node","forward.node");
    copy(filename+".2.ele","forward.ele");
    for(auto pass:{".1.",".2."}) for(auto ext:{"poly","ele","node","neigh","edge","area"})
        fs::remove(filename+pass+ext);

    auto read_grid=[](const char* file,int64_t& n,int columns) {
        Input stream(file); stream.read(n);
        LongArray data(n,columns);
        if(columns==4) {
            R row(4);
            for(int i=1;i<=n;++i) {
                stream.list(row,4);
                for(int j=1;j<=4;++j) data(i,j)=static_cast<int64_t>(row(j));
            }
        } else for(int i=1;i<=n;++i) stream.list(data,columns,i);
        return data;
    };
    // Original mesh uses INTEGER(8) even for node records used in its two VTKs.
    auto forward_ele=read_grid("forward.ele",num_f_ele,5);
    auto forward_node=read_grid("forward.node",num_f_node,4);
    auto inversion_ele=read_grid("inversion.ele",num_i_ele,5);
    auto inversion_node=read_grid("inversion.node",num_i_node,4);
    record(std::cout,"Time of mesh generation was",cpu_time()-time_begain,"seconds");
    vtk("inversion_model.vtk",num_i_node,num_i_ele,inversion_node,inversion_ele);
    vtk("forward_model.vtk",num_f_node,num_f_ele,forward_node,forward_ele);
    return 0;
} catch(const std::exception& e) {std::cerr<<"mesh: "<<e.what()<<'\n';return 1;}
