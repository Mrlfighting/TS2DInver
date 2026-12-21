#pragma once
#include "runtime.h"

namespace boundary1 {
inline f90::C boundary_u_TE;
inline f90::C boundary_u_TM;
inline std::string flag_method{};
void boundary(double freq, f90::C& boundary_u_TE, f90::C& boundary_u_TM, f90::C& csr_value_TE, f90::C& csr_value_TM);
void MT_layered_potential_TE(int number_layer, double freq, f90::R& res, f90::R& hei, f90::R& permit, f90::C& potential_TE);
void MT_layered_potential_TM(int number_layer, double freq, f90::R& res, f90::R& hei, f90::R& permit, f90::C& potential_TM);
void RMT_layered_potential_TE(int dis_current, int number_layer, double freq, f90::R& res, f90::R& hei, f90::R& permit, f90::C& potential_TE);
void RMT_layered_potential_TM(int dis_current, int number_layer, double freq, f90::R& res, f90::R& hei, f90::R& permit, f90::C& potential_TM);
}
