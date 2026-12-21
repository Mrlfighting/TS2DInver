#pragma once
#include "runtime.h"

namespace add_element1 {
void system_matrix(double freq, f90::C& csr_value_TE, f90::C& csr_value_TM, f90::I& csr_row, f90::I& csr_col);
}
