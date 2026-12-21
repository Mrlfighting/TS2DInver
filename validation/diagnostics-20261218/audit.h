#pragma once
#include "mesh_info.h"
#include "F_matrix_csr.h"
#include "F_preprocess.h"
#include "F_mt2d_fw.h"
#include "F_postprocess.h"
#include "F_boundary.h"
#include "I_inversion_preprocess.h"
#include "I_sensitivity.h"
#include "I_inversion_equation.h"
#include "I_covariance_matrix.h"
#include "mkl_adapter.h"
using namespace f90;
using namespace mesh_info1;
using namespace matrix_csr1;
using namespace preprocess1;
using namespace mt2d_fw1;
using namespace postprocess1;
using namespace boundary1;
using namespace inversion_preprocess1;
using namespace sensitivity1;
using namespace inversion_equation1;
using namespace covariance_matrix1;
using namespace std;
using V=vector<double>;
const string archive="E:/TS2DInver/validation/TEM-14-20261218/",orig="E:/2DMTRMT_inversion/examples/";
void check(bool b,string msg){if(!b)throw runtime_error(msg);}
string path(char a){return a=='C'?archive:orig;}
V model(char a,int t){
    ifstream in(path(a)+to_string(t)+"/output_resistivity.vtk");
    string l;while(getline(in,l)&&l.find("LOOKUP_TABLE")==string::npos){}
    V x(17765);for(int i=1;i<=17764;i++)check(bool(in>>x[i])&&x[i]>0,"VTK");return x;
}
V response(char a,int t){
    ifstream in(path(a)+(t?to_string(t)+"/r0_fwd.txt":"input/r0_obs.txt"));string s;int n,q;
    in>>s>>n;check(n==1218,"responses");V d(2437);
    for(int i=1;i<=n;i++){if(t){in>>q;check(q==t,"iteration");}check(bool(in>>d[i]>>d[n+i]),"record");}
    return d;
}
void setup(){
    check(fs::exists("isolate.marker")&&!fs::exists("input"),"fresh workdir required");
    set_lp64();mesh_info();I a=FWD_element_node;
    matrix_change(FWD_number_element,3,a,FWD_number_node,size_csr_value,csr_value_TE,csr_value_TM,csr_row,csr_col);
    preprocess_for_BC(boundary_left_node,boundary_right_node,boundary_surface_node,boundary_bottom_node,boundary_left_element,boundary_right_element);
    preprocess_for_surface(surface_node_number,surface_node,surface_node_element,node_partial);
    flag_method="MT";flag_mode="TEM";flag_res_pha=1;number_obsdata=2*surface_node_number*number_frequency;
    check(displacement_currents==0&&surface_node_number==21,"MT settings");
}
void install(const V& x){
    for(int j=1;j<=INV_number_element;j++)if(INV_element_attribute(j,1)<1e10)INV_element_attribute(j,1)=x.at(j);
    for(int j=1;j<=FWD_number_element;j++)FWD_element_attribute(j,1)=INV_element_attribute(FWD_INV_element(j),1);
}
void loadJ(R& a,string id){
    a.allocate(2436,17764);ifstream in("../J"+id+".bin",ios::binary);
    check(bool(in.read((char*)a.data(),a.size()*8)),"J"+id);
}
double thermal(char c,int step){
    double v=c=='C'?26.6221107369532:26.6221107401656;
    for(int i=1;i<step;i++)if(v>double(.01f))v*=double(.7f);return v;
}
