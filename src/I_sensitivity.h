#pragma once
#include "runtime.h"

namespace sensitivity1 {
inline f90::R sensitivity;
inline f90::R sensitivity_TE;
inline f90::R sensitivity_TM;
inline f90::R sensitivity_TEM;
void Jacobian_TE(int iter_time, double& lmd, f90::R& sensitivity_TE);
void Jacobian_TM(int iter_time, double& lmd, f90::R& sensitivity_TM);
void Jacobian_TEM(int iter_time, double& lmd, f90::R& sensitivity_TEM);
}
