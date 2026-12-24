// F_boundary.f90 — original procedure order and one-based indices.
#include "F_boundary.h"
#include "mesh_info.h"
#include "F_add_element.h"
#include "F_matrix_csr.h"
#include "F_element_analysis.h"
#include "F_preprocess.h"

using namespace f90;
using namespace constant1;
using namespace mesh_info1;
using namespace add_element1;
using namespace matrix_csr1;
using namespace element_analysis1;
using namespace preprocess1;

namespace boundary1 {

// 按左、顶、右、底的原顺序设置边界场，并用惩罚系数同时修改系统对角项与右端项。
// F_boundary.f90:14
void boundary(double freq, f90::C& boundary_u_TE, f90::C& boundary_u_TM, f90::C& csr_value_TE, f90::C& csr_value_TM) {
    int i{};
    f90::R res;
    f90::R hei;
    f90::R permit;
    f90::C potential_TE;
    f90::C potential_TM;

    boundary_u_TE.allocate(FWD_number_node);
    boundary_u_TM.allocate(FWD_number_node);
    boundary_u_TE=Z(0.0,0.0);
    boundary_u_TM=Z(0.0,0.0);
    res.allocate(number_left);
    hei.allocate(number_left);
    permit.allocate(number_left);
    potential_TE.allocate(number_left);
    potential_TM.allocate(number_left);
    res=0.0;
    hei=0.0;
    permit=0.0;
    potential_TE=0.0;
    potential_TM=0.0;
    if(flag_method=="MT") {
        for(i=1; i<=number_left; ++i) {
            hei(i)=std::abs(FWD_node_XY(boundary_left_node(i),2)-top);
        }
    } else if(flag_method=="RMT") {
        for(i=2; i<=number_left; ++i) {
            hei(i)=std::abs(FWD_node_XY(boundary_left_node(i),2)-FWD_node_XY(boundary_left_node(i-1),2));
        }
    }

    for(i=1; i<=number_left-1; ++i) {
        res(i)=FWD_element_attribute(boundary_left_element(i),1);
        permit(i)=FWD_element_attribute(boundary_left_element(i),2);
    }

    res(number_left)=FWD_element_attribute(boundary_left_element(number_left-1),1);
    permit(number_left)=FWD_element_attribute(boundary_left_element(number_left-1),2);
    if(flag_method=="MT") {
        MT_layered_potential_TE(number_left,freq,res,hei,permit,potential_TE);
        MT_layered_potential_TM(number_left,freq,res,hei,permit,potential_TM);
    } else if(flag_method=="RMT") {
        RMT_layered_potential_TE(displacement_currents,number_left,freq,res,hei,permit,potential_TE);
        RMT_layered_potential_TM(displacement_currents,number_left,freq,res,hei,permit,potential_TM);
    }

    for(i=1; i<=number_left; ++i) {
        boundary_u_TE(boundary_left_node(i))=potential_TE(i);
        boundary_u_TM(boundary_left_node(i))=potential_TM(i);
    }

    for(i=1; i<=number_surface; ++i) {
        boundary_u_TE(boundary_surface_node(i))=Z(1.0,0.0);
        boundary_u_TM(boundary_surface_node(i))=Z(1.0,0.0);
    }

    res.release();
    hei.release();
    permit.release();
    potential_TE.release();
    potential_TM.release();
    res.allocate(number_right);
    hei.allocate(number_right);
    permit.allocate(number_right);
    potential_TE.allocate(number_right);
    potential_TM.allocate(number_right);
    res=0.0;
    hei=0.0;
    permit=0.0;
    potential_TE=0.0;
    potential_TM=0.0;
    if(flag_method=="MT") {
        for(i=1; i<=number_right; ++i) {
            hei(i)=std::abs(FWD_node_XY(boundary_right_node(i),2)-top);
        }
    } else if(flag_method=="RMT") {
        for(i=2; i<=number_right; ++i) {
            hei(i)=std::abs(FWD_node_XY(boundary_right_node(i),2)-FWD_node_XY(boundary_right_node(i-1),2));
        }
    }

    for(i=1; i<=number_right-1; ++i) {
        res(i)=FWD_element_attribute(boundary_right_element(i),1);
        permit(i)=FWD_element_attribute(boundary_right_element(i),2);
    }

    res(number_right)=FWD_element_attribute(boundary_right_element(number_right-1),1);
    permit(number_right)=FWD_element_attribute(boundary_right_element(number_right-1),2);
    if(flag_method=="MT") {
        MT_layered_potential_TE(number_right,freq,res,hei,permit,potential_TE);
        MT_layered_potential_TM(number_right,freq,res,hei,permit,potential_TM);
    } else if(flag_method=="RMT") {
        RMT_layered_potential_TE(displacement_currents,number_right,freq,res,hei,permit,potential_TE);
        RMT_layered_potential_TM(displacement_currents,number_right,freq,res,hei,permit,potential_TM);
    }

    for(i=1; i<=number_right; ++i) {
        boundary_u_TE(boundary_right_node(i))=potential_TE(i);
        boundary_u_TM(boundary_right_node(i))=potential_TM(i);
    }

    for(i=1; i<=number_bottom; ++i) {
        boundary_u_TE(boundary_bottom_node(i))=potential_TE(number_right);
        boundary_u_TM(boundary_bottom_node(i))=potential_TM(number_right);
    }

    res.release();
    hei.release();
    permit.release();
    potential_TE.release();
    potential_TM.release();
    for(i=2; i<=number_left-1; ++i) {
        boundary_u_TE(boundary_left_node(i))=boundary_u_TE(boundary_left_node(i))*csr_value_TE(csr_row(boundary_left_node(i)))*double(1.0e10f);
        csr_value_TE(csr_row(boundary_left_node(i)))=csr_value_TE(csr_row(boundary_left_node(i)))*double(1.0e10f);
        boundary_u_TM(boundary_left_node(i))=boundary_u_TM(boundary_left_node(i))*csr_value_TM(csr_row(boundary_left_node(i)))*double(1.0e10f);
        csr_value_TM(csr_row(boundary_left_node(i)))=csr_value_TM(csr_row(boundary_left_node(i)))*double(1.0e10f);
    }

    for(i=2; i<=number_right-1; ++i) {
        boundary_u_TE(boundary_right_node(i))=boundary_u_TE(boundary_right_node(i))*csr_value_TE(csr_row(boundary_right_node(i)))*double(1.0e10f);
        csr_value_TE(csr_row(boundary_right_node(i)))=csr_value_TE(csr_row(boundary_right_node(i)))*double(1.0e10f);
        boundary_u_TM(boundary_right_node(i))=boundary_u_TM(boundary_right_node(i))*csr_value_TM(csr_row(boundary_right_node(i)))*double(1.0e10f);
        csr_value_TM(csr_row(boundary_right_node(i)))=csr_value_TM(csr_row(boundary_right_node(i)))*double(1.0e10f);
    }

    for(i=1; i<=number_surface; ++i) {
        boundary_u_TE(boundary_surface_node(i))=boundary_u_TE(boundary_surface_node(i))*csr_value_TE(csr_row(boundary_surface_node(i)))*double(1.0e10f);
        csr_value_TE(csr_row(boundary_surface_node(i)))=csr_value_TE(csr_row(boundary_surface_node(i)))*double(1.0e10f);
        boundary_u_TM(boundary_surface_node(i))=boundary_u_TM(boundary_surface_node(i))*csr_value_TM(csr_row(boundary_surface_node(i)))*double(1.0e10f);
        csr_value_TM(csr_row(boundary_surface_node(i)))=csr_value_TM(csr_row(boundary_surface_node(i)))*double(1.0e10f);
    }

    for(i=1; i<=number_bottom; ++i) {
        boundary_u_TE(boundary_bottom_node(i))=boundary_u_TE(boundary_bottom_node(i))*csr_value_TE(csr_row(boundary_bottom_node(i)))*double(1.0e10f);
        csr_value_TE(csr_row(boundary_bottom_node(i)))=csr_value_TE(csr_row(boundary_bottom_node(i)))*double(1.0e10f);
        boundary_u_TM(boundary_bottom_node(i))=boundary_u_TM(boundary_bottom_node(i))*csr_value_TM(csr_row(boundary_bottom_node(i)))*double(1.0e10f);
        csr_value_TM(csr_row(boundary_bottom_node(i)))=csr_value_TM(csr_row(boundary_bottom_node(i)))*double(1.0e10f);
    }

    return;
}

// MT 的 TE 分层边界解。由层厚和复波数构造传递矩阵，反向递推并归一化电场。
// F_boundary.f90:164
void MT_layered_potential_TE(int number_layer, double freq, f90::R& res, f90::R& hei, f90::R& permit, f90::C& potential_TE) {
    int i{};
    int number_layer_temp{};
    double sgm{};
    double omg{};
    double eps{};
    f90::C wavenumber(number_layer+1);
    f90::C TT_ALL(2,2);
    f90::C TT;
    f90::Z A0{};
    f90::Z B0{};
    f90::Z A1{};
    f90::Z B1{};

    TT_ALL=0.0;
    potential_TE=0.0;
    wavenumber=0.0;
    omg=2*pi*freq;
    for(i=1; i<=number_layer+1; ++i) {
        if(i==1) {
            eps=epsilon0;
            wavenumber(i)=std::sqrt(Z(square((omg))*miu*eps,0.0));
        } else {
            sgm=1.0/res(i-1);
            eps=permit(i-1);
            wavenumber(i)=std::sqrt(Z(square((omg))*miu*eps,-1.0*omg*miu*sgm));
        }
    }

    for(i=1; i<=number_layer; ++i) {
        potential_TE(i)=std::exp(-1.0*wavenumber(i)*hei(i));
    }

    for(i=1; i<=number_layer; ++i) {
        if(potential_TE(i)==0.0) {
            number_layer_temp=i-1;
            break;
        } else {
            number_layer_temp=number_layer;
        }
    }

    TT.allocate(number_layer_temp,2,2);
    TT=0.0;
    TT(1,1,1)=0.5*(wavenumber(1)+wavenumber(2))/wavenumber(1);
    TT(1,1,2)=0.5*(wavenumber(1)-wavenumber(2))/wavenumber(1);
    TT(1,2,1)=0.5*(wavenumber(1)-wavenumber(2))/wavenumber(1);
    TT(1,2,2)=0.5*(wavenumber(1)+wavenumber(2))/wavenumber(1);
    for(i=2; i<=number_layer_temp; ++i) {
        TT(i,1,1)=0.5*(wavenumber(i)+wavenumber(i+1))*std::exp( Z(0.0,1.0)*wavenumber(i)*(hei(i)-hei(i-1)) )/wavenumber(i);
        TT(i,1,2)=0.5*(wavenumber(i)-wavenumber(i+1))*std::exp( Z(0.0,1.0)*wavenumber(i)*(hei(i)-hei(i-1)) )/wavenumber(i);
        TT(i,2,1)=0.5*(wavenumber(i)-wavenumber(i+1))*std::exp( Z(0.0,-1.0)*wavenumber(i)*(hei(i)-hei(i-1)) )/wavenumber(i);
        TT(i,2,2)=0.5*(wavenumber(i)+wavenumber(i+1))*std::exp( Z(0.0,-1.0)*wavenumber(i)*(hei(i)-hei(i-1)) )/wavenumber(i);
    }

    for(int r=1;r<=2;r++) for(int c=1;c<=2;c++) TT_ALL(r,c)=TT(1,r,c);
    for(i=2; i<=number_layer_temp-2; ++i) {
        C product(2,2);
        for(int r=1;r<=2;r++) for(int c=1;c<=2;c++)
            product(r,c)=TT_ALL(r,1)*TT(i,1,c)+TT_ALL(r,2)*TT(i,2,c);
        TT_ALL=product;
    }

    A0=TT_ALL(1,1)/(TT_ALL(2,1)+TT_ALL(1,1));
    B0=TT_ALL(2,1)/(TT_ALL(2,1)+TT_ALL(1,1));
    potential_TE(1)=A0+B0;
    A1=1.0/(TT_ALL(2,1)+TT_ALL(1,1));
    potential_TE(number_layer_temp)=A1;
    B1=0.0;
    for(i=number_layer_temp; i>=2; --i) {
        A0=TT(i,1,1)*A1+TT(i,1,2)*B1;
        B0=TT(i,2,1)*A1+TT(i,2,2)*B1;
        potential_TE(i-1)=A0+B0;
        A1=A0;
        B1=B0;
    }

    TT.release();
    for(i=number_layer_temp; i>=1; --i) {
        potential_TE(i)=potential_TE(i)/potential_TE(1);
    }

    return;
}

// MT 的 TM 分层边界解。保留两处截断判定及矩阵累乘次序，返回分层磁场。
// F_boundary.f90:255
void MT_layered_potential_TM(int number_layer, double freq, f90::R& res, f90::R& hei, f90::R& permit, f90::C& potential_TM) {
    int i{};
    int number_layer_temp{};
    int number_layer_temp2{};
    double sgm{};
    double omg{};
    double eps{};
    double temp{};
    f90::Z LL{};
    f90::Z LL1{};
    f90::Z LL2{};
    f90::C TT_ALL(2,2);
    f90::C wavenumber(number_layer+1);
    f90::C TT;
    f90::Z A0{};
    f90::Z B0{};
    f90::Z A1{};
    f90::Z B1{};

    TT_ALL=0.0;
    potential_TM=0.0;
    wavenumber=0.0;
    omg=2*pi*freq;
    for(i=1; i<=number_layer+1; ++i) {
        if(i==1) {
            eps=epsilon0;
            wavenumber(i)=std::sqrt(Z(square((omg))*miu*eps,0.0));
        } else {
            sgm=1.0/res(i-1);
            eps=permit(i-1);
            wavenumber(i)=std::sqrt(Z(square((omg))*miu*eps,-1.0*omg*miu*sgm));
        }
    }

    for(i=2; i<=number_layer; ++i) {
        LL=wavenumber(i)*(hei(i)-hei(i-1));
        if(std::real(LL)>300 || std::imag(LL)>300) {
            number_layer_temp=i-1;
            break;
        } else {
            number_layer_temp=i;
        }
    }

    TT.allocate(number_layer_temp,2,2);
    TT=0.0;
    LL1=double(1.0E-10f)+Z(0.0,omg*epsilon0);
    LL2=1.0/res(1)+Z(0.0,omg*epsilon0);
    TT(1,1,1)=0.5*(wavenumber(1)*LL2+wavenumber(2)*LL1)/(wavenumber(1)*LL2);
    TT(1,1,2)=0.5*(wavenumber(1)*LL2-wavenumber(2)*LL1)/(wavenumber(1)*LL2);
    TT(1,2,1)=0.5*(wavenumber(1)*LL2-wavenumber(2)*LL1)/(wavenumber(1)*LL2);
    TT(1,2,2)=0.5*(wavenumber(1)*LL2+wavenumber(2)*LL1)/(wavenumber(1)*LL2);
    for(i=2; i<=number_layer_temp; ++i) {
        LL1=1.0/res(i-1)+Z(0.0,omg*epsilon0);
        LL2=1.0/res(i)+Z(0.0,omg*epsilon0);
        LL=wavenumber(i)*(hei(i)-hei(i-1));
        TT(i,1,1)=0.5*(wavenumber(i)*LL2+wavenumber(i+1)*LL1)*std::exp( Z(0.0,1.0)*LL )/(wavenumber(i)*LL2);
        TT(i,1,2)=0.5*(wavenumber(i)*LL2-wavenumber(i+1)*LL1)*std::exp( Z(0.0,1.0)*LL )/(wavenumber(i)*LL2);
        TT(i,2,1)=0.5*(wavenumber(i)*LL2-wavenumber(i+1)*LL1)*std::exp( Z(0.0,-1.0)*LL )/(wavenumber(i)*LL2);
        TT(i,2,2)=0.5*(wavenumber(i)*LL2+wavenumber(i+1)*LL1)*std::exp( Z(0.0,-1.0)*LL )/(wavenumber(i)*LL2);
    }

    for(int r=1;r<=2;r++) for(int c=1;c<=2;c++) TT_ALL(r,c)=TT(1,r,c);
    temp=std::exp(300.0);
    for(i=2; i<=number_layer_temp; ++i) {
        C product(2,2);
        for(int r=1;r<=2;r++) for(int c=1;c<=2;c++)
            product(r,c)=TT_ALL(r,1)*TT(i,1,c)+TT_ALL(r,2)*TT(i,2,c);
        TT_ALL=product;
        if(std::real(TT_ALL(1,1))>temp || std::real(TT_ALL(1,2))>temp || std::real(TT_ALL(2,1))>temp || std::real(TT_ALL(2,2))>temp || std::imag(TT_ALL(1,1))>temp || std::imag(TT_ALL(1,2))>temp || std::imag(TT_ALL(2,1))>temp || std::imag(TT_ALL(2,2))>temp) {
            number_layer_temp2=i-1;
            break;
        } else {
            number_layer_temp2=i;
        }
    }

    for(int r=1;r<=2;r++) for(int c=1;c<=2;c++) TT_ALL(r,c)=TT(1,r,c);
    for(i=2; i<=number_layer_temp2; ++i) {
        C product(2,2);
        for(int r=1;r<=2;r++) for(int c=1;c<=2;c++)
            product(r,c)=TT_ALL(r,1)*TT(i,1,c)+TT_ALL(r,2)*TT(i,2,c);
        TT_ALL=product;
    }

    A0=TT_ALL(1,1)/(TT_ALL(2,1)+TT_ALL(1,1));
    B0=1.0-A0;
    potential_TM(1)=A0+B0;
    A1=1.0/(TT_ALL(2,1)+TT_ALL(1,1));
    B1=0.0;
    potential_TM(number_layer_temp2)=A1;
    for(i=number_layer_temp2; i>=2; --i) {
        A0=TT(i,1,1)*A1+TT(i,1,2)*B1;
        B0=TT(i,2,1)*A1+TT(i,2,2)*B1;
        potential_TM(i-1)=A0+B0;
        A1=A0;
        B1=B0;
    }

    for(i=number_layer_temp2; i>=1; --i) {
        potential_TM(i)=potential_TM(i)/potential_TM(1);
    }

    TT.release();
    return;
}

// RMT 的 TE 分层边界解。按各段高度构造传递矩阵，位移电流开关决定介电项是否参与。
// F_boundary.f90:363
void RMT_layered_potential_TE(int dis_current, int number_layer, double freq, f90::R& res, f90::R& hei, f90::R& permit, f90::C& potential_TE) {
    int i{};
    double sgm{};
    double omg{};
    double eps{};
    f90::C wavenumber(number_layer+1);
    f90::C TT_ALL(2,2);
    f90::C TT;
    f90::Z A0{};
    f90::Z B0{};
    f90::Z A1{};
    f90::Z B1{};

    TT_ALL=0.0;
    potential_TE=0.0;
    wavenumber=0.0;
    omg=2*pi*freq;
    for(i=1; i<=number_layer+1; ++i) {
        if(i==1) {
            eps=epsilon0;
            wavenumber(i)=std::sqrt(Z(square((omg))*miu*eps,0.0));
        } else {
            sgm=1.0/res(i-1);
            eps=permit(i-1);
            if(dis_current==0) {
                wavenumber(i)=std::sqrt(Z(0.0,-1.0*omg*miu*sgm));
            } else if(dis_current==1) {
                wavenumber(i)=std::sqrt(Z(square((omg))*miu*eps,-1.0*omg*miu*sgm));
            }
        }
    }

    TT.allocate(number_layer,2,2);
    TT=0.0;
    for(i=1; i<=number_layer; ++i) {
        TT(i,1,1)=0.5*(1.0+wavenumber(i+1)/wavenumber(i))*std::exp(Z(0.0,-1.0)*wavenumber(i)*hei(i));
        TT(i,1,2)=0.5*(1.0-wavenumber(i+1)/wavenumber(i))*std::exp(Z(0.0,-1.0)*wavenumber(i)*hei(i));
        TT(i,2,1)=0.5*(1.0-wavenumber(i+1)/wavenumber(i))*std::exp(Z(0.0,1.0)*wavenumber(i)*hei(i));
        TT(i,2,2)=0.5*(1.0+wavenumber(i+1)/wavenumber(i))*std::exp(Z(0.0,1.0)*wavenumber(i)*hei(i));
    }

    for(int r=1;r<=2;r++) for(int c=1;c<=2;c++) TT_ALL(r,c)=TT(1,r,c);
    for(i=2; i<=number_layer; ++i) {
        C product(2,2);
        for(int r=1;r<=2;r++) for(int c=1;c<=2;c++)
            product(r,c)=TT_ALL(r,1)*TT(i,1,c)+TT_ALL(r,2)*TT(i,2,c);
        TT_ALL=product;
    }

    B1=1.0/(TT_ALL(2,2)+TT_ALL(1,2));
    A1=0.0;
    potential_TE(number_layer)=A1+B1;
    for(i=number_layer; i>=2; --i) {
        A0=TT(i,1,1)*A1+TT(i,1,2)*B1;
        B0=TT(i,2,1)*A1+TT(i,2,2)*B1;
        potential_TE(i-1)=A0+B0;
        A1=A0;
        B1=B0;
    }

    TT.release();
    return;
}

// RMT 的 TM 分层边界解。首层的 LL1、LL2 与后续层采用不同表达式，需分开处理。
// F_boundary.f90:431
void RMT_layered_potential_TM(int dis_current, int number_layer, double freq, f90::R& res, f90::R& hei, f90::R& permit, f90::C& potential_TM) {
    int i{};
    double sgm{};
    double omg{};
    double eps{};
    f90::Z LL1{};
    f90::Z LL2{};
    f90::C TT_ALL(2,2);
    f90::C wavenumber(number_layer+1);
    f90::C TT;
    f90::Z A0{};
    f90::Z B0{};
    f90::Z A1{};
    f90::Z B1{};

    TT_ALL=0.0;
    potential_TM=0.0;
    wavenumber=0.0;
    omg=2*pi*freq;
    for(i=1; i<=number_layer+1; ++i) {
        if(i==1) {
            eps=epsilon0;
            wavenumber(i)=std::sqrt(Z(square((omg))*miu*eps,0.0));
        } else {
            sgm=1.0/res(i-1);
            eps=permit(i-1);
            if(dis_current==0) {
                wavenumber(i)=std::sqrt(Z(0.0,-1.0*omg*miu*sgm));
            } else if(dis_current==1) {
                wavenumber(i)=std::sqrt(Z(square((omg))*miu*eps,-1.0*omg*miu*sgm));
            }
        }
    }

    TT.allocate(number_layer,2,2);
    TT=0.0;
    if(dis_current==0) {
        LL1=wavenumber(2)*Z(0.0,omg*epsilon0)*res(1)/wavenumber(1);
        TT(1,1,1)=0.5*(1.0-LL1)*std::exp( Z(0.0,-1.0)*wavenumber(1)*hei(1) );
        TT(1,1,2)=0.5*(1.0+LL1)*std::exp( Z(0.0,-1.0)*wavenumber(1)*hei(1) );
        TT(1,2,1)=0.5*(1.0+LL1)*std::exp( Z(0.0,1.0)*wavenumber(1)*hei(1) );
        TT(1,2,2)=0.5*(1.0-LL1)*std::exp( Z(0.0,1.0)*wavenumber(1)*hei(1) );
    } else if(dis_current==1) {
        LL1=Z(0.0,omg*epsilon0);
        LL2=1.0/res(1)+Z(0.0,omg*permit(1));
        TT(1,1,1)=0.5*(1.0+wavenumber(2)*LL1/(wavenumber(1)*LL2))*std::exp( Z(0.0,-1.0)*wavenumber(1)*hei(1) );
        TT(1,1,2)=0.5*(1.0-wavenumber(2)*LL1/(wavenumber(1)*LL2))*std::exp( Z(0.0,-1.0)*wavenumber(1)*hei(1) );
        TT(1,2,1)=0.5*(1.0-wavenumber(2)*LL1/(wavenumber(1)*LL2))*std::exp( Z(0.0,1.0)*wavenumber(1)*hei(1) );
        TT(1,2,2)=0.5*(1.0+wavenumber(2)*LL1/(wavenumber(1)*LL2))*std::exp( Z(0.0,1.0)*wavenumber(1)*hei(1) );
    }

    for(i=2; i<=number_layer; ++i) {
        if(dis_current==0) {
            LL1=1.0/res(i-1);
            LL2=1.0/res(i);
        } else if(dis_current==1) {
            LL1=1.0/res(i-1)+Z(0.0,omg*permit(i-1));
            LL2=1.0/res(i)+Z(0.0,omg*permit(i));
        }
        TT(i,1,1)=0.5*(1.0+wavenumber(i+1)*LL1/(wavenumber(i)*LL2))*std::exp(Z(0.0,-1.0)*wavenumber(i)*hei(i));
        TT(i,1,2)=0.5*(1.0-wavenumber(i+1)*LL1/(wavenumber(i)*LL2))*std::exp(Z(0.0,-1.0)*wavenumber(i)*hei(i));
        TT(i,2,1)=0.5*(1.0-wavenumber(i+1)*LL1/(wavenumber(i)*LL2))*std::exp(Z(0.0,1.0)*wavenumber(i)*hei(i));
        TT(i,2,2)=0.5*(1.0+wavenumber(i+1)*LL1/(wavenumber(i)*LL2))*std::exp(Z(0.0,1.0)*wavenumber(i)*hei(i));
    }

    for(int r=1;r<=2;r++) for(int c=1;c<=2;c++) TT_ALL(r,c)=TT(1,r,c);
    for(i=2; i<=number_layer; ++i) {
        C product(2,2);
        for(int r=1;r<=2;r++) for(int c=1;c<=2;c++)
            product(r,c)=TT_ALL(r,1)*TT(i,1,c)+TT_ALL(r,2)*TT(i,2,c);
        TT_ALL=product;
    }

    B1=1.0/(TT_ALL(2,2)+TT_ALL(1,2));
    A1=0.0;
    potential_TM(number_layer)=A1+B1;
    for(i=number_layer; i>=2; --i) {
        A0=TT(i,1,1)*A1+TT(i,1,2)*B1;
        B0=TT(i,2,1)*A1+TT(i,2,2)*B1;
        potential_TM(i-1)=A0+B0;
        A1=A0;
        B1=B0;
    }

    TT.release();
    return;
}

} // namespace boundary1
