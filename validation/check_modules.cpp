#include "F_add_element.h"
#include "F_boundary.h"
#include "F_preprocess.h"
#include "F_element_analysis.h"
#include "F_matrix_csr.h"
#include "I_element_partial.h"
#include "I_inversion_preprocess.h"
#include "I_inversion_equation.h"
#include "I_covariance_matrix.h"
#include "mesh_info.h"
#include "mkl_adapter.h"
using namespace f90;
using namespace constant1;
using namespace mesh_info1;
using namespace matrix_csr1;
using namespace element_analysis1;
using namespace add_element1;
using namespace boundary1;
using namespace preprocess1;
using namespace inversion_preprocess1;
using namespace covariance_matrix1;
using namespace element_partial1;
using namespace inversion_equation1;
static void check(bool ok,const char* name) { if(!ok) throw std::runtime_error(name); }
static void near(Z a,Z b,const char* name) {check(std::abs(a-b)<=1e-13*(1+std::abs(b)),name);}
int main() try {
    set_lp64();
    check(xmin==-1000 && xmax==1000 && ymin==-1000,"constant.f90 bounds");
    R xy(3,2);
    xy(2,1)=1;xy(3,2)=1;
    check(xy.data()[1]==1 && xy.data()[5]==1 && xy.data()[2]==0,"column-major");
    FWD_number_node=3;FWD_number_element=1;
    FWD_node_XY=xy;
    FWD_element_node.allocate(1,3);
    for(int k=1;k<=3;++k)FWD_element_node(1,k)=k;
    FWD_element_attribute.allocate(1,3);
    FWD_element_attribute(1,1)=100;
    FWD_element_attribute(1,2)=5*epsilon0;
    R a(3,3),b(3,3);
    K1E33(1,a); K2E33(1,b);
    double ref[3][3]={{1,-0.5,-0.5},{-0.5,0.5,0},{-0.5,0,0.5}};
    for(int i=1;i<=3;i++) for(int j=1;j<=3;j++){
        near(a(i,j),ref[i-1][j-1],"K1E33");
        near(b(i,j),i==j?1.0/12:1.0/24,"K2E33");
    }
    I nodes=FWD_element_node;
    matrix_change(1,3,nodes,3,size_csr_value,csr_value_TE,csr_value_TM,csr_row,csr_col);
    const int row[]={1,4,6,7},col[]={1,2,3,2,3,3};
    check(size_csr_value==6,"nnz");
    for(int k=0;k<4;++k)check(row[k]==csr_row(k+1),"CSR row");
    for(int k=0;k<6;++k)check(col[k]==csr_col(k+1),"CSR col");
    for(int dis:{0,1}){
        displacement_currents=dis;
        double freq=1234,omega=2*pi*freq;
        Z y(0.01,dis*omega*5*epsilon0),z(0,-omega*miu);
        system_matrix(freq,csr_value_TE,csr_value_TM,csr_row,csr_col);
        system_matrix_partial(1,freq);
        for(int i=1;i<=3;i++) for(int k=csr_row(i);k<csr_row(i+1);++k){
            int j=csr_col(k);
            near(csr_value_TE(k),a(i,j)/z-b(i,j)*y,"assembled TE");
            near(csr_value_TM(k),a(i,j)/y-b(i,j)*z,"assembled TM");
            near(csr_value_TE_partial(i,j),b(i,j)*0.01*std::log(10.),"partial TE");
            near(csr_value_TM_partial(i,j),a(i,j)*0.01/(y*y)*std::log(10.),"partial TM");
        }
    }
    // Square split along the diagonal, surface nodes at the upper corners.
    FWD_number_node=4;FWD_number_element=2;
    FWD_node_XY.allocate(4,2);FWD_node_XY=0.;
    FWD_node_XY(2,1)=FWD_node_XY(3,1)=1;
    FWD_node_XY(3,2)=FWD_node_XY(4,2)=1;
    left=bottom=0;right=top=1;
    FWD_element_node.allocate(2,3);
    for(int j=1;j<=3;++j){FWD_element_node(1,j)=j;FWD_element_node(2,j)=j==1?1:j+1;}
    FWD_element_attribute.allocate(2,3);FWD_element_attribute=0.;
    FWD_element_attribute(1,1)=FWD_element_attribute(2,1)=100;
    preprocess_for_BC(boundary_left_node,boundary_right_node,boundary_surface_node,boundary_bottom_node,boundary_left_element,boundary_right_element);
    check(number_left==2 && number_right==2 && boundary_left_node(1)==4 && boundary_right_node(1)==3,"boundary order");
    nodes=FWD_element_node;
    matrix_change(2,3,nodes,4,size_csr_value,csr_value_TE,csr_value_TM,csr_row,csr_col);
    flag_method="MT";displacement_currents=0;
    system_matrix(10,csr_value_TE,csr_value_TM,csr_row,csr_col);
    C te=csr_value_TE,tm=csr_value_TM;
    boundary(10,boundary_u_TE,boundary_u_TM,csr_value_TE,csr_value_TM);
    for(int i=1;i<=4;++i) {
        near(csr_value_TE(csr_row(i)),te(csr_row(i))*1e10,"TE penalty");
        near(csr_value_TM(csr_row(i)),tm(csr_row(i))*1e10,"TM penalty");
        if(i>=3) {
            near(boundary_u_TE(i),csr_value_TE(csr_row(i)),"TE top");
            near(boundary_u_TM(i),csr_value_TM(csr_row(i)),"TM top");
        }
    }
    flag_res_pha=1; number_obsdata=1;
    r0_obs_res.allocate(1);r0_forward_res.allocate(1);r0_obs_pha.allocate(1);r0_forward_pha.allocate(1);
    r0_obs_res(1)=std::exp(2.0);r0_forward_res(1)=1;
    r0_obs_pha(1)=45;r0_forward_pha(1)=41;
    data_covariance(1,Cd);
    near(Cd(1,1),1.0,"Cd rho");near(Cd(2,2),0.5,"Cd phase");
    INV_number_element=INV_number_neigh=2;
    INV_element_attribute.allocate(2,3);INV_element_attribute(1,1)=1;INV_element_attribute(2,1)=100;
    INV_element_neigh.allocate(2,3);INV_element_neigh=-1;INV_element_neigh(1,1)=2;INV_element_neigh(2,1)=1;
    model_covariance(2,Cm);
    near(Cm(1,2),1.0,"Cm 12");near(Cm(2,1),1.0,"Cm 21");near(Cm(1,1),0.0,"Cm 11");
    R J(2,2);J(1,1)=1;J(2,2)=2;
    double lambda=1;
    Gauss_Newton(lambda,J,Cd,Cm,delta_m);
    // A = [[101,1],[1,101]], B = [0,2].
    near(delta_m(1),-2./10200,"delta_m 1");near(delta_m(2),202./10200,"delta_m 2");
    R noise(1);double seed=1;
    NGRNS(0,1,seed,1,noise);
    near(noise(1),-1.042327880859375,"NGRNS");
    std::cout<<"PASS column layout, K1E33/K2E33, CSR, TE/TM matrices, derivatives, boundaries, Cd/Cm, Gauss_Newton, NGRNS\n";
    return 0;
} catch(const std::exception& e) { std::cerr<<e.what()<<'\n';return 1; }
