#pragma once
#include "runtime.h"
#define MKL_Complex16 std::complex<double>
#include <mkl_pardiso.h>
#include <mkl_blas.h>
#include <mkl_cblas.h>
#include <mkl_lapack.h>
#include <mkl_service.h>

// 统一对接 oneMKL LP64。调用方负责矩阵维度、列主序和 PARDISO 句柄生命周期，索引与 MKL_INT 均为 32 位。
namespace f90 {
static_assert(sizeof(MKL_INT)==4);
inline void set_lp64() {
    if(mkl_set_interface_layer(MKL_INTERFACE_LP64)<0 ||
       mkl_set_threading_layer(MKL_THREADING_INTEL)<0)
        throw std::runtime_error("Intel MKL LP64 configuration failed");
}
inline void solve_phase(Handle& pt,int maxfct,int mnum,int mtype,int phase,int n,C& a,I& ia,I& ja,
                        I& perm,int nrhs,I& iparm,int msglvl,C& b,C& x,int& error) {
    pardiso(pt.data(),&maxfct,&mnum,&mtype,&phase,&n,a.data(),ia.data(),ja.data(),perm.data(),
            &nrhs,iparm.data(),&msglvl,b.data(),x.data(),&error);
}
inline void gemm(char ta,char tb,int m,int n,int k,double alpha,R& a,int lda,R& b,int ldb,double beta,R& c,int ldc) {
    DGEMM(&ta,&tb,&m,&n,&k,&alpha,a.data(),&lda,b.data(),&ldb,&beta,c.data(),&ldc);
}
inline void gemv(char t,int m,int n,double alpha,R& a,int lda,R& x,int incx,double beta,R& y,int incy) {
    DGEMV(&t,&m,&n,&alpha,a.data(),&lda,x.data(),&incx,&beta,y.data(),&incy);
}
inline void complex_gemv(char t,int m,int n,Z alpha,C& a,int lda,C& x,int incx,Z beta,C& y,int incy) {
    ZGEMV(&t,&m,&n,&alpha,a.data(),&lda,x.data(),&incx,&beta,y.data(),&incy);
}
// 灵敏度公式使用不取共轭的复数点积。ZDOTC 会改变结果。
inline Z dotu(int n,C& x,int incx,C& y,int incy) {
    Z result;
    cblas_zdotu_sub(n,x.data(),incx,y.data(),incy,&result);
    return result;
}
inline void gesvd(char ju,char jv,int m,int n,R& a,int lda,R& s,R& u,int ldu,R& vt,int ldvt,R& work,int lwork,int& info) {
    DGESVD(&ju,&jv,&m,&n,a.data(),&lda,s.data(),u.data(),&ldu,vt.data(),&ldvt,work.data(),&lwork,&info);
}
inline void sysv(char tri,int n,int nrhs,R& a,int lda,I& ipiv,R& b,int ldb,R& work,int lwork,int& info) {
    DSYSV(&tri,&n,&nrhs,a.data(),&lda,ipiv.data(),b.data(),&ldb,work.data(),&lwork,&info);
}
}
