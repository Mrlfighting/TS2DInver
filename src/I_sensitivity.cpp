// I_sensitivity.f90 — original procedure order and one-based indices.
#include "I_sensitivity.h"
#include "mesh_info.h"
#include "F_matrix_csr.h"
#include "F_element_analysis.h"
#include "F_add_element.h"
#include "I_inversion_preprocess.h"
#include "F_mt2d_fw.h"
#include "F_boundary.h"
#include "F_preprocess.h"
#include "F_postprocess.h"
#include "I_element_partial.h"
#include "mkl_adapter.h"

using namespace f90;
using namespace constant1;
using namespace mesh_info1;
using namespace matrix_csr1;
using namespace element_analysis1;
using namespace add_element1;
using namespace inversion_preprocess1;
using namespace mt2d_fw1;
using namespace boundary1;
using namespace preprocess1;
using namespace postprocess1;
using namespace element_partial1;

namespace sensitivity1 {

// Jacobian 的列对应反演单元，行对应观测量。各模式首轮都对矩阵副本做 SVD，用最大奇异值设置 λ。
// TE 对每个频率分解一次系统矩阵，按测点用两个右端项求取电场和磁场相关的灵敏度。
// I_sensitivity.f90:16
void Jacobian_TE(int iter_time, double& lmd, f90::R& sensitivity_TE) {
    int i{};
    int j{};
    int k{};
    int kk{};
    int element{};
    int incx{};
    int incy{};
    f90::Z alpha{};
    f90::Z beta{};
    double res{};
    double length{};
    double omg{};
    f90::C sensitivity_E;
    f90::C sensitivity_H;
    f90::C mapping_a_b;
    f90::C solution_E_H;
    f90::C temp11(3);
    f90::C temp22(3);
    f90::C temp33(3);
    int maxfct{};
    int mnum{};
    int mtype{};
    int phase{};
    int n{};
    int nrhs{};
    int error{};
    int msglvl{};
    int nnz{};
    f90::I idum(1);
    f90::Handle pt;
    f90::I iparm;
    f90::C ddum(1);
    int Am{};
    int An{};
    int ldu{};
    int ldvt{};
    int lwork{};
    int info{};
    f90::R s;
    f90::R u;
    f90::R vt;
    f90::R work;
    f90::R A;

    solution_E_H.allocate(FWD_number_node,2);
    solution_E_H=Z(0.0,0.0);
    if(flag_res_pha==0) {
        sensitivity_TE.allocate(number_obsdata,INV_number_element);
    } else if(flag_res_pha==1) {
        sensitivity_TE.allocate(2*number_obsdata,INV_number_element);
    }

    sensitivity_TE=0.0;
    sensitivity_E.allocate(number_obsdata,INV_number_element);
    sensitivity_H.allocate(number_obsdata,INV_number_element);
    sensitivity_E=Z(0.0,0.0);
    sensitivity_H=Z(0.0,0.0);
    temp11=Z(0.0,0.0);
    temp22=Z(0.0,0.0);
    temp33=Z(0.0,0.0);
    alpha=Z(1.0,0.0);
    beta=Z(0.0,0.0);
    incx=1;
    incy=1;
    iparm.allocate(64);
    pt.allocate(64);
    n=FWD_number_node;
    nnz=size_csr_value;
    nrhs=2;
    maxfct=1;
    mnum=1;
    iparm=0;
    for(j=1; j<=64; ++j) {
        pt( j ) =  0;
    }

    iparm(1)=1;
    iparm(2)=2;
    iparm(8)=2;
    iparm(10)=13;
    iparm(11)=1;
    iparm(18)=-1;
    iparm(19)=-1;
    error=0;
    msglvl=0;
    mtype=6;
    mapping_a_b.allocate(FWD_number_node,2);
    for(i=1; i<=number_frequency; ++i) {
        MT_FW(frequency(i),solution_u_TE,solution_u_TM);
        postprocess(frequency(i),solution_u_TE,solution_u_TM);
        system_matrix(frequency(i),csr_value_TE,csr_value_TM,csr_row,csr_col);
        phase=11;
        solve_phase(pt,maxfct,mnum,mtype,phase,n,csr_value_TE,csr_row,csr_col,idum,nrhs,iparm,msglvl,ddum,ddum,error);
        phase=22;
        solve_phase(pt,maxfct,mnum,mtype,phase,n,csr_value_TE,csr_row,csr_col,idum,nrhs,iparm,msglvl,ddum,ddum,error);
        omg=2.0*pi*frequency(i);
        for(j=1; j<=surface_node_number; ++j) {
            record(std::cout,"Calculating sensitivity:",iter_time,"iteration,",i,"frequency,",j,"data!");
            mapping_a_b=Z(0.0,0.0);
            mapping_a_b(node_partial(j,1),1)=Z(1.0,0.0);
            length=6.0*std::abs(FWD_node_XY(node_partial(j,1),2)-FWD_node_XY(node_partial(j,2),2));
            mapping_a_b(node_partial(j,1),2)=Z(-11,0.0)/Z(0.0,-1.0*omg*miu)/length;
            mapping_a_b(node_partial(j,2),2)=Z(18,0.0)/Z(0.0,-1.0*omg*miu)/length;
            mapping_a_b(node_partial(j,3),2)=Z(-9,0.0)/Z(0.0,-1.0*omg*miu)/length;
            mapping_a_b(node_partial(j,4),2)=Z(2,0.0)/Z(0.0,-1.0*omg*miu)/length;
            iparm(8)=2;
            phase=33;
            solve_phase(pt,maxfct,mnum,mtype,phase,n,csr_value_TE,csr_row,csr_col,idum,nrhs,iparm,msglvl,mapping_a_b,solution_E_H,error);
            for(k=1; k<=INV_number_element; ++k) {
                res=INV_element_attribute(k,1);
                center_x=(INV_node_XY(INV_element_node(k,1),1)+INV_node_XY(INV_element_node(k,2),1)+INV_node_XY(INV_element_node(k,3),1))/3.0;
                center_y=(INV_node_XY(INV_element_node(k,1),2)+INV_node_XY(INV_element_node(k,2),2)+INV_node_XY(INV_element_node(k,3),2))/3.0;
                if(res<double(1.0e+10f)) {
                    for(kk=1; kk<=max_num_FWD; ++kk) {
                        element=INV_FWD_element(k,kk);
                        if(element!=0) {
                            system_matrix_partial(element,frequency(i));
                            csr_value_TE_partial.negate();
                            temp11(1)=solution_u_TE(FWD_element_node(element,1));
                            temp11(2)=solution_u_TE(FWD_element_node(element,2));
                            temp11(3)=solution_u_TE(FWD_element_node(element,3));
                            complex_gemv('n',3,3,alpha,csr_value_TE_partial,3,temp11,incx,beta,temp22,incy);
                            temp33(1)=solution_E_H(FWD_element_node(element,1),1);
                            temp33(2)=solution_E_H(FWD_element_node(element,2),1);
                            temp33(3)=solution_E_H(FWD_element_node(element,3),1);
                            sensitivity_E((i-1)*surface_node_number+j,k)=sensitivity_E((i-1)*surface_node_number+j,k)+dotu(3,temp22,incx,temp33,incy);
                            temp33(1)=solution_E_H(FWD_element_node(element,1),2);
                            temp33(2)=solution_E_H(FWD_element_node(element,2),2);
                            temp33(3)=solution_E_H(FWD_element_node(element,3),2);
                            sensitivity_H((i-1)*surface_node_number+j,k)=sensitivity_H((i-1)*surface_node_number+j,k)+dotu(3,temp22,incx,temp33,incy);
                        }
                    }
                }
            }
        }
        if(flag_res_pha==0) {
            for(j=1; j<=surface_node_number; ++j) {
                kk=(i-1)*surface_node_number+j;
                for(k=1; k<=INV_number_element; ++k) {
                    sensitivity_TE(kk,k)=(std::real(sensitivity_E(kk,k)/solution_u_TE(node_partial(j,1)))-std::real(sensitivity_H(kk,k)/solution_u_TE_H(j)))*(2.0);
                }
            }
        } else if(flag_res_pha==1) {
            for(j=1; j<=surface_node_number; ++j) {
                kk=(i-1)*surface_node_number+j;
                for(k=1; k<=INV_number_element; ++k) {
                    sensitivity_TE(kk,k)=(std::real(sensitivity_E(kk,k)/solution_u_TE(node_partial(j,1)))-std::real(sensitivity_H(kk,k)/solution_u_TE_H(j)))*(2.0);
                    sensitivity_TE(number_obsdata+kk,k)=(std::imag(sensitivity_E(kk,k)/solution_u_TE(node_partial(j,1)))-std::imag(sensitivity_H(kk,k)/solution_u_TE_H(j)));
                }
            }
        }
        res_surface_TE.release();
        res_surface_TM.release();
        pha_surface_TE.release();
        pha_surface_TM.release();
        solution_u_TE_H.release();
        solution_u_TM_E.release();
        solution_u_TM.release();
        solution_u_TE.release();
    }

    phase=-1;
    solve_phase(pt,maxfct,mnum,mtype,phase,n,ddum,idum,idum,idum,nrhs,iparm,msglvl,ddum,ddum,error);
    iparm.release();
    pt.release();
    sensitivity_E.release();
    sensitivity_H.release();
    solution_E_H.release();
    mapping_a_b.release();
    if(iter_time==1) {
        if(flag_res_pha==0) {
            Am=number_obsdata;
        } else if(flag_res_pha==1) {
            Am=2*number_obsdata;
        }
        An=INV_number_element;
        ldu=1;
        ldvt=1;
        lwork=5*An;
        s.allocate(Am);
        u.allocate(ldu,1);
        vt.allocate(ldvt,1);
        work.allocate(lwork);
        A.allocate(Am,An);
        A=0.0;
        for(i=1; i<=Am; ++i) {
            for(j=1; j<=An; ++j) {
                A(i,j)=sensitivity_TE(i,j);
            }
        }
        s=0.0;
        u=0.0;
        vt=0.0;
        work=0.0;
        gesvd('N','N',Am,An,A,Am,s,u,ldu,vt,ldvt,work,lwork,info);
        lmd=s(1);
        auto file21=output("time.txt",true);
        record(file21,"initial lmd is",lmd);
        file21.close();
        s.release();
        u.release();
        vt.release();
        work.release();
        A.release();
    }

    return;
}

// TM 在测点所在单元还需计入局部物性对电场的贡献。这里的复数点积沿用非共轭 ZDOTU。
// I_sensitivity.f90:277
void Jacobian_TM(int iter_time, double& lmd, f90::R& sensitivity_TM) {
    int i{};
    int j{};
    int k{};
    int kk{};
    int element{};
    int incx{};
    int incy{};
    f90::Z alpha{};
    f90::Z beta{};
    double res{};
    double length{};
    double omg{};
    double sgm{};
    double eps{};
    double sgm1{};
    double eps1{};
    f90::Z tao_TM{};
    f90::C sensitivity_E;
    f90::C sensitivity_H;
    f90::C mapping_a_b;
    f90::C solution_H_E;
    f90::C temp44;
    f90::C temp55;
    f90::C temp11(3);
    f90::C temp22(3);
    f90::C temp33(3);
    int maxfct{};
    int mnum{};
    int mtype{};
    int phase{};
    int n{};
    int nrhs{};
    int error{};
    int msglvl{};
    int nnz{};
    f90::I idum(1);
    f90::Handle pt;
    f90::I iparm;
    f90::C ddum(1);
    int Am{};
    int An{};
    int ldu{};
    int ldvt{};
    int lwork{};
    int info{};
    f90::R s;
    f90::R u;
    f90::R vt;
    f90::R work;
    f90::R A;

    solution_H_E.allocate(FWD_number_node,2);
    solution_H_E=Z(0.0,0.0);
    if(flag_res_pha==0) {
        sensitivity_TM.allocate(number_obsdata,INV_number_element);
    } else if(flag_res_pha==1) {
        sensitivity_TM.allocate(2*number_obsdata,INV_number_element);
    }

    sensitivity_TM=0.0;
    sensitivity_E.allocate(number_obsdata,INV_number_element);
    sensitivity_H.allocate(number_obsdata,INV_number_element);
    sensitivity_E=Z(0.0,0.0);
    sensitivity_H=Z(0.0,0.0);
    temp11=Z(0.0,0.0);
    temp22=Z(0.0,0.0);
    temp33=Z(0.0,0.0);
    alpha=Z(1.0,0.0);
    beta=Z(0.0,0.0);
    incx=1;
    incy=1;
    iparm.allocate(64);
    pt.allocate(64);
    n=FWD_number_node;
    nnz=size_csr_value;
    nrhs=2;
    maxfct=1;
    mnum=1;
    iparm=0;
    for(j=1; j<=64; ++j) {
        pt( j ) =  0;
    }

    iparm(1)=1;
    iparm(2)=2;
    iparm(8)=2;
    iparm(10)=13;
    iparm(11)=1;
    iparm(18)=-1;
    iparm(19)=-1;
    error=0;
    msglvl=0;
    mtype=6;
    mapping_a_b.allocate(FWD_number_node,2);
    for(i=1; i<=number_frequency; ++i) {
        MT_FW(frequency(i),solution_u_TE,solution_u_TM);
        postprocess(frequency(i),solution_u_TE,solution_u_TM);
        system_matrix(frequency(i),csr_value_TE,csr_value_TM,csr_row,csr_col);
        phase=11;
        solve_phase(pt,maxfct,mnum,mtype,phase,n,csr_value_TM,csr_row,csr_col,idum,nrhs,iparm,msglvl,ddum,ddum,error);
        phase=22;
        solve_phase(pt,maxfct,mnum,mtype,phase,n,csr_value_TM,csr_row,csr_col,idum,nrhs,iparm,msglvl,ddum,ddum,error);
        omg=2.0*pi*frequency(i);
        for(j=1; j<=surface_node_number; ++j) {
            record(std::cout,"Calculating sensitivity:",iter_time,"iteration,",i,"frequency,",j,"data!");
            mapping_a_b=Z(0.0,0.0);
            mapping_a_b(node_partial(j,1),1)=Z(1.0,0.0);
            k=surface_node_element(j);
            sgm=1.0/FWD_element_attribute(k,1);
            eps=FWD_element_attribute(k,2);
            if(displacement_currents==0) {
                tao_TM=Z(sgm,0.0);
            } else if(displacement_currents==1) {
                tao_TM=Z(sgm,omg*eps);
            }
            length=6.0*std::abs(FWD_node_XY(node_partial(j,1),2)-FWD_node_XY(node_partial(j,2),2));
            mapping_a_b(node_partial(j,1),2)=Z(-11,0.0)/tao_TM/length;
            mapping_a_b(node_partial(j,2),2)=Z(18,0.0)/tao_TM/length;
            mapping_a_b(node_partial(j,3),2)=Z(-9,0.0)/tao_TM/length;
            mapping_a_b(node_partial(j,4),2)=Z(2,0.0)/tao_TM/length;
            iparm(8)=2;
            phase=33;
            solve_phase(pt,maxfct,mnum,mtype,phase,n,csr_value_TM,csr_row,csr_col,idum,nrhs,iparm,msglvl,mapping_a_b,solution_H_E,error);
            for(k=1; k<=INV_number_element; ++k) {
                res=INV_element_attribute(k,1);
                center_x=(INV_node_XY(INV_element_node(k,1),1)+INV_node_XY(INV_element_node(k,2),1)+INV_node_XY(INV_element_node(k,3),1))/3.0;
                center_y=(INV_node_XY(INV_element_node(k,1),2)+INV_node_XY(INV_element_node(k,2),2)+INV_node_XY(INV_element_node(k,3),2))/3.0;
                if(res<double(1.0e+10f)) {
                    for(kk=1; kk<=max_num_FWD; ++kk) {
                        element=INV_FWD_element(k,kk);
                        if(element!=0) {
                            system_matrix_partial(element,frequency(i));
                            csr_value_TM_partial.negate();
                            temp11(1)=solution_u_TM(FWD_element_node(element,1));
                            temp11(2)=solution_u_TM(FWD_element_node(element,2));
                            temp11(3)=solution_u_TM(FWD_element_node(element,3));
                            complex_gemv('n',3,3,alpha,csr_value_TM_partial,3,temp11,incx,beta,temp22,incy);
                            temp33(1)=solution_H_E(FWD_element_node(element,1),1);
                            temp33(2)=solution_H_E(FWD_element_node(element,2),1);
                            temp33(3)=solution_H_E(FWD_element_node(element,3),1);
                            sensitivity_H((i-1)*surface_node_number+j,k)=sensitivity_H((i-1)*surface_node_number+j,k)+dotu(3,temp22,incx,temp33,incy);
                            temp33(1)=solution_H_E(FWD_element_node(element,1),2);
                            temp33(2)=solution_H_E(FWD_element_node(element,2),2);
                            temp33(3)=solution_H_E(FWD_element_node(element,3),2);
                            sensitivity_E((i-1)*surface_node_number+j,k)=sensitivity_E((i-1)*surface_node_number+j,k)+dotu(3,temp22,incx,temp33,incy);
                            if(element==surface_node_element(j)) {
                                temp44.allocate(FWD_number_node);
                                temp55.allocate(FWD_number_node);
                                temp44=Z(0.0,0.0);
                                temp55=Z(0.0,0.0);
                                temp55=solution_u_TM;
                                sgm1=1.0/FWD_element_attribute(element,1);
                                eps1=FWD_element_attribute(element,2);
                                if(displacement_currents==0) {
                                    tao_TM=Z(1.0/sgm1,0.0)*std::log(10.0);
                                } else if(displacement_currents==1) {
                                    tao_TM=Z(sgm1,0.0)/(square(Z(sgm1,omg*eps1)))*std::log(10.0);
                                }
                                temp44(node_partial(j,1))=Z(-11,0.0)*tao_TM/length;
                                temp44(node_partial(j,2))=Z(18,0.0)*tao_TM/length;
                                temp44(node_partial(j,3))=Z(-9,0.0)*tao_TM/length;
                                temp44(node_partial(j,4))=Z(2,0.0)*tao_TM/length;
                                sensitivity_E((i-1)*surface_node_number+j,k)=sensitivity_E((i-1)*surface_node_number+j,k)+dotu(FWD_number_node,temp44,incx,temp55,incy);
                                temp44.release();
                                temp55.release();
                            }
                        }
                    }
                }
            }
        }
        if(flag_res_pha==0) {
            for(j=1; j<=surface_node_number; ++j) {
                kk=(i-1)*surface_node_number+j;
                for(k=1; k<=INV_number_element; ++k) {
                    sensitivity_TM(kk,k)=(std::real(sensitivity_E(kk,k)/solution_u_TM_E(j))-std::real(sensitivity_H(kk,k)/solution_u_TM(node_partial(j,1))))*(2.0);
                }
            }
        } else if(flag_res_pha==1) {
            for(j=1; j<=surface_node_number; ++j) {
                kk=(i-1)*surface_node_number+j;
                for(k=1; k<=INV_number_element; ++k) {
                    sensitivity_TM(kk,k)=(std::real(sensitivity_E(kk,k)/solution_u_TM_E(j))-std::real(sensitivity_H(kk,k)/solution_u_TM(node_partial(j,1))))*(2.0);
                    sensitivity_TM(number_obsdata+kk,k)=(std::imag(sensitivity_E(kk,k)/solution_u_TM_E(j))-std::imag(sensitivity_H(kk,k)/solution_u_TM(node_partial(j,1))));
                }
            }
        }
        res_surface_TE.release();
        res_surface_TM.release();
        pha_surface_TE.release();
        pha_surface_TM.release();
        solution_u_TE_H.release();
        solution_u_TM_E.release();
        solution_u_TM.release();
        solution_u_TE.release();
    }

    phase=-1;
    solve_phase(pt,maxfct,mnum,mtype,phase,n,ddum,idum,idum,idum,nrhs,iparm,msglvl,ddum,ddum,error);
    iparm.release();
    pt.release();
    sensitivity_E.release();
    sensitivity_H.release();
    solution_H_E.release();
    solution_u_TE_H.release();
    solution_u_TM_E.release();
    mapping_a_b.release();
    if(iter_time==1) {
        if(flag_res_pha==0) {
            Am=number_obsdata;
        } else if(flag_res_pha==1) {
            Am=2*number_obsdata;
        }
        An=INV_number_element;
        ldu=1;
        ldvt=1;
        lwork=5*An;
        s.allocate(Am);
        u.allocate(ldu,1);
        vt.allocate(ldvt,1);
        work.allocate(lwork);
        A.allocate(Am,An);
        A=0.0;
        for(i=1; i<=Am; ++i) {
            for(j=1; j<=An; ++j) {
                A(i,j)=sensitivity_TM(i,j);
            }
        }
        s=0.0;
        u=0.0;
        vt=0.0;
        work=0.0;
        gesvd('N','N',Am,An,A,Am,s,u,ldu,vt,ldvt,work,lwork,info);
        lmd=s(1);
        auto file21=output("time.txt",true);
        record(file21,"initial lmd is",lmd);
        file21.close();
        s.release();
        u.release();
        vt.release();
        work.release();
        A.release();
    }

    return;
}

// 联合模式分别持有 TE、TM 的分解结果。行块依次为 TE 视电阻率、TM 视电阻率，以及可选的 TE、TM 相位。
// 参与灵敏度计算的空间范围在本函数内判定，与 output.cpp 选取绘图单元的范围不同。
// I_sensitivity.f90:567
void Jacobian_TEM(int iter_time, double& lmd, f90::R& sensitivity_TEM) {
    int i{};
    int j{};
    int k{};
    int kk{};
    int element{};
    int incx{};
    int incy{};
    int attribute1{};
    int attribute2{};
    int attribute3{};
    f90::Z alpha{};
    f90::Z beta{};
    double res{};
    double length{};
    double omg{};
    double sgm{};
    double eps{};
    double sgm1{};
    double eps1{};
    f90::Z tao_TM{};
    f90::C sensitivity_TE_E;
    f90::C sensitivity_TE_H;
    f90::C sensitivity_TM_E;
    f90::C sensitivity_TM_H;
    f90::C mapping_a_b;
    f90::C solution_TE_E_H;
    f90::C solution_TM_H_E;
    f90::C temp11(3);
    f90::C temp22(3);
    f90::C temp33(3);
    f90::C temp44;
    f90::C temp55;
    int maxfct{};
    int mnum{};
    int mtype{};
    int phase{};
    int n{};
    int nrhs{};
    int error{};
    int msglvl{};
    int nnz{};
    f90::I idum(1);
    f90::I idum1(1);
    f90::Handle pt;
    f90::Handle pt1;
    f90::I iparm;
    f90::I iparm1;
    f90::C ddum(1);
    f90::C ddum1(1);
    int Am{};
    int An{};
    int ldu{};
    int ldvt{};
    int lwork{};
    int info{};
    f90::R s;
    f90::R u;
    f90::R vt;
    f90::R work;
    f90::R A;

    solution_TE_E_H.allocate(FWD_number_node,2);
    solution_TE_E_H=Z(0.0,0.0);
    solution_TM_H_E.allocate(FWD_number_node,2);
    solution_TM_H_E=Z(0.0,0.0);
    if(flag_res_pha==0) {
        sensitivity_TEM.allocate(number_obsdata,INV_number_element);
    } else if(flag_res_pha==1) {
        sensitivity_TEM.allocate(2*number_obsdata,INV_number_element);
    }

    sensitivity_TEM=0.0;
    kk=surface_node_number*number_frequency;
    sensitivity_TE_E.allocate(kk,INV_number_element);
    sensitivity_TE_H.allocate(kk,INV_number_element);
    sensitivity_TM_E.allocate(kk,INV_number_element);
    sensitivity_TM_H.allocate(kk,INV_number_element);
    sensitivity_TE_E=Z(0.0,0.0);
    sensitivity_TE_H=Z(0.0,0.0);
    sensitivity_TM_E=Z(0.0,0.0);
    sensitivity_TM_H=Z(0.0,0.0);
    temp11=Z(0.0,0.0);
    temp22=Z(0.0,0.0);
    temp33=Z(0.0,0.0);
    alpha=Z(1.0,0.0);
    beta=Z(0.0,0.0);
    incx=1;
    incy=1;
    iparm.allocate(64);
    pt.allocate(64);
    iparm1.allocate(64);
    pt1.allocate(64);
    n=FWD_number_node;
    nnz=size_csr_value;
    nrhs=2;
    maxfct=1;
    mnum=1;
    iparm=0;
    iparm1=0;
    for(j=1; j<=64; ++j) {
        pt( j ) =  0;
        pt1( j ) =  0;
    }

    iparm(1)=1;
    iparm(2)=2;
    iparm(8)=2;
    iparm(10)=13;
    iparm(11)=1;
    iparm(18)=-1;
    iparm(19)=-1;
    iparm1(1)=1;
    iparm1(2)=2;
    iparm1(8)=2;
    iparm1(10)=13;
    iparm1(11)=1;
    iparm1(18)=-1;
    iparm1(19)=-1;
    error=0;
    msglvl=0;
    mtype=6;
    mapping_a_b.allocate(FWD_number_node,2);
    for(i=1; i<=number_frequency; ++i) {
        MT_FW(frequency(i),solution_u_TE,solution_u_TM);
        postprocess(frequency(i),solution_u_TE,solution_u_TM);
        system_matrix(frequency(i),csr_value_TE,csr_value_TM,csr_row,csr_col);
        phase=11;
        solve_phase(pt,maxfct,mnum,mtype,phase,n,csr_value_TE,csr_row,csr_col,idum,nrhs,iparm,msglvl,ddum,ddum,error);
        phase=22;
        solve_phase(pt,maxfct,mnum,mtype,phase,n,csr_value_TE,csr_row,csr_col,idum,nrhs,iparm,msglvl,ddum,ddum,error);
        phase=11;
        solve_phase(pt1,maxfct,mnum,mtype,phase,n,csr_value_TM,csr_row,csr_col,idum1,nrhs,iparm1,msglvl,ddum1,ddum1,error);
        phase=22;
        solve_phase(pt1,maxfct,mnum,mtype,phase,n,csr_value_TM,csr_row,csr_col,idum1,nrhs,iparm1,msglvl,ddum1,ddum1,error);
        omg=2.0*pi*frequency(i);
        for(j=1; j<=surface_node_number; ++j) {
            record(std::cout,"Calculating sensitivity:",iter_time,"iteration,",i,"frequency,",j,"data!");
            mapping_a_b=Z(0.0,0.0);
            mapping_a_b(node_partial(j,1),1)=Z(1.0,0.0);
            length=6.0*std::abs(FWD_node_XY(node_partial(j,1),2)-FWD_node_XY(node_partial(j,2),2));
            mapping_a_b(node_partial(j,1),2)=Z(-11,0.0)/Z(0.0,-1.0*omg*miu)/length;
            mapping_a_b(node_partial(j,2),2)=Z(18,0.0)/Z(0.0,-1.0*omg*miu)/length;
            mapping_a_b(node_partial(j,3),2)=Z(-9,0.0)/Z(0.0,-1.0*omg*miu)/length;
            mapping_a_b(node_partial(j,4),2)=Z(2,0.0)/Z(0.0,-1.0*omg*miu)/length;
            iparm(8)=2;
            phase=33;
            solve_phase(pt,maxfct,mnum,mtype,phase,n,csr_value_TE,csr_row,csr_col,idum,nrhs,iparm,msglvl,mapping_a_b,solution_TE_E_H,error);
            mapping_a_b=Z(0.0,0.0);
            mapping_a_b(node_partial(j,1),1)=Z(1.0,0.0);
            k=surface_node_element(j);
            sgm=1.0/FWD_element_attribute(k,1);
            eps=FWD_element_attribute(k,2);
            if(displacement_currents==0) {
                tao_TM=Z(sgm,0.0);
            } else if(displacement_currents==1) {
                tao_TM=Z(sgm,omg*eps);
            }
            length=6.0*std::abs(FWD_node_XY(node_partial(j,1),2)-FWD_node_XY(node_partial(j,2),2));
            mapping_a_b(node_partial(j,1),2)=Z(-11,0.0)/tao_TM/length;
            mapping_a_b(node_partial(j,2),2)=Z(18,0.0)/tao_TM/length;
            mapping_a_b(node_partial(j,3),2)=Z(-9,0.0)/tao_TM/length;
            mapping_a_b(node_partial(j,4),2)=Z(2,0.0)/tao_TM/length;
            iparm1(8)=2;
            phase=33;
            solve_phase(pt1,maxfct,mnum,mtype,phase,n,csr_value_TM,csr_row,csr_col,idum1,nrhs,iparm1,msglvl,mapping_a_b,solution_TM_H_E,error);
            for(k=1; k<=INV_number_element; ++k) {
                res=INV_element_attribute(k,1);
                center_x=(INV_node_XY(INV_element_node(k,1),1)+INV_node_XY(INV_element_node(k,2),1)+INV_node_XY(INV_element_node(k,3),1))/3.0;
                center_y=(INV_node_XY(INV_element_node(k,1),2)+INV_node_XY(INV_element_node(k,2),2)+INV_node_XY(INV_element_node(k,3),2))/3.0;
                attribute1=INV_node_attribute(INV_element_node(k,1));
                attribute2=INV_node_attribute(INV_element_node(k,2));
                attribute3=INV_node_attribute(INV_element_node(k,3));
                if(res<double(1.0e+10f)  &&  center_x>-1100  &&  center_x<1100  &&  center_y>-1500) {
                    for(kk=1; kk<=max_num_FWD; ++kk) {
                        element=INV_FWD_element(k,kk);
                        if(element!=0) {
                            system_matrix_partial(element,frequency(i));
                            csr_value_TE_partial.negate();
                            csr_value_TM_partial.negate();
                            temp11(1)=solution_u_TE(FWD_element_node(element,1));
                            temp11(2)=solution_u_TE(FWD_element_node(element,2));
                            temp11(3)=solution_u_TE(FWD_element_node(element,3));
                            complex_gemv('n',3,3,alpha,csr_value_TE_partial,3,temp11,incx,beta,temp22,incy);
                            temp33(1)=solution_TE_E_H(FWD_element_node(element,1),1);
                            temp33(2)=solution_TE_E_H(FWD_element_node(element,2),1);
                            temp33(3)=solution_TE_E_H(FWD_element_node(element,3),1);
                            sensitivity_TE_E((i-1)*surface_node_number+j,k)=sensitivity_TE_E((i-1)*surface_node_number+j,k)+dotu(3,temp22,incx,temp33,incy);
                            temp33(1)=solution_TE_E_H(FWD_element_node(element,1),2);
                            temp33(2)=solution_TE_E_H(FWD_element_node(element,2),2);
                            temp33(3)=solution_TE_E_H(FWD_element_node(element,3),2);
                            sensitivity_TE_H((i-1)*surface_node_number+j,k)=sensitivity_TE_H((i-1)*surface_node_number+j,k)+dotu(3,temp22,incx,temp33,incy);
                            temp11(1)=solution_u_TM(FWD_element_node(element,1));
                            temp11(2)=solution_u_TM(FWD_element_node(element,2));
                            temp11(3)=solution_u_TM(FWD_element_node(element,3));
                            complex_gemv('n',3,3,alpha,csr_value_TM_partial,3,temp11,incx,beta,temp22,incy);
                            temp33(1)=solution_TM_H_E(FWD_element_node(element,1),1);
                            temp33(2)=solution_TM_H_E(FWD_element_node(element,2),1);
                            temp33(3)=solution_TM_H_E(FWD_element_node(element,3),1);
                            sensitivity_TM_H((i-1)*surface_node_number+j,k)=sensitivity_TM_H((i-1)*surface_node_number+j,k)+dotu(3,temp22,incx,temp33,incy);
                            temp33(1)=solution_TM_H_E(FWD_element_node(element,1),2);
                            temp33(2)=solution_TM_H_E(FWD_element_node(element,2),2);
                            temp33(3)=solution_TM_H_E(FWD_element_node(element,3),2);
                            sensitivity_TM_E((i-1)*surface_node_number+j,k)=sensitivity_TM_E((i-1)*surface_node_number+j,k)+dotu(3,temp22,incx,temp33,incy);
                            if(element==surface_node_element(j)) {
                                temp44.allocate(FWD_number_node);
                                temp55.allocate(FWD_number_node);
                                temp44=Z(0.0,0.0);
                                temp55=Z(0.0,0.0);
                                temp55=solution_u_TM;
                                sgm1=1.0/FWD_element_attribute(element,1);
                                eps1=FWD_element_attribute(element,2);
                                if(displacement_currents==0) {
                                    tao_TM=Z(1.0/sgm1,0.0)*std::log(10.0);
                                } else if(displacement_currents==1) {
                                    tao_TM=Z(sgm1,0.0)/(square(Z(sgm1,omg*eps1)))*std::log(10.0);
                                }
                                temp44(node_partial(j,1))=Z(-11,0.0)*tao_TM/length;
                                temp44(node_partial(j,2))=Z(18,0.0)*tao_TM/length;
                                temp44(node_partial(j,3))=Z(-9,0.0)*tao_TM/length;
                                temp44(node_partial(j,4))=Z(2,0.0)*tao_TM/length;
                                sensitivity_TM_E((i-1)*surface_node_number+j,k)=sensitivity_TM_E((i-1)*surface_node_number+j,k)+dotu(FWD_number_node,temp44,incx,temp55,incy);
                                temp44.release();
                                temp55.release();
                            }
                        }
                    }
                }
            }
        }
        if(flag_res_pha==0) {
            for(j=1; j<=surface_node_number; ++j) {
                kk=(i-1)*surface_node_number+j;
                for(k=1; k<=INV_number_element; ++k) {
                    sensitivity_TEM(kk,k)=(std::real( sensitivity_TE_E(kk,k)/solution_u_TE(node_partial(j,1)) )-std::real( sensitivity_TE_H(kk,k)/solution_u_TE_H(j) ))*(2.0);
                    sensitivity_TEM(number_obsdata/2+kk,k)=(std::real( sensitivity_TM_E(kk,k)/solution_u_TM_E(j) )-std::real( sensitivity_TM_H(kk,k)/solution_u_TM(node_partial(j,1)) ))*(2.0);
                }
            }
        } else if(flag_res_pha==1) {
            for(j=1; j<=surface_node_number; ++j) {
                kk=(i-1)*surface_node_number+j;
                for(k=1; k<=INV_number_element; ++k) {
                    sensitivity_TEM(kk,k)=(std::real( sensitivity_TE_E(kk,k)/solution_u_TE(node_partial(j,1)) )-std::real( sensitivity_TE_H(kk,k)/solution_u_TE_H(j) ))*(2.0);
                    sensitivity_TEM(number_obsdata/2+kk,k)=(std::real( sensitivity_TM_E(kk,k)/solution_u_TM_E(j) )-std::real( sensitivity_TM_H(kk,k)/solution_u_TM(node_partial(j,1)) ))*(2.0);
                    sensitivity_TEM(number_obsdata+kk,k)=(std::imag( sensitivity_TE_E(kk,k)/solution_u_TE(node_partial(j,1)) )-std::imag( sensitivity_TE_H(kk,k)/solution_u_TE_H(j) ));
                    sensitivity_TEM(3*number_obsdata/2+kk,k)=(std::imag( sensitivity_TM_E(kk,k)/solution_u_TM_E(j) )-std::imag( sensitivity_TM_H(kk,k)/solution_u_TM(node_partial(j,1)) ));
                }
            }
        }
        res_surface_TE.release();
        res_surface_TM.release();
        pha_surface_TE.release();
        pha_surface_TM.release();
        solution_u_TE_H.release();
        solution_u_TM_E.release();
        solution_u_TM.release();
        solution_u_TE.release();
    }

    phase=-1;
    solve_phase(pt,maxfct,mnum,mtype,phase,n,ddum,idum,idum,idum,nrhs,iparm,msglvl,ddum,ddum,error);
    iparm.release();
    pt.release();
    iparm1.release();
    pt1.release();
    sensitivity_TE_E.release();
    sensitivity_TM_E.release();
    sensitivity_TE_H.release();
    sensitivity_TM_H.release();
    solution_TE_E_H.release();
    solution_TM_H_E.release();
    mapping_a_b.release();
    if(iter_time==1) {
        if(flag_res_pha==0) {
            Am=number_obsdata;
        } else if(flag_res_pha==1) {
            Am=2*number_obsdata;
        }
        An=INV_number_element;
        ldu=1;
        ldvt=1;
        lwork=5*An;
        s.allocate(Am);
        u.allocate(ldu,1);
        vt.allocate(ldvt,1);
        work.allocate(lwork);
        A.allocate(Am,An);
        A=0.0;
        for(i=1; i<=Am; ++i) {
            for(j=1; j<=An; ++j) {
                A(i,j)=sensitivity_TEM(i,j);
            }
        }
        s=0.0;
        u=0.0;
        vt=0.0;
        work=0.0;
        gesvd('N','N',Am,An,A,Am,s,u,ldu,vt,ldvt,work,lwork,info);
        lmd=s(1);
        auto file21=output("time.txt",true);
        record(file21,"initial lmd is",lmd);
        file21.close();
        s.release();
        u.release();
        vt.release();
        work.release();
        A.release();
    }

    return;
}

} // namespace sensitivity1
