// Uses isolated small.poly. Exercise the production modules without changing their code.
#include "mesh_info.h"
#include "F_matrix_csr.h"
#include "F_preprocess.h"
#include "F_mt2d_fw.h"
#include "F_add_element.h"
#include "F_boundary.h"
#include "I_inversion_preprocess.h"
#include "I_covariance_matrix.h"
#include "I_sensitivity.h"
#include "I_inversion_equation.h"
#include "output.h"
#include "mkl_adapter.h"
#include <set>
using namespace f90;
using namespace mesh_info1;
using namespace preprocess1;
using namespace matrix_csr1;
using namespace mt2d_fw1;
using namespace add_element1;
using namespace boundary1;
using namespace inversion_preprocess1;
using namespace covariance_matrix1;
using namespace sensitivity1;
using namespace inversion_equation1;

static void require(bool ok,const char* label) {
    if(!ok)throw std::runtime_error(label);
}
static double residual(C& matrix,C& solution,C& rhs) {
    C ax(FWD_number_node);
    R norm(FWD_number_node);
    for(int i=1;i<=FWD_number_node;++i) {
        for(int k=csr_row(i);k<csr_row(i+1);++k) {
            const int j=csr_col(k);
            ax(i)+=matrix(k)*solution(j);
            norm(i)+=std::abs(matrix(k))*std::abs(solution(j));
            if(i!=j) {
                ax(j)+=matrix(k)*solution(i);
                norm(j)+=std::abs(matrix(k))*std::abs(solution(i));
            }
        }
    }
    double worst=0;
    for(int i=1;i<=FWD_number_node;++i){
        const double rel=std::abs(ax(i)-rhs(i))/(norm(i)+std::abs(rhs(i)));
        require(std::isfinite(rel),"nonfinite forward residual");
        worst=std::max(worst,rel);
    }
    return worst;
}
int main() try {
    require(fs::exists("small.poly") && fs::exists("fixture-only.marker"),"Run via ctest in isolated fixture only");
    set_lp64();
    inversion_preprocess();
    const int n=number_obsdata,m=INV_number_element;
    require(n==4 && flag_mode=="TE" && flag_res_pha==1,"fixture parameters");
    std::vector<std::set<int>> graph(FWD_number_node+1);
    std::vector<int> mapped(FWD_number_element+1);
    for(int i=1;i<=m;++i)for(int j=1;j<=max_num_FWD;++j){
        int k=INV_FWD_element(i,j);
        if(k){
            require(FWD_INV_element(k)==i,"back mapping");
            ++mapped[k];
        }
    }
    for(int i=1;i<=FWD_number_element;++i) {
        int j=FWD_INV_element(i);
        require(j>=1 && j<=m,"forward mapping");
        require(mapped[i]==int(INV_element_attribute(j,1)<1e10),"inverse mapping");
        for(int p=1;p<=3;++p) for(int q=1;q<=3;++q) {
            int a=FWD_element_node(i,p),b=FWD_element_node(i,q);
            if(a<=b)graph[a].insert(b);
        }
    }
    int idx=1;
    for(int i=1;i<=FWD_number_node;++i) {
        require(csr_row(i)==idx,"CSR row");
        for(int j:graph[i]) require(csr_col(idx++)==j,"CSR column");
    }
    require(idx==size_csr_value+1 && csr_row(FWD_number_node+1)==idx,"CSR final");
    for(int i=1;i<=number_frequency;++i) {
        MT_FW(frequency(i),solution_u_TE,solution_u_TM);
        system_matrix(frequency(i),csr_value_TE,csr_value_TM,csr_row,csr_col);
        boundary(frequency(i),boundary_u_TE,boundary_u_TM,csr_value_TE,csr_value_TM);
        double te=residual(csr_value_TE,solution_u_TE,boundary_u_TE);
        double tm=residual(csr_value_TM,solution_u_TM,boundary_u_TM);
        std::cout<<"Residual "<<frequency(i)<<" Hz TE="<<te<<" TM="<<tm<<'\n';
        require(te<1e-10 && tm<1e-10,"forward solve residual");
    }
    data_covariance(n,Cd);
    model_covariance(m,Cm);
    output1::output_CdCm();
    require(fs::file_size("CdCm.txt")>0,"CdCm");
    double lambda=10;
    Jacobian_TE(1,lambda,sensitivity_TE);
    require(lambda>0 && std::isfinite(lambda),"initial singular value");
    Gauss_Newton(lambda,sensitivity_TE,Cd,Cm,delta_m);
    // At the first homogeneous model all active Cm entries are zero.
    for(size_t k=0;k<Cm.size();++k) require(Cm.data()[k]==0,"first Cm");
    R r(2*n);
    for(int i=1;i<=n;++i){
        r(i)=std::log(r0_obs_res(i))-std::log(r0_forward_res(i));
        r(n+i)=r0_obs_pha(i)-r0_forward_pha(i);
    }
    double worst=0;
    for(int i=1;i<=m;++i){
        double lhs=100*lambda*delta_m(i),rhs=0;
        for(int k=1;k<=2*n;++k){
            const double w=sensitivity_TE(k,i)*Cd(k,k)*Cd(k,k);
            rhs+=w*r(k);
            for(int j=1;j<=m;++j)lhs+=w*sensitivity_TE(k,j)*delta_m(j);
        }
        double scaled=std::abs(lhs-rhs)/(1+std::abs(rhs));
        require(std::isfinite(scaled),"nonfinite normal equation");
        worst=std::max(worst,scaled);
    }
    require(worst<1e-9,"normal equation residual");
    flag_mode="TM";Jacobian_TM(1,lambda,sensitivity_TM);
    number_obsdata=2*n;flag_mode="TEM";Jacobian_TEM(1,lambda,sensitivity_TEM);
    // All fixture centers lie inside Word's TEM window.
    double diff=0;
    for(int i=1;i<=n;++i)for(int j=1;j<=m;++j)for(int block=0;block<4;++block) {
        auto& single=(block%2==0)?sensitivity_TE:sensitivity_TM;
        double d=std::abs(single(i+(block/2)*n,j)-sensitivity_TEM(i+block*n,j));
        require(std::isfinite(d),"nonfinite Jacobian");
        diff=std::max(diff,d);
    }
    std::cout<<"PASS grid & CSR nnz="<<idx-1<<", normal equation residual="<<worst<<", Jacobian max absolute difference="<<diff<<'\n';
    require(diff<1e-10,"Jacobian blocks");
    return 0;
} catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
