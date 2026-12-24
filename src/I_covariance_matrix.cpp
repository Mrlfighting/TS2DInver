// I_covariance_matrix.f90 — original procedure order and one-based indices.
#include "I_covariance_matrix.h"
#include "I_inversion_preprocess.h"
#include "mesh_info.h"
#include "F_matrix_csr.h"
#include "F_add_element.h"
#include "F_element_analysis.h"
#include "F_mt2d_fw.h"
#include "F_boundary.h"
#include "F_preprocess.h"
#include "F_postprocess.h"

using namespace f90;
using namespace constant1;
using namespace inversion_preprocess1;
using namespace mesh_info1;
using namespace matrix_csr1;
using namespace add_element1;
using namespace element_analysis1;
using namespace mt2d_fw1;
using namespace boundary1;
using namespace preprocess1;
using namespace postprocess1;

namespace covariance_matrix1 {

// 由上一组预测与观测的残差构造数据权重 Cd。前段用电阻率自然对数差，启用相位时在后段追加相位差。
// I_covariance_matrix.f90:13
void data_covariance(int number_obsdata, f90::R& Cd) {
    int i{};

    if(flag_res_pha==0) {
        Cd.allocate(number_obsdata,number_obsdata);
    } else if(flag_res_pha==1) {
        Cd.allocate(2*number_obsdata,2*number_obsdata);
    }

    Cd=0.0;
    if(flag_res_pha==0) {
        for(i=1; i<=number_obsdata; ++i) {
            Cd(i,i)=square(( std::log(r0_obs_res(i))-std::log(r0_forward_res(i)) ))/4.0;
        }
        for(i=1; i<=number_obsdata; ++i) {
            Cd(i,i)=1/std::sqrt(Cd(i,i));
        }
    } else if(flag_res_pha==1) {
        for(i=1; i<=number_obsdata; ++i) {
            Cd(i,i)=square(( std::log(r0_obs_res(i))-std::log(r0_forward_res(i)) ))/4.0;
        }
        for(i=number_obsdata+1; i<=2*number_obsdata; ++i) {
            Cd(i,i)=square(( r0_obs_pha(i-number_obsdata)-r0_forward_pha(i-number_obsdata) ))/4.0;
        }
        for(i=1; i<=2*number_obsdata; ++i) {
            Cd(i,i)=1/std::sqrt(Cd(i,i));
        }
    }
}

// 按反演三角形的三个邻接编号填充模型矩阵 Cm。仅两侧电阻率都低于阈值时计算 log10 电阻率差对应的权重。
// I_covariance_matrix.f90:47
void model_covariance(int INV_number_element, f90::R& Cm) {
    int i{};
    int j{};
    int k{};

    Cm.allocate(INV_number_element,INV_number_element);
    Cm=0.0;
    for(i=1; i<=INV_number_neigh; ++i) {
        for(j=1; j<=3; ++j) {
            k=INV_element_neigh(i,j);
            if(k>0  &&  INV_element_attribute(i,1)<double(1.0e+10f)  &&  INV_element_attribute(k,1)<double(1.0e+10f) ) {
                Cm(i,k)=square(( std::log10(INV_element_attribute(i,1))-std::log10(INV_element_attribute(k,1)) ))/4.0;
                Cm(i,k)=std::sqrt(Cm(i,k));
            }
        }
    }
}

} // namespace covariance_matrix1
