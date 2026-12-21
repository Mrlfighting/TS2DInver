#pragma once
#include "runtime.h"

namespace postprocess1 {
inline f90::R res_surface_TE;
inline f90::R pha_surface_TE;
inline f90::R res_surface_TM;
inline f90::R pha_surface_TM;
inline f90::C solution_u_TE_H;
inline f90::C solution_u_TM_E;
void postprocess(double freq, f90::C& solution_u_TE, f90::C& solution_u_TM);
}
