// F_element_analysis.f90 — original procedure order and one-based indices.
#include "F_element_analysis.h"
#include "mesh_info.h"

using namespace f90;
using namespace constant1;
using namespace mesh_info1;

namespace element_analysis1 {

// 由三个顶点的坐标和有向面积得到 3×3 梯度矩阵。局部行列按三角形顶点编号排列。
// F_element_analysis.f90:10
void K1E33(int element, f90::R& K1E) {
    double a1{};
    double a2{};
    double a3{};
    double b1{};
    double b2{};
    double b3{};
    double area{};

    K1E=0.0;
    a1=FWD_node_XY(FWD_element_node(element,2),2)-FWD_node_XY(FWD_element_node(element,3),2);
    a2=FWD_node_XY(FWD_element_node(element,3),2)-FWD_node_XY(FWD_element_node(element,1),2);
    a3=FWD_node_XY(FWD_element_node(element,1),2)-FWD_node_XY(FWD_element_node(element,2),2);
    b1=FWD_node_XY(FWD_element_node(element,3),1)-FWD_node_XY(FWD_element_node(element,2),1);
    b2=FWD_node_XY(FWD_element_node(element,1),1)-FWD_node_XY(FWD_element_node(element,3),1);
    b3=FWD_node_XY(FWD_element_node(element,2),1)-FWD_node_XY(FWD_element_node(element,1),1);
    area=0.5*(a1*b2-a2*b1);
    K1E(1,1)=(a1*a1+b1*b1)/(4*area);
    K1E(2,1)=(a2*a1+b2*b1)/(4*area);
    K1E(2,2)=(a2*a2+b2*b2)/(4*area);
    K1E(3,1)=(a1*a3+b1*b3)/(4*area);
    K1E(3,2)=(a2*a3+b2*b3)/(4*area);
    K1E(3,3)=(a3*a3+b3*b3)/(4*area);
    K1E(1,2)=K1E(2,1);
    K1E(1,3)=K1E(3,1);
    K1E(2,3)=K1E(3,2);
    return;
}

// 同一单元的质量矩阵。对角元为面积的 1/6，非对角元为 1/12，供系统装配和偏导计算共用。
// F_element_analysis.f90:39
void K2E33(int element, f90::R& K2E) {
    double a1{};
    double a2{};
    double b1{};
    double b2{};
    double area{};

    K2E=0.0;
    a1=FWD_node_XY(FWD_element_node(element,2),2)-FWD_node_XY(FWD_element_node(element,3),2);
    a2=FWD_node_XY(FWD_element_node(element,3),2)-FWD_node_XY(FWD_element_node(element,1),2);
    b1=FWD_node_XY(FWD_element_node(element,3),1)-FWD_node_XY(FWD_element_node(element,2),1);
    b2=FWD_node_XY(FWD_element_node(element,1),1)-FWD_node_XY(FWD_element_node(element,3),1);
    area=0.5*(a1*b2-a2*b1);
    K2E(1,1)=area/6.0;
    K2E(2,1)=area/12.0;
    K2E(2,2)=area/6.0;
    K2E(3,1)=area/12.0;
    K2E(3,2)=area/12.0;
    K2E(3,3)=area/6.0;
    K2E(1,2)=K2E(2,1);
    K2E(1,3)=K2E(3,1);
    K2E(2,3)=K2E(3,2);
    return;
}

} // namespace element_analysis1
