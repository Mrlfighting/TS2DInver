// forward.exe 对给定物性模型逐频率正演。prepare 准备边界、测点和稀疏结构，随后复用 MT_FW 和 postprocess。
// forward.csv 用于桌面端读图，observed_data.txt 供反演按极化分组读取。此入口不会构造反演初值。
// Forward modeling on the supplied earth model. No inversion initialization.
#include "mesh_info.h"
#include "F_boundary.h"
#include "F_matrix_csr.h"
#include "F_preprocess.h"
#include "F_mt2d_fw.h"
#include "F_postprocess.h"
#include "mkl_adapter.h"

using namespace f90;
using namespace mesh_info1;
using namespace boundary1;
using namespace matrix_csr1;
using namespace preprocess1;
using namespace mt2d_fw1;
using namespace postprocess1;

namespace {
struct Response {
    double rho, phase;
};

void prepare() {
    mesh_info(true);
    if(number_frequency<=0 || (displacement_currents!=0 && displacement_currents!=1))
        throw std::runtime_error("Invalid frequency.txt");
    for(int i=1; i<=number_frequency; ++i)
        if(!std::isfinite(frequency(i)) || frequency(i)<=0)
            throw std::runtime_error("Frequencies must be positive");

    preprocess_for_BC(boundary_left_node,boundary_right_node,boundary_surface_node,
                      boundary_bottom_node,boundary_left_element,boundary_right_element);
    preprocess_for_surface(surface_node_number,surface_node,surface_node_element,node_partial);
    if(!surface_node_number) throw std::runtime_error("No stations marked 99");
    for(int j=1; j<=surface_node_number; ++j) {
        int p=surface_node(j);
        double h=FWD_node_XY(p,2)-FWD_node_XY(node_partial(j,2),2);
        if(!(h>0) || !surface_node_element(j))
            throw std::runtime_error("Invalid surface or material at station "+std::to_string(j));
        for(int k=1; k<=4; ++k) {
            int q=node_partial(j,k);
            if(std::abs(FWD_node_XY(q,1)-FWD_node_XY(p,1))>1e-4 ||
               std::abs(FWD_node_XY(q,2)-FWD_node_XY(p,2)+(k-1)*h)>1e-3)
                throw std::runtime_error("Check auxiliary points at station "+std::to_string(j));
        }
    }
    // matrix_change sorts the connectivity in place. Keep the original for MT_FW.
    I nodes=FWD_element_node;
    matrix_change(FWD_number_element,3,nodes,FWD_number_node,size_csr_value,
                  csr_value_TE,csr_value_TM,csr_row,csr_col);
}
}

int main() try {
    set_lp64();
    Input settings("inversion_settings.txt");
    std::string mode;
    int with_phase{};
    settings.skip(); settings.skip(); settings.read(flag_method);
    settings.skip(); settings.read(mode);
    settings.skip(); settings.read(with_phase);
    if((flag_method!="MT" && flag_method!="RMT") ||
       (mode!="TE" && mode!="TM" && mode!="TEM") || (with_phase!=0 && with_phase!=1))
        throw std::runtime_error("Invalid method, polarization or phase switch");
    if(fs::exists("output") || fs::exists("forward.tmp"))
        throw std::runtime_error("Use a fresh working directory");
    std::cout<<"Forward only: "<<flag_method<<" / "<<mode<<" | preparing mesh"<<std::endl;
    prepare();
    std::cout<<surface_node_number<<" stations, "<<number_frequency
             <<" frequencies, displacement current = "<<displacement_currents<<std::endl;
    fs::create_directory("forward.tmp");
    auto csv=output("forward.tmp/forward.csv");
    csv<<std::setprecision(17)<<"frequency_Hz,station,x_m,z_m,mode,rho_ohm_m,phase_deg\n";
    std::vector<Response> te,tm;
    for(int i=1; i<=number_frequency; ++i) {
        double hz=frequency(i);
        std::cout<<"["<<i<<"/"<<number_frequency<<"] "<<hz<<" Hz"<<std::endl;
        MT_FW(hz,solution_u_TE,solution_u_TM);
        postprocess(hz,solution_u_TE,solution_u_TM);
        for(int j=1; j<=surface_node_number; ++j) {
            int p=surface_node(j);
            auto save=[&](const char* pol,double rho,double phase,std::vector<Response>& rows) {
                if(!std::isfinite(rho) || rho<=0 || !std::isfinite(phase))
                    throw std::runtime_error("Invalid response at station "+std::to_string(j));
                csv<<hz<<','<<j<<','<<FWD_node_XY(p,1)<<','<<FWD_node_XY(p,2)
                   <<','<<pol<<','<<rho<<','<<phase<<'\n';
                rows.push_back({rho,phase});
            };
            if(mode!="TM") save("TE",res_surface_TE(j),pha_surface_TE(j),te);
            if(mode!="TE") save("TM",res_surface_TM(j),pha_surface_TM(j),tm);
        }
        csv.flush();
    }
    csv.close();
    // The observed-data reader expects a numeric count and separate TE / TM blocks.
    auto obs=output("forward.tmp/observed_data.txt");
    obs<<std::setprecision(17)<<te.size()+tm.size()<<'\n';
    for(const auto* block : {&te,&tm}) {
        for(const auto& row : *block) {
            obs<<row.rho;
            if(with_phase) obs<<' '<<row.phase;
            obs<<'\n';
        }
    }
    obs.close();
    fs::rename("forward.tmp","output");
    std::cout<<"Forward complete: "<<te.size()+tm.size()<<" responses.\n";
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"forward: "<<e.what()<<'\n';
    return 1;
}
