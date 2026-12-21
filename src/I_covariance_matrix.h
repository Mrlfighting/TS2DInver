#pragma once
#include "runtime.h"

namespace covariance_matrix1 {
inline f90::R Wd;
inline f90::R Cd;
inline f90::R Cm;
void data_covariance(int number_obsdata, f90::R& Cd);
void model_covariance(int INV_number_element, f90::R& Cm);
}
