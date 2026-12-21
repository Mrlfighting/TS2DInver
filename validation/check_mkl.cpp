#include "mkl_adapter.h"
using namespace f90;
int main() {
    set_lp64();
    char version[256];
    MKL_Get_Version_String(version,256);
    std::cout<<version<<std::endl;
    R a(2,2),b(2,2),c(2,2),x(2),y(2),s(2),u(1),vt(1),work(128);
    I pivot(2);
    a(1,1)=2; a(2,2)=3; b=a; x(1)=4; x(2)=9;
    gemm('N','N',2,2,2,1,a,2,b,2,0,c,2);
    if(c(1,1)!=4||c(2,2)!=9) return 1;
    gemv('N',2,2,1,a,2,x,1,0,y,1);
    if(y(1)!=8||y(2)!=27) return 2;
    int info;
    gesvd('N','N',2,2,b,2,s,u,1,vt,1,work,128,info);
    std::cout<<std::setprecision(17)<<"DGESVD info="<<info<<" s="<<s(1)<<","<<s(2)<<std::endl;
    if(info||!(std::abs(s(1)-3)<1e-14 && std::abs(s(2)-2)<1e-14)) return 3;
    sysv('U',2,1,a,2,pivot,x,2,work,128,info);
    if(info||x(1)!=2||x(2)!=3) return 4;
    C z(2,2),v(2),w(2);
    z(1,1)={2,1}; z(2,2)={3,1}; v(1)={1,1}; v(2)={2,0};
    complex_gemv('n',2,2,{1,0},z,2,v,1,{0,0},w,1);
    if(w(1)!=Z(1,3)||w(2)!=Z(6,2)) return 5;
    if(dotu(2,v,1,v,1)!=Z(4,2)) return 6;
    Handle pt(64); I ia(3),ja(2),ip(64),dummy(1); C vals(2),answer(2);
    ia(1)=1;ia(2)=2;ia(3)=3;ja(1)=1;ja(2)=2;
    vals(1)=z(1,1);vals(2)=z(2,2);
    ip(1)=1;ip(2)=2;ip(8)=2;ip(10)=13;ip(11)=1;ip(18)=-1;ip(19)=-1;
    for(int phase:{11,22,33,-1}) {
        solve_phase(pt,1,1,6,phase,2,vals,ia,ja,dummy,1,ip,0,w,answer,info);
        if(info) return 7;
    }
    if(!(std::abs(answer(1)-v(1))<1e-14 && std::abs(answer(2)-v(2))<1e-14)) return 8;
    std::cout<<"PASS DGEMM DGEMV DGESVD DSYSV ZGEMV ZDOTU PARDISO\n";
}
