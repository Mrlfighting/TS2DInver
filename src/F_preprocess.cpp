// F_preprocess.f90 — original procedure order and one-based indices.
#include "F_preprocess.h"
#include "mesh_info.h"

using namespace f90;
using namespace constant1;
using namespace mesh_info1;

namespace preprocess1 {

// 从正演节点中提取四条边界，按原顺序关联侧边单元。分层边界计算依赖节点与介质层的对应关系。
// F_preprocess.f90:15
void preprocess_for_BC(f90::I& boundary_left_node, f90::I& boundary_right_node, f90::I& boundary_surface_node, f90::I& boundary_bottom_node, f90::I& boundary_left_element, f90::I& boundary_right_element) {
    int i{};
    int j{};
    int m{};
    int n{};
    int k{};
    f90::R temp1(2);
    f90::R t(1);
    f90::R boundary_left_temp;
    f90::R boundary_right_temp;

    number_left=0;
    number_right=0;
    number_surface=0;
    number_bottom=0;
    for(i=1; i<=FWD_number_node; ++i) {
        if(std::abs(FWD_node_XY(i,1)-left)<double(0.0001f)) {
            number_left=number_left+1;
        }
        if(std::abs(FWD_node_XY(i,1)-right)<double(0.0001f)) {
            number_right=number_right+1;
        }
        if(std::abs(FWD_node_XY(i,2)-bottom)<double(0.0001f)) {
            number_bottom=number_bottom+1;
        }
    }

    for(i=1; i<=FWD_number_node; ++i) {
        if(std::abs(FWD_node_XY(i,2)-top)<double(0.0001f)) {
            number_surface=number_surface+1;
        }
    }

    boundary_left_node.allocate(number_left);
    boundary_right_node.allocate(number_right);
    boundary_surface_node.allocate(number_surface);
    boundary_bottom_node.allocate(number_bottom);
    boundary_left_node=0;
    boundary_right_node=0;
    boundary_surface_node=0;
    boundary_bottom_node=0;
    i=1;
    j=1;
    m=1;
    n=1;
    for(k=1; k<=FWD_number_node; ++k) {
        if(std::abs(FWD_node_XY(k,1)-left)<double(0.0001f)) {
            boundary_left_node(i)=k;
            i=i+1;
        }
        if(std::abs(FWD_node_XY(k,1)-right)<double(0.0001f)) {
            boundary_right_node(j)=k;
            j=j+1;
        }
        if(std::abs(FWD_node_XY(k,2)-bottom)<double(0.0001f)) {
            boundary_bottom_node(n)=k;
            n=n+1;
        }
        if(std::abs(FWD_node_XY(k,2)-top)<double(0.0001f)) {
            boundary_surface_node(m)=k;
            m=m+1;
        }
    }

    boundary_left_temp.allocate(number_left,2);
    boundary_right_temp.allocate(number_right,2);
    boundary_left_temp=0.0;
    boundary_right_temp=0.0;
    for(i=1; i<=number_left; ++i) {
        boundary_left_temp(i,1)=double(boundary_left_node(i));
        boundary_left_temp(i,2)=FWD_node_XY(boundary_left_node(i),2);
    }

    for(i=1; i<=number_right; ++i) {
        boundary_right_temp(i,1)=double(boundary_right_node(i));
        boundary_right_temp(i,2)=FWD_node_XY(boundary_right_node(i),2);
    }

    for(i=1; i<=number_left; ++i) {
        for(j=1;j<=2;++j) temp1(j)=boundary_left_temp(number_left-i+1,j);
        t(1)=1;
        for(j=2;j<=number_left-i+1;++j) if(boundary_left_temp(j,2)<boundary_left_temp(int(t(1)),2)) t(1)=j;
        for(j=1;j<=2;++j) boundary_left_temp(number_left-i+1,j)=boundary_left_temp(int(t(1)),j);
        for(j=1;j<=2;++j) boundary_left_temp(int(t(1)),j)=temp1(j);
    }

    for(i=1; i<=number_left; ++i) {
        boundary_left_node(i)=std::trunc(boundary_left_temp(i,1));
    }

    boundary_left_temp.release();
    for(i=1; i<=number_right; ++i) {
        for(j=1;j<=2;++j) temp1(j)=boundary_right_temp(number_right-i+1,j);
        t(1)=1;
        for(j=2;j<=number_right-i+1;++j) if(boundary_right_temp(j,2)<boundary_right_temp(int(t(1)),2)) t(1)=j;
        for(j=1;j<=2;++j) boundary_right_temp(number_right-i+1,j)=boundary_right_temp(int(t(1)),j);
        for(j=1;j<=2;++j) boundary_right_temp(int(t(1)),j)=temp1(j);
    }

    for(i=1;i<=number_right;++i) boundary_right_node(i)=int(std::trunc(boundary_right_temp(i,1)));
    boundary_right_temp.release();
    boundary_left_element.allocate(number_left-1);
    boundary_right_element.allocate(number_right-1);
    boundary_left_element=0;
    boundary_right_element=0;
    for(i=1; i<=number_left-1; ++i) {
        for(j=1; j<=FWD_number_element; ++j) {
            if( (boundary_left_node(i+1)==FWD_element_node(j,1)  ||  boundary_left_node(i+1)==FWD_element_node(j,2)  ||  boundary_left_node(i+1)==FWD_element_node(j,3) )  &&  (boundary_left_node(i)==FWD_element_node(j,1)  ||  boundary_left_node(i)==FWD_element_node(j,2)  ||  boundary_left_node(i)==FWD_element_node(j,3)) ) {
                boundary_left_element(i)=j;
            }
        }
    }

    for(i=1; i<=number_right-1; ++i) {
        for(j=1; j<=FWD_number_element; ++j) {
            if( (boundary_right_node(i+1)==FWD_element_node(j,1)  ||  boundary_right_node(i+1)==FWD_element_node(j,2)  ||  boundary_right_node(i+1)==FWD_element_node(j,3) )  &&  (boundary_right_node(i)==FWD_element_node(j,1)  ||  boundary_right_node(i)==FWD_element_node(j,2)  ||  boundary_right_node(i)==FWD_element_node(j,3)) ) {
                boundary_right_element(i)=j;
            }
        }
    }

    return;
}

// 用标记 99 和 999 配对测点及其下方辅助点。node_partial 每行四个节点的顺序决定垂向差分的符号。
// F_preprocess.f90:148
void preprocess_for_surface(int& surface_node_number, f90::I& surface_node, f90::I& surface_node_element, f90::I& node_partial) {
    int i{};
    int j{};
    int k{};
    int node_temp{};
    f90::I node_partial_temp;

    surface_node_number=0;
    for(i=1; i<=FWD_number_node; ++i) {
        if(FWD_node_attribute(i)==99) {
            surface_node_number=surface_node_number+1;
        }
    }

    surface_node.allocate(surface_node_number);
    surface_node=0;
    k=1;
    for(i=1; i<=FWD_number_node; ++i) {
        if(FWD_node_attribute(i)==99) {
            surface_node(k)=i;
            k=k+1;
        }
    }

    surface_node_element.allocate(surface_node_number);
    surface_node_element=0;
    for(i=1; i<=surface_node_number; ++i) {
        for(j=1; j<=FWD_number_element; ++j) {
            if((FWD_element_node(j,1)==surface_node(i)  ||  FWD_element_node(j,2)==surface_node(i)  ||  FWD_element_node(j,3)==surface_node(i))  &&  (FWD_element_attribute(j,1)<double(1.0e+10f)) ) {
                surface_node_element(i)=j;
                break;
            }
        }
    }

    node_partial_temp.allocate(surface_node_number*3);
    node_partial.allocate(surface_node_number,4);
    node_partial_temp=0;
    node_partial=0;
    for(i=1;i<=surface_node_number;++i) node_partial(i,1)=surface_node(i);
    k=1;
    for(i=1; i<=FWD_number_node; ++i) {
        if(FWD_node_attribute(i)==999) {
            node_partial_temp(k)=i;
            k=k+1;
        }
    }

    for(i=1; i<=surface_node_number; ++i) {
        k=2;
        for(j=1; j<=surface_node_number*3; ++j) {
            if(std::abs(FWD_node_XY(node_partial_temp(j),1)-FWD_node_XY(surface_node(i),1))<double(0.0001f)) {
                node_partial(i,k)=node_partial_temp(j);
                k=k+1;
            }
        }
    }

    for(i=1; i<=surface_node_number; ++i) {
        if(FWD_node_XY(node_partial(i,1),2)<FWD_node_XY(node_partial(i,2),2)) {
            node_temp=node_partial(i,1);
            node_partial(i,1)=node_partial(i,2);
            node_partial(i,2)=node_temp;
        }
        if(FWD_node_XY(node_partial(i,2),2)<FWD_node_XY(node_partial(i,3),2)) {
            node_temp=node_partial(i,2);
            node_partial(i,2)=node_partial(i,3);
            node_partial(i,3)=node_temp;
        }
        if(FWD_node_XY(node_partial(i,1),2)<FWD_node_XY(node_partial(i,3),2)) {
            node_temp=node_partial(i,1);
            node_partial(i,1)=node_partial(i,3);
            node_partial(i,3)=node_temp;
        }
    }

    node_partial_temp.release();
    return;
}

} // namespace preprocess1
