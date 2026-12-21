#pragma once
#include "mesh_info.h"
#include "F_matrix_csr.h"
#include "F_preprocess.h"
#include "F_mt2d_fw.h"
#include "F_postprocess.h"
#include "F_boundary.h"
#include "I_inversion_preprocess.h"
#include "I_sensitivity.h"
#include "I_inversion_equation.h"
#include "I_covariance_matrix.h"
#include "mkl_adapter.h"
using namespace f90;
using namespace mesh_info1;
using namespace matrix_csr1;
using namespace preprocess1;
using namespace mt2d_fw1;
using namespace postprocess1;
using namespace boundary1;
using namespace inversion_preprocess1;
using namespace sensitivity1;
using namespace inversion_equation1;
using namespace covariance_matrix1;
using namespace std;
using V=vector<double>;
const string archive="../../TEM-14-20261218/";
void check(bool b,string msg){if(!b)throw runtime_error(msg);}
