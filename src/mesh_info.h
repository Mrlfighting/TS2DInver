#pragma once
#include "runtime.h"

namespace mesh_info1 {
inline int number_frequency{};
inline int displacement_currents{};
inline f90::R frequency;
inline int FWD_number_node{};
inline int FWD_number_element{};
inline int INV_number_node{};
inline int INV_number_element{};
inline int INV_number_neigh{};
inline int max_num_FWD{};
inline f90::R FWD_node_XY;
inline f90::R INV_node_XY;
inline f90::R FWD_element_attribute;
inline f90::R INV_element_attribute;
inline f90::I FWD_node_attribute;
inline f90::I INV_node_attribute;
inline f90::I FWD_element_node;
inline f90::I INV_element_node;
inline f90::I INV_element_neigh;
inline f90::I FWD_INV_element;
inline f90::I INV_FWD_element;
inline double left{};
inline double right{};
inline double bottom{};
inline double top{};
inline double center_x{};
inline double center_y{};
void mesh_info(bool forward_only=false);
}
