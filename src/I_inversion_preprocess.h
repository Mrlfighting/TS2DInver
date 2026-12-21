#pragma once
#include "runtime.h"

namespace inversion_preprocess1 {
inline int number_obsdata{};
inline f90::R r0_forward_res;
inline f90::R r0_forward_pha;
inline f90::R r0_obs_res;
inline f90::R r0_obs_pha;
inline int flag_res_pha{};
inline double RMS0{};
inline std::string flag_mode{};
void inversion_preprocess();
void NGRNS(double U, double G, double& R, int N, f90::R& A);
}
