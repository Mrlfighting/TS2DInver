#pragma once
#include "runtime.h"

namespace mt2d_fw1 {
inline f90::C solution_u_TE;
inline f90::C solution_u_TM;
void MT_FW(double freq, f90::C& solution_u_TE, f90::C& solution_u_TM);
}
