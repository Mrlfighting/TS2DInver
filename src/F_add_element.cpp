// F_add_element.f90 — original procedure order and one-based indices.
#include "F_add_element.h"
#include "mesh_info.h"
#include "F_matrix_csr.h"
#include "F_element_analysis.h"

using namespace f90;
using namespace constant1;
using namespace mesh_info1;
using namespace matrix_csr1;
using namespace element_analysis1;

namespace add_element1 {

// F_add_element.f90:12
void system_matrix(double freq, f90::C& csr_value_TE, f90::C& csr_value_TM, f90::I& csr_row, f90::I& csr_col) {
    int i{};
    int m{};
    int n{};
    int k{};
    double omg{};
    f90::Z tao_TE{};
    f90::Z lmd_TE{};
    f90::Z tao_TM{};
    f90::Z lmd_TM{};
    f90::R k1e(3,3);
    f90::R k2e(3,3);

    omg=2*pi*freq;
    csr_value_TE=Z(0.0,0.0);
    csr_value_TM=Z(0.0,0.0);
    for(i=1; i<=FWD_number_element; ++i) {
        tao_TE=Z(0.0,-1.0*omg*miu);
        if(displacement_currents==0) {
            lmd_TE=Z(1.0/FWD_element_attribute(i,1),0.0);
        } else if(displacement_currents==1) {
            lmd_TE=Z(1.0/FWD_element_attribute(i,1),omg*FWD_element_attribute(i,2));
        }
        if(displacement_currents==0) {
            tao_TM=Z(1.0/FWD_element_attribute(i,1),0.0);
        } else if(displacement_currents==1) {
            tao_TM=Z(1.0/FWD_element_attribute(i,1),omg*FWD_element_attribute(i,2));
        }
        lmd_TM=Z(0.0,-1.0*omg*miu);
        K1E33(i,k1e);
        K2E33(i,k2e);
        for(m=1; m<=3; ++m) {
            for(n=m; n<=3; ++n) {
                if(FWD_element_node(i,m)<=FWD_element_node(i,n)) {
                    for(k=csr_row(FWD_element_node(i,m)); k<=csr_row(FWD_element_node(i,m)+1)-1; ++k) {
                        if(FWD_element_node(i,n)==csr_col(k)) {
                            csr_value_TE(k)=csr_value_TE(k)+k1e(m,n)/tao_TE-k2e(m,n)*lmd_TE;
                            csr_value_TM(k)=csr_value_TM(k)+k1e(m,n)/tao_TM-k2e(m,n)*lmd_TM;
                            break;
                        }
                    }
                } else {
                    for(k=csr_row(FWD_element_node(i,n)); k<=csr_row(FWD_element_node(i,n)+1)-1; ++k) {
                        if(FWD_element_node(i,m)==csr_col(k)) {
                            csr_value_TE(k)=csr_value_TE(k)+k1e(m,n)/tao_TE-k2e(m,n)*lmd_TE;
                            csr_value_TM(k)=csr_value_TM(k)+k1e(m,n)/tao_TM-k2e(m,n)*lmd_TM;
                            break;
                        }
                    }
                }
            }
        }
    }

    return;
}

} // namespace add_element1
