// I_element_partial.f90 — original procedure order and one-based indices.
#include "I_element_partial.h"
#include "mesh_info.h"
#include "F_matrix_csr.h"
#include "F_element_analysis.h"

using namespace f90;
using namespace constant1;
using namespace mesh_info1;
using namespace matrix_csr1;
using namespace element_analysis1;

namespace element_partial1 {

// 单个正演三角形在给定频率下的 TE、TM 系统矩阵偏导。两组 3×3 复数矩阵供灵敏度逐单元累加。
// 参数为对数电阻率，求导中的 ln(10) 与主程序的 10 的幂更新相对应。
// I_element_partial.f90:11
void system_matrix_partial(int element, double freq) {
    int m{};
    int n{};
    double omg{};
    double eps{};
    double sgm{};
    f90::Z lmd_TE_partial{};
    f90::Z tao_TM_partial{};
    f90::R k1e(3,3);
    f90::R k2e(3,3);

    omg=2*pi*freq;
    eps=FWD_element_attribute(element,2);
    sgm=1/FWD_element_attribute(element,1);
    csr_value_TE_partial=Z(0.0,0.0);
    csr_value_TM_partial=Z(0.0,0.0);
    K1E33(element,k1e);
    K2E33(element,k2e);
    lmd_TE_partial=Z(sgm,0.0);
    if(displacement_currents==0) {
        tao_TM_partial=Z(1.0/sgm,0.0);
    } else {
        tao_TM_partial=Z(sgm,0.0)/( square(Z(sgm,omg*eps)) );
    }

    for(m=1; m<=3; ++m) {
        for(n=1; n<=3; ++n) {
            csr_value_TE_partial(m,n)=k2e(m,n)*lmd_TE_partial*std::log(10.0);
            csr_value_TM_partial(m,n)=k1e(m,n)*tao_TM_partial*std::log(10.0);
        }
    }

    return;
}

} // namespace element_partial1
