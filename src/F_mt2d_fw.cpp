// F_mt2d_fw.f90 — original procedure order and one-based indices.
#include "F_mt2d_fw.h"
#include "mesh_info.h"
#include "F_matrix_csr.h"
#include "F_element_analysis.h"
#include "F_boundary.h"
#include "F_add_element.h"
#include "F_preprocess.h"
#include "mkl_adapter.h"

using namespace f90;
using namespace constant1;
using namespace mesh_info1;
using namespace matrix_csr1;
using namespace element_analysis1;
using namespace boundary1;
using namespace add_element1;
using namespace preprocess1;

namespace mt2d_fw1 {

// 单频正演。依次装配系统、施加边界条件、先求 TE 再求 TM，返回两组复数节点场。
// 每组 PARDISO 阶段依次为 11 分析、22 分解、33 回代和 −1 释放，矩阵类型 6 表示复对称。
// F_mt2d_fw.f90:16
void MT_FW(double freq, f90::C& solution_u_TE, f90::C& solution_u_TM) {
    int j{};
    int maxfct{};
    int mnum{};
    int mtype{};
    int phase{};
    int n{};
    int nrhs{};
    int error{};
    int error1{};
    int msglvl{};
    int nnz{};
    f90::I idum(1);
    f90::Handle pt;
    f90::I iparm;
    f90::C ddum(1);

    solution_u_TE.allocate(FWD_number_node);
    solution_u_TM.allocate(FWD_number_node);
    solution_u_TE=Z(0.0,0.0);
    solution_u_TM=Z(0.0,0.0);
    iparm.allocate(64);
    pt.allocate(64);
    iparm=0;
    system_matrix(freq,csr_value_TE,csr_value_TM,csr_row,csr_col);
    boundary(freq,boundary_u_TE,boundary_u_TM,csr_value_TE,csr_value_TM);
    n=FWD_number_node;
    nnz=size_csr_value;
    nrhs=1;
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
    phase=11;
    solve_phase(pt,maxfct,mnum,mtype,phase,n,csr_value_TE,csr_row,csr_col,idum,nrhs,iparm,msglvl,ddum,ddum,error);
    if(error!=0) {
        record(std::cout,"The following ERROR is detected:",error);
        std::cin.get();
        phase=-1;
        solve_phase(pt,maxfct,mnum,mtype,phase,n,ddum,idum,idum,idum,nrhs,iparm,msglvl,ddum,ddum,error1);
        throw std::runtime_error("STOP: F_mt2d_fw.f90:76");
    }

    phase=22;
    solve_phase(pt,maxfct,mnum,mtype,phase,n,csr_value_TE,csr_row,csr_col,idum,nrhs,iparm,msglvl,ddum,ddum,error);
    if(error!=0) {
        record(std::cout,"The following ERROR is detected:",error);
        std::cin.get();
        phase=-1;
        solve_phase(pt,maxfct,mnum,mtype,phase,n,ddum,idum,idum,idum,nrhs,iparm,msglvl,ddum,ddum,error1);
        throw std::runtime_error("STOP: F_mt2d_fw.f90:86");
    }

    iparm(8)=2;
    phase=33;
    solve_phase(pt,maxfct,mnum,mtype,phase,n,csr_value_TE,csr_row,csr_col,idum,nrhs,iparm,msglvl,boundary_u_TE,solution_u_TE,error);
    if(error!=0) {
        record(std::cout,"The following ERROR is detected:",error);
        std::cin.get();
        phase=-1;
        solve_phase(pt,maxfct,mnum,mtype,phase,n,ddum,idum,idum,idum,nrhs,iparm,msglvl,ddum,ddum,error1);
        throw std::runtime_error("STOP: F_mt2d_fw.f90:99");
    }

    phase=-1;
    solve_phase(pt,maxfct,mnum,mtype,phase,n,ddum,idum,idum,idum,nrhs,iparm,msglvl,ddum,ddum,error1);
    boundary_u_TE.release();
    n=FWD_number_node;
    nnz=size_csr_value;
    nrhs=1;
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
    phase=11;
    solve_phase(pt,maxfct,mnum,mtype,phase,n,csr_value_TM,csr_row,csr_col,idum,nrhs,iparm,msglvl,ddum,ddum,error);
    if(error!=0) {
        record(std::cout,"The following ERROR is detected:",error);
        std::cin.get();
        phase=-1;
        solve_phase(pt,maxfct,mnum,mtype,phase,n,ddum,idum,idum,idum,nrhs,iparm,msglvl,ddum,ddum,error1);
        throw std::runtime_error("STOP: F_mt2d_fw.f90:139");
    }

    phase=22;
    solve_phase(pt,maxfct,mnum,mtype,phase,n,csr_value_TM,csr_row,csr_col,idum,nrhs,iparm,msglvl,ddum,ddum,error);
    if(error!=0) {
        record(std::cout,"The following ERROR is detected:",error);
        std::cin.get();
        phase=-1;
        solve_phase(pt,maxfct,mnum,mtype,phase,n,ddum,idum,idum,idum,nrhs,iparm,msglvl,ddum,ddum,error1);
        throw std::runtime_error("STOP: F_mt2d_fw.f90:149");
    }

    iparm(8)=2;
    phase=33;
    solve_phase(pt,maxfct,mnum,mtype,phase,n,csr_value_TM,csr_row,csr_col,idum,nrhs,iparm,msglvl,boundary_u_TM,solution_u_TM,error);
    if(error!=0) {
        record(std::cout,"The following ERROR is detected:",error);
        std::cin.get();
        phase=-1;
        solve_phase(pt,maxfct,mnum,mtype,phase,n,ddum,idum,idum,idum,nrhs,iparm,msglvl,ddum,ddum,error1);
        throw std::runtime_error("STOP: F_mt2d_fw.f90:161");
    }

    phase=-1;
    solve_phase(pt,maxfct,mnum,mtype,phase,n,ddum,idum,idum,idum,nrhs,iparm,msglvl,ddum,ddum,error1);
    boundary_u_TM.release();
    iparm.release();
    pt.release();
    return;
}

} // namespace mt2d_fw1
