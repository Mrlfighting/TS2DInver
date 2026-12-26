// F_matrix_csr.f90 — original procedure order and one-based indices.
#include "F_matrix_csr.h"
#include "mesh_info.h"

using namespace f90;
using namespace constant1;
using namespace mesh_info1;

namespace matrix_csr1 {

// 从三角形连接表生成唯一的一基上三角 CSR 结构，TE 和 TM 共用行指针与列号。
// 此过程会就地排序传入的连接表。调用方应保留原局部顶点顺序，以便后续计算有向面积。
// F_matrix_csr.f90:24
void matrix_change(int matrix0_row, int matrix0_col, f90::I& matrix0, int matrix1_row, int& size_csr_value, f90::C& csr_value_TE, f90::C& csr_value_TM, f90::I& csr_row, f90::I& csr_col) {
    int i{};
    int j{};
    int m{};
    int n{};
    int k{};
    int temp1{};
    int max_1{};
    int max_2{};
    int matrix1_col{};
    f90::I temp2(matrix0_col);
    f90::I temp3(matrix0_col-1);
    f90::I t(1);
    f90::I matrix00(matrix0_row,matrix0_col-1);
    f90::I matrix1;

    for(i=1; i<=matrix0_row; ++i) {
        for(j=1; j<=matrix0_col-1; ++j) {
            temp1=matrix0(i,matrix0_col-j+1);
            int loc=1;
            for(int pos=2;pos<=matrix0_col-j+1;++pos) if(matrix0(i,pos)>matrix0(i,loc)) loc=pos;
            matrix0(i,matrix0_col-j+1)=matrix0(i,loc);
            loc=1;
            for(int pos=2;pos<=matrix0_col-j+1;++pos) if(matrix0(i,pos)>matrix0(i,loc)) loc=pos;
            matrix0(i,loc)=temp1;
        }
    }

    for(i=1; i<=matrix0_row; ++i) {
        for(j=1;j<=matrix0_col;++j) temp2(j)=matrix0(matrix0_row-i+1,j);
        t(1)=1;
        for(j=2;j<=matrix0_row-i+1;++j) if(matrix0(j,1)>matrix0(t(1),1)) t(1)=j;
        for(j=1;j<=matrix0_col;++j) matrix0(matrix0_row-i+1,j)=matrix0(t(1),j);
        for(j=1;j<=matrix0_col;++j) matrix0(t(1),j)=temp2(j);
    }

    for(i=1;i<=matrix0_row;++i) for(j=2;j<=matrix0_col;++j) matrix00(i,j-1)=matrix0(i,j);
    for(i=1; i<=matrix0_row; ++i) {
        for(j=1; j<=matrix0_col-2; ++j) {
            temp1=matrix00(i,matrix0_col-j);
            int loc=1;
            for(int pos=2;pos<=matrix0_col-j;++pos) if(matrix00(i,pos)>matrix00(i,loc)) loc=pos;
            matrix00(i,matrix0_col-j)=matrix00(i,loc);
            loc=1;
            for(int pos=2;pos<=matrix0_col-j;++pos) if(matrix00(i,pos)>matrix00(i,loc)) loc=pos;
            matrix00(i,loc)=temp1;
        }
    }

    for(i=1; i<=matrix0_row; ++i) {
        for(j=1;j<=matrix0_col-1;++j) temp3(j)=matrix00(matrix0_row-i+1,j);
        t(1)=1;
        for(j=2;j<=matrix0_row-i+1;++j) if(matrix00(j,1)>matrix00(t(1),1)) t(1)=j;
        for(j=1;j<=matrix0_col-1;++j) matrix00(matrix0_row-i+1,j)=matrix00(t(1),j);
        for(j=1;j<=matrix0_col-1;++j) matrix00(t(1),j)=temp3(j);
    }

    k=1;
    max_1=1;
    for(i=2; i<=matrix0_row; ++i) {
        if(matrix0(i,1)==matrix0(i-1,1)) {
            k=k+1;
        } else {
            k=1;
        }
        if(k>max_1) {
            max_1=k;
        }
    }

    matrix1_col=(matrix0_col-1)*max_1+1;
    k=1;
    max_2=1;
    for(i=2; i<=matrix0_row; ++i) {
        if(matrix00(i,1)==matrix00(i-1,1)) {
            k=k+1;
        } else {
            k=1;
        }
        if(k>max_2) {
            max_2=k;
        }
    }

    matrix1_col=matrix1_col+(matrix0_col-2)*max_2;
    matrix1.allocate(matrix1_row,matrix1_col);
    matrix1=0;
    k=2;
    for(i=1; i<=matrix0_row; ++i) {
        if(i>1 && matrix0(i,1)!=matrix0(i-1,1)) {
            k=2;
        }
        for(j=2; j<=matrix0_col; ++j) {
            matrix1(matrix0(i,1),k)=matrix0(i,j);
            k=k+1;
        }
    }

    for(i=1; i<=matrix1_row; ++i) {
        if(matrix1(i,2)==0) {
            for(j=1; j<=matrix0_row; ++j) {
                if(matrix0(j,2)==i) {
                    matrix1(i,2)=matrix0(j,3);
                    break;
                }
            }
        }
    }

    for(i=1; i<=matrix1_row; ++i) {
        matrix1(i,1)=i;
    }

    k=(matrix0_col-1)*max_1+2;
    for(i=1; i<=matrix0_row; ++i) {
        if(i>1 && matrix00(i,1)!=matrix00(i-1,1)) {
            k=(matrix0_col-1)*max_1+2;
        }
        matrix1(matrix00(i,1),k)=matrix00(i,2);
        k=k+1;
    }

    for(i=1; i<=matrix1_row; ++i) {
        for(j=2; j<=matrix1_col; ++j) {
            if(matrix1(i,j)!=0) {
                for(k=j+1; k<=matrix1_col; ++k) {
                    if(matrix1(i,j)==matrix1(i,k)) {
                        matrix1(i,k)=0;
                    }
                }
            }
        }
    }

    for(i=1; i<=matrix1_row; ++i) {
        for(j=1; j<=matrix1_col-1; ++j) {
            temp1=matrix1(i,matrix1_col-j+1);
            int loc=2;
            for(int pos=3;pos<=matrix1_col-j+1;++pos) if(matrix1(i,pos)>matrix1(i,loc)) loc=pos;
            matrix1(i,matrix1_col-j+1)=matrix1(i,loc);
            loc=2;
            for(int pos=3;pos<=matrix1_col-j+1;++pos) if(matrix1(i,pos)>matrix1(i,loc)) loc=pos;
            matrix1(i,loc)=temp1;
            temp1=0;
        }
    }

    size_csr_value=0;
    for(i=1; i<=matrix1_row; ++i) {
        for(j=1; j<=matrix1_col; ++j) {
            if(matrix1(i,j)!=0) {
                size_csr_value=size_csr_value+1;
            }
        }
    }

    size_csr_row=matrix1_row+1;
    csr_value_TE.allocate(size_csr_value);
    csr_value_TM.allocate(size_csr_value);
    csr_row.allocate(size_csr_row);
    csr_col.allocate(size_csr_value);
    csr_col=0;
    csr_row=0;
    csr_value_TE=0.0;
    csr_value_TM=0.0;
    m=0;
    n=1;
    k=1;
    for(i=1; i<=matrix1_row; ++i) {
        csr_row(i)=k;
        for(j=1; j<=matrix1_col; ++j) {
            if(matrix1(i,j)!=0) {
                csr_col(n)=matrix1(i,j);
                n=n+1;
                k=k+1;
            }
        }
    }

    csr_row(size_csr_row)=size_csr_value+1;
    matrix1.release();
    return;
}

} // namespace matrix_csr1
