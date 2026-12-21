#pragma once
#include "runtime.h"

namespace element_partial1 {
inline f90::C csr_value_TE_partial(3,3);
inline f90::C csr_value_TM_partial(3,3);
void system_matrix_partial(int element, double freq);
}
