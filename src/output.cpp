// output.f90 — original procedure order and one-based indices.
#include "output.h"
#include "mesh_info.h"
#include "I_covariance_matrix.h"
#include "I_inversion_preprocess.h"
#include "F_matrix_csr.h"
#include "F_add_element.h"
#include "F_element_analysis.h"
#include "F_mt2d_fw.h"
#include "F_boundary.h"
#include "F_preprocess.h"
#include "F_postprocess.h"

using namespace f90;
using namespace constant1;
using namespace mesh_info1;
using namespace covariance_matrix1;
using namespace inversion_preprocess1;
using namespace matrix_csr1;
using namespace add_element1;
using namespace element_analysis1;
using namespace mt2d_fw1;
using namespace boundary1;
using namespace preprocess1;
using namespace postprocess1;

namespace output1 {

// 可选诊断输出。追加 Cd 的前 number_obsdata 个对角元和完整 Cm，默认迭代流程未调用。
// output.f90:10
void output_CdCm() {
    int i{};
    int j{};

    auto file111=output("CdCm.txt",true);
    record(file111,"number of Cd",number_obsdata);
    for(i=1; i<=number_obsdata; ++i) {
        record(file111,Cd(i,i));
    }

    record(file111,"number of Cm",INV_number_element);
    for(i=1; i<=INV_number_element; ++i) {
        for(j=1;j<=INV_number_element;++j) file111<<" "<<Cm(i,j);
        file111<<"\n";
    }

    file111.close();
}

// 写出全网格 VTK 和绘图范围内的三份 DAT。坐标与电阻率必须按同一单元顺序输出，绘图程序按行配对。
// output.f90:25
void output_resistivity() {
    int i{};
    double res{};
    f90::I MATLAB_element;

    auto file61=output("output_resistivity.vtk",true);
    file61<<"# vtk DataFile Version 2.0"<<"\n";
    file61<<"Unstructured Grid Example"<<"\n";
    file61<<"ASCII"<<"\n";
    record(file61);
    file61<<"DATASET UNSTRUCTURED_GRID"<<"\n";
    record(file61,"POINTS",INV_number_node,"double");
    for(i=1; i<=INV_number_node; ++i) {
        record(file61,INV_node_XY(i,1),INV_node_XY(i,2),0);
    }

    record(file61);
    record(file61,"CELLS",INV_number_element,INV_number_element*3+INV_number_element);
    for(i=1; i<=INV_number_element; ++i) {
        record(file61,3,INV_element_node(i,1)-1,INV_element_node(i,2)-1,INV_element_node(i,3)-1);
    }

    record(file61);
    record(file61,"CELL_TYPES",INV_number_element);
    for(i=1; i<=INV_number_element; ++i) {
        record(file61,5);
    }

    record(file61);
    record(file61,"CELL_DATA",INV_number_element);
    file61<<"SCALARS output_res double 1"<<"\n";
    file61<<"LOOKUP_TABLE default"<<"\n";
    for(i=1; i<=INV_number_element; ++i) {
        res=INV_element_attribute(i,1);
        if(res>double(1.0e+10f)) {
            record(file61,1000);
        } else {
            record(file61,INV_element_attribute(i,1));
        }
    }

    file61.close();
    MATLAB_element.allocate(INV_number_element);
    MATLAB_element=0;
    for(i=1; i<=INV_number_element; ++i) {
        center_x=(INV_node_XY(INV_element_node(i,1),1)+INV_node_XY(INV_element_node(i,2),1)+INV_node_XY(INV_element_node(i,3),1))/3.0;
        center_y=(INV_node_XY(INV_element_node(i,1),2)+INV_node_XY(INV_element_node(i,2),2)+INV_node_XY(INV_element_node(i,3),2))/3.0;
        if(INV_element_attribute(i,1)<double(1.0e+10f)  &&  center_x<xmax  &&  center_x>xmin  &&  center_y>ymin) {
            MATLAB_element(i)=i;
        }
    }

    auto file62=output("x_INV_model.dat");
    for(i=1; i<=INV_number_element; ++i) {
        if(MATLAB_element(i)!=0) {
            record(file62,INV_node_XY(INV_element_node(i,1),1),INV_node_XY(INV_element_node(i,2),1),INV_node_XY(INV_element_node(i,3),1));
        }
    }

    file62.close();
    auto file63=output("y_INV_model.dat");
    for(i=1; i<=INV_number_element; ++i) {
        if(MATLAB_element(i)!=0) {
            record(file63,INV_node_XY(INV_element_node(i,1),2),INV_node_XY(INV_element_node(i,2),2),INV_node_XY(INV_element_node(i,3),2));
        }
    }

    file63.close();
    auto file64=output("color_INV_res.dat");
    for(i=1; i<=INV_number_element; ++i) {
        if(MATLAB_element(i)!=0) {
            record(file64,INV_element_attribute(i,1));
        }
    }

    file64.close();
    MATLAB_element.release();
}

} // namespace output1
