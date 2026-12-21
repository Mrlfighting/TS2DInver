#pragma once
#include "runtime.h"

namespace inversion_equation1 {
inline f90::R delta_m;
inline double lmd{};
void Gauss_Newton(double& lmd, f90::R& sensitivity, f90::R& Cd, f90::R& Cm, f90::R& delta_m);
}
