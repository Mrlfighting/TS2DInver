#include "audit.h"
#include "F_add_element.h"
#include "I_element_partial.h"
using namespace add_element1;
using namespace element_partial1;
// Differentiate A*u=b along an interior direction. No changed element touches an outer boundary.
C solve(C& a,C& rhs){
 int n=FWD_number_node,e=0;C sol(n);Handle pt(64);I perm(1),ip(64);ip=0;ip(1)=1;ip(2)=2;ip(8)=2;ip(10)=13;ip(11)=1;ip(18)=ip(19)=-1;
 for(int phase:{11,22,33,-1}){
   solve_phase(pt,1,1,6,phase,n,a,csr_row,csr_col,perm,1,ip,0,rhs,sol,e);check(!e,"linearized solve");
 }return sol;
}
int main()try{
 setup();
 auto out=output("tangent.csv");out<<"start,hz,x,block,production,withoutBC,withBC\n";
 for(int t:{13,12}){
    V x=model('C',t),f=model('F',t),v(x.size());install(x);R a;loadJ(a,"C"+to_string(t));
    double peak=0;
    for(int i=1;i<=17764;i++){
      double xx=0,yy=0;for(int j=1;j<=3;j++){xx+=INV_node_XY(INV_element_node(i,j),1)/3;yy+=INV_node_XY(INV_element_node(i,j),2)/3;}
      if(INV_element_attribute(i,1)>1e10||abs(xx)>=1100||yy<=-1500)continue;
      v[i]=log10(f[i]/x[i]);peak=max(peak,abs(v[i]));
    }
    for(auto& val:v)val/=peak;
    for(int fi:{1,21,27,29}){
      double hz=frequency(fi);
      MT_FW(hz,solution_u_TE,solution_u_TM);postprocess(hz,solution_u_TE,solution_u_TM);
      C bt(FWD_number_node),bm(FWD_number_node);
      for(int k=1;k<=FWD_number_element;k++){
        double w=v[FWD_INV_element(k)];if(w==0)continue;
        system_matrix_partial(k,hz);
        for(int i=1;i<=3;i++){
          int ii=FWD_element_node(k,i);check(abs(FWD_node_XY(ii,1))<20000&&abs(FWD_node_XY(ii,2))<20000,"boundary hit");
          for(int j=1;j<=3;j++){
            int jj=FWD_element_node(k,j);
            bt(ii)-=w*csr_value_TE_partial(i,j)*solution_u_TE(jj);
            bm(ii)-=w*csr_value_TM_partial(i,j)*solution_u_TM(jj);
          }
        }
      }
      V d[2]={V(84),V(84)};
      system_matrix(hz,csr_value_TE,csr_value_TM,csr_row,csr_col);
      for(int bc:{0,1}){
        if(bc)boundary(hz,boundary_u_TE,boundary_u_TM,csr_value_TE,csr_value_TM);
        auto et=solve(csr_value_TE,bt),hm=solve(csr_value_TM,bm);
        for(int j=1;j<=21;j++){
          auto der=[&](C& u){return (-11.*u(node_partial(j,1))+18.*u(node_partial(j,2))-9.*u(node_partial(j,3))+2.*u(node_partial(j,4)))/6.;};
          int s=node_partial(j,1);
          Z zte=et(s)/solution_u_TE(s)-der(et)/der(solution_u_TE);
          Z ztm=der(hm)/der(solution_u_TM)-hm(s)/solution_u_TM(s)+log(10.)*v[FWD_INV_element(surface_node_element(j))];
          d[bc][j-1]=2*zte.real();d[bc][j+20]=2*ztm.real();d[bc][j+41]=zte.imag();d[bc][j+62]=ztm.imag();
        }
      }
      for(int k=0;k<84;k++){
        double jv=0;for(int i=1;i<=17764;i++)jv+=a(k/21*609+(fi-1)*21+k%21+1,i)*v[i];
        out<<t<<","<<hz<<","<<100*(k%21-10)<<","<<k/21<<","<<jv<<","<<d[0][k]<<","<<d[1][k]<<"\n";
      }out.flush();
    }
 }
}catch(exception& e){cerr<<e.what()<<endl;return 1;}
