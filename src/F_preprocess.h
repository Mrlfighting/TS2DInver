#pragma once
#include "runtime.h"

namespace preprocess1 {
inline int number_left{};
inline int number_right{};
inline int number_surface{};
inline int number_bottom{};
inline f90::I boundary_left_node;
inline f90::I boundary_right_node;
inline f90::I boundary_surface_node;
inline f90::I boundary_bottom_node;
inline f90::I boundary_left_element;
inline f90::I boundary_right_element;
inline int surface_node_number{};
inline f90::I surface_node;
inline f90::I surface_node_element;
inline f90::I node_partial;
void preprocess_for_BC(f90::I& boundary_left_node, f90::I& boundary_right_node, f90::I& boundary_surface_node, f90::I& boundary_bottom_node, f90::I& boundary_left_element, f90::I& boundary_right_element);
void preprocess_for_surface(int& surface_node_number, f90::I& surface_node, f90::I& surface_node_element, f90::I& node_partial);
}
