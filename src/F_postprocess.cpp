// F_postprocess.f90 — original procedure order and one-based indices.
#include "F_postprocess.h"
#include "mesh_info.h"
#include "F_mt2d_fw.h"
#include "F_matrix_csr.h"
#include "F_element_analysis.h"
#include "F_boundary.h"
#include "F_add_element.h"
#include "F_preprocess.h"

using namespace f90;
using namespace constant1;
using namespace mesh_info1;
using namespace mt2d_fw1;
using namespace matrix_csr1;
using namespace element_analysis1;
using namespace boundary1;
using namespace add_element1;
using namespace preprocess1;

namespace postprocess1 {

// 沿每个测点的四个垂向节点计算互补场，由电磁场比值得到两种极化的视电阻率和相位。
// 沿用 atan(虚部/实部) 的相位约定，输出单位为度。灵敏度计算还会读取测点处的互补场。
// F_postprocess.f90:16
void postprocess(double freq, f90::C& solution_u_TE, f90::C& solution_u_TM) {
    int j{};
    int k{};
    double sgm{};
    double omg{};
    double eps{};
    f90::Z tao_TE{};
    f90::Z tao_TM{};
    f90::C impedance_surface_TE;
    f90::C impedance_surface_TM;

    res_surface_TE.allocate(surface_node_number);
    pha_surface_TE.allocate(surface_node_number);
    res_surface_TM.allocate(surface_node_number);
    pha_surface_TM.allocate(surface_node_number);
    impedance_surface_TE.allocate(surface_node_number);
    impedance_surface_TM.allocate(surface_node_number);
    solution_u_TE_H.allocate(surface_node_number);
    solution_u_TM_E.allocate(surface_node_number);
    omg=2.0*pi*freq;
    for(j=1; j<=surface_node_number; ++j) {
        tao_TE=Z(0.0,-1.0*omg*miu);
        solution_u_TE_H(j)=-11.0*solution_u_TE(node_partial(j,1))+18.0*solution_u_TE(node_partial(j,2))-9.0*solution_u_TE(node_partial(j,3))+2.0*solution_u_TE(node_partial(j,4));
        solution_u_TE_H(j)=solution_u_TE_H(j)/(6.0*std::abs(FWD_node_XY(node_partial(j,1),2)-FWD_node_XY(node_partial(j,2),2)))/tao_TE;
        impedance_surface_TE(j)=solution_u_TE(node_partial(j,1))/solution_u_TE_H(j);
        res_surface_TE(j)=(square((std::real(impedance_surface_TE(j))))+square((std::imag(impedance_surface_TE(j)))))/(omg*miu);
        pha_surface_TE(j)=std::atan(std::imag(impedance_surface_TE(j))/std::real(impedance_surface_TE(j)))*180.0/pi;
        k=surface_node_element(j);
        sgm=1.0/FWD_element_attribute(k,1);
        eps=FWD_element_attribute(k,2);
        if(displacement_currents==0) {
            tao_TM=Z(sgm,0.0);
        } else if(displacement_currents==1) {
            tao_TM=Z(sgm,omg*eps);
        }
        solution_u_TM_E(j)=-11.0*solution_u_TM(node_partial(j,1))+18.0*solution_u_TM(node_partial(j,2))-9.0*solution_u_TM(node_partial(j,3))+2.0*solution_u_TM(node_partial(j,4));
        solution_u_TM_E(j)=solution_u_TM_E(j)/(6.0*std::abs(FWD_node_XY(node_partial(j,1),2)-FWD_node_XY(node_partial(j,2),2)))/tao_TM;
        impedance_surface_TM(j)=solution_u_TM_E(j)/solution_u_TM(node_partial(j,1));
        res_surface_TM(j)=(square((std::real(impedance_surface_TM(j))))+square((std::imag(impedance_surface_TM(j)))))/(omg*miu);
        pha_surface_TM(j)=std::atan(std::imag(impedance_surface_TM(j))/std::real(impedance_surface_TM(j)))*180.0/pi;
    }

    impedance_surface_TE.release();
    impedance_surface_TM.release();
    return;
}

} // namespace postprocess1