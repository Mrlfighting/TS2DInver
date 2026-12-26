// I_inversion_equation.f90 — original procedure order and one-based indices.
#include "I_inversion_equation.h"
#include "mesh_info.h"
#include "F_matrix_csr.h"
#include "F_add_element.h"
#include "F_element_analysis.h"
#include "F_mt2d_fw.h"
#include "F_boundary.h"
#include "F_preprocess.h"
#include "F_postprocess.h"
#include "I_inversion_preprocess.h"
#include "I_covariance_matrix.h"
#include "I_sensitivity.h"
#include "I_element_partial.h"
#include "mkl_adapter.h"

using namespace f90;
using namespace constant1;
using namespace mesh_info1;
using namespace matrix_csr1;
using namespace add_element1;
using namespace element_analysis1;
using namespace mt2d_fw1;
using namespace boundary1;
using namespace preprocess1;
using namespace postprocess1;
using namespace inversion_preprocess1;
using namespace covariance_matrix1;
using namespace sensitivity1;
using namespace element_partial1;

namespace inversion_equation1 {

// 由灵敏度 J、数据权重 Cd 和模型矩阵 Cm 建立反演方程。m 为反演单元数，n 为包含可选相位的方程数据量。
// 按原次序形成 Jᵀ·Cd·Cd·J，加入 λ·Cm 和对角阻尼 100λ。DSYSV 覆写右端项，解作为对数模型增量返回。
// I_inversion_equation.f90:20
void Gauss_Newton(double& lmd, f90::R& sensitivity, f90::R& Cd, f90::R& Cm, f90::R& delta_m) {
    int m{};
    int n{};
    int i{};
    int j{};
    int incx{};
    int incy{};
    int nrhs{};
    int info{};
    int lwork{};
    f90::I ipiv;
    f90::R work;
    double alpha{};
    double beta{};
    double damping{};
    f90::R sensitivityT;
    f90::R equation_A;
    f90::R equation_B;
    f90::R temp11;
    f90::R temp22;
    f90::R temp1;
    f90::R temp2;

    m=INV_number_element;
    if(flag_res_pha==0) {
        n=number_obsdata;
    } else if(flag_res_pha==1) {
        n=2*number_obsdata;
    }

    alpha=1.0;
    beta=0.0;
    incx=1;
    incy=1;
    nrhs=1;
    sensitivityT.allocate(m,n);
    sensitivityT=0.0;
    for(i=1; i<=m; ++i) {
        for(j=1; j<=n; ++j) {
            sensitivityT(i,j)=sensitivity(j,i);
        }
    }

    temp11.allocate(m,n);
    temp11=0.0;
    gemm('N','N',m,n,n,alpha,sensitivityT,m,Cd,n,beta,temp11,m);
    sensitivityT.release();
    temp22.allocate(m,n);
    temp22=0.0;
    gemm('N','N',m,n,n,alpha,temp11,m,Cd,n,beta,temp22,m);
    temp11.release();
    equation_A.allocate(m,m);
    equation_A=0.0;
    gemm('N','N',m,m,n,alpha,temp22,m,sensitivity,n,beta,equation_A,m);
    for(i=1; i<=m; ++i) {
        for(j=1; j<=m; ++j) {
            equation_A(i,j)=equation_A(i,j)+lmd*Cm(i,j);
        }
    }

    damping=lmd*100;
    for(i=1; i<=m; ++i) {
        equation_A(i,i)=equation_A(i,i)+damping;
    }

    equation_B.allocate(m);
    temp1.allocate(n);
    equation_B=0.0;
    temp1=0.0;
    if(flag_res_pha==0) {
        for(i=1; i<=n; ++i) {
            temp1(i)=std::log(r0_obs_res(i))-std::log(r0_forward_res(i));
        }
    } else if(flag_res_pha==1) {
        for(i=1; i<=n/2; ++i) {
            temp1(i)=std::log(r0_obs_res(i))-std::log(r0_forward_res(i));
        }
        for(i=n/2+1; i<=n; ++i) {
            temp1(i)=r0_obs_pha(i-n/2)-r0_forward_pha(i-n/2);
        }
    }

    gemv('N',m,n,alpha,temp22,m,temp1,incx,beta,equation_B,incy);
    temp1.release();
    temp22.release();
    temp1.allocate(m);
    temp2.allocate(m);
    temp1=0.0;
    temp2=0.0;
    for(i=1; i<=m; ++i) {
        temp1(i)=std::log10(INV_element_attribute(i,1));
    }

    gemv('N',m,m,alpha,Cm,m,temp1,incx,beta,temp2,incy);
    for(i=1; i<=m; ++i) {
        equation_B(i)=equation_B(i)-lmd*temp2(i);
    }

    temp1.release();
    temp2.release();
    lwork=64*m;
    ipiv.allocate(m);
    work.allocate(lwork);
    ipiv=0;
    work=0.0;
    sysv('U',m,nrhs,equation_A,m,ipiv,equation_B,m,work,lwork,info);
    equation_A.release();
    ipiv.release();
    work.release();
    delta_m.allocate(m);
    delta_m=equation_B;
    equation_B.release();
    return;
}

} // namespace inversion_equation1
