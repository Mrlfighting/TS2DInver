#pragma once
#include "runtime.h"

namespace matrix_csr1 {
inline int size_csr_value{};
inline int size_csr_row{};
inline f90::I csr_row;
inline f90::I csr_col;
inline f90::C csr_value_TE;
inline f90::C csr_value_TM;
void matrix_change(int matrix0_row, int matrix0_col, f90::I& matrix0, int matrix1_row, int& size_csr_value, f90::C& csr_value_TE, f90::C& csr_value_TM, f90::I& csr_row, f90::I& csr_col);
}
