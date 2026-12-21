#pragma once
#include <cmath>

// constant.f90:3-9。无 kind 的实常量先按默认 REAL 舍入。
namespace constant1 {
using sp = double;
inline const sp pi = std::acos(-1.0);
inline const sp miu = 4*pi*1.0e-7f;
inline const sp epsilon0 = 1.0e-9f/(36*pi);
inline constexpr sp xmin = -1000, xmax = 1000, ymin = -1000;
static_assert(sizeof(sp)==8 && sizeof(int)==4 && sizeof(void*)==8);
}
