// iag.exe 的反演入口。预处理提供观测值、初始模型和首次预测，之后每轮重建权重及灵敏度。
// 命令行只设置循环次数。先更新反演单元电阻率，再映射到正演网格，重新计算响应并记录 RMS。
// main.f90 — original procedure order and one-based indices.
#include "mesh_info.h"
#include "F_matrix_csr.h"
#include "F_add_element.h"
#include "F_element_analysis.h"
#include "F_mt2d_fw.h"
#include "F_boundary.h"
#include "F_preprocess.h"
#include "F_postprocess.h"
#include "I_inversion_preprocess.h"
#include "I_covariance_matrix.h"
#include "I_sensitivity.h"
#include "I_element_partial.h"
#include "I_inversion_equation.h"
#include "output.h"
#include "mkl_adapter.h"
#include <charconv>
#include <string_view>

using namespace f90;
using namespace constant1;
using namespace mesh_info1;
using namespace matrix_csr1;
using namespace add_element1;
using namespace element_analysis1;
using namespace mt2d_fw1;
using namespace boundary1;
using namespace preprocess1;
using namespace postprocess1;
using namespace inversion_preprocess1;
using namespace covariance_matrix1;
using namespace sensitivity1;
using namespace element_partial1;
using namespace inversion_equation1;
using namespace output1;

// main.f90:1
int main(int argc,char** argv) try {
    int i{};
    int j{};
    double time_begain{};
    double time_end{};
    double inversion_time{};
    int iter_max{};
    int iter_time{};
    double RMS1{};
    std::string filename{};

    set_lp64();
    time_begain=cpu_time();
    iter_time=0;
    // 不带参数的 run.bat 走此默认值。Qt 在 desktop/runner.h 定义表单默认值，启动时显式传参。
    iter_max=15; // Default for command-line runs, matching the Qt dialog.
    if(argc!=1) {
        if(argc!=3 || std::string_view(argv[1])!="--max-iterations")
            throw std::invalid_argument("Usage: iag.exe [--max-iterations N]");
        const std::string_view value=argv[2];
        const auto end=value.data()+value.size();
        const auto parsed=std::from_chars(value.data(),end,iter_max);
        if(parsed.ec!=std::errc{} || parsed.ptr!=end || iter_max<1)
            throw std::invalid_argument("Maximum iterations must be a positive integer");
    }
    lmd=10.0;
    inversion_preprocess();
    while(iter_time<iter_max) {
        iter_time=iter_time+1;
        data_covariance(number_obsdata,Cd);
        model_covariance(INV_number_element,Cm);
        if(flag_mode=="TE") {
            Jacobian_TE(iter_time,lmd,sensitivity_TE);
            Gauss_Newton(lmd,sensitivity_TE,Cd,Cm,delta_m);
            Cd.release();
            Cm.release();
            sensitivity_TE.release();
        } else if(flag_mode=="TM") {
            Jacobian_TM(iter_time,lmd,sensitivity_TM);
            Gauss_Newton(lmd,sensitivity_TM,Cd,Cm,delta_m);
            Cd.release();
            Cm.release();
            sensitivity_TM.release();
        } else if(flag_mode=="TEM") {
            Jacobian_TEM(iter_time,lmd,sensitivity_TEM);
            Gauss_Newton(lmd,sensitivity_TEM,Cd,Cm,delta_m);
            Cd.release();
            Cm.release();
            sensitivity_TEM.release();
        }
        // 本轮 Gauss_Newton 已使用当前 λ。这里的衰减只影响下一轮，保留原默认 REAL 的舍入。
        if(lmd>double(0.01f)) {
            lmd=lmd*double(0.7f); // main.f90:58, default REAL
        }
        for(i=1; i<=INV_number_element; ++i) {
            if(std::pow(10.0,delta_m(i))>1.5) {
                INV_element_attribute(i,1)=INV_element_attribute(i,1)*1.5;
            } else if(std::pow(10.0,delta_m(i))<0.5) {
                INV_element_attribute(i,1)=INV_element_attribute(i,1)*0.5;
            } else {
                INV_element_attribute(i,1)=INV_element_attribute(i,1)*(std::pow(10.0,delta_m(i)));
            }
        }
        delta_m.release();
        output_resistivity();
        filename=std::to_string(iter_time);
        fs::create_directory(filename);
        move_extensions(filename,{".dat",".vtk"});
        for(i=1; i<=FWD_number_element; ++i) {
            FWD_element_attribute(i,1)=INV_element_attribute(FWD_INV_element(i),1);
        }
        for(i=1; i<=number_frequency; ++i) {
            MT_FW(frequency(i),solution_u_TE,solution_u_TM);
            postprocess(frequency(i),solution_u_TE,solution_u_TM);
            if(flag_mode=="TE") {
                for(j=1; j<=surface_node_number; ++j) {
                    r0_forward_res((i-1)*surface_node_number+j)=res_surface_TE(j);
                }
            } else if(flag_mode=="TM") {
                for(j=1; j<=surface_node_number; ++j) {
                    r0_forward_res((i-1)*surface_node_number+j)=res_surface_TM(j);
                }
            } else if(flag_mode=="TEM") {
                for(j=1; j<=surface_node_number; ++j) {
                    r0_forward_res((i-1)*surface_node_number+j)=res_surface_TE(j);
                    r0_forward_res(number_obsdata/2+(i-1)*surface_node_number+j)=res_surface_TM(j);
                }
            }
            if(flag_res_pha==1) {
                if(flag_mode=="TE") {
                    for(j=1; j<=surface_node_number; ++j) {
                        r0_forward_pha((i-1)*surface_node_number+j)=pha_surface_TE(j);
                    }
                } else if(flag_mode=="TM") {
                    for(j=1; j<=surface_node_number; ++j) {
                        r0_forward_pha((i-1)*surface_node_number+j)=pha_surface_TM(j);
                    }
                } else if(flag_mode=="TEM") {
                    for(j=1; j<=surface_node_number; ++j) {
                        r0_forward_pha((i-1)*surface_node_number+j)=pha_surface_TE(j);
                        r0_forward_pha(number_obsdata/2+(i-1)*surface_node_number+j)=pha_surface_TM(j);
                    }
                }
            }
            res_surface_TE.release();
            res_surface_TM.release();
            pha_surface_TE.release();
            pha_surface_TM.release();
            solution_u_TE_H.release();
            solution_u_TM_E.release();
            solution_u_TM.release();
            solution_u_TE.release();
        }
        auto file22=output("r0_fwd.txt",true);
        record(file22,"number",number_obsdata);
        if(flag_res_pha==0) {
            for(i=1; i<=number_obsdata; ++i) {
                record(file22,iter_time,r0_forward_res(i));
            }
        } else if(flag_res_pha==1) {
            for(i=1; i<=number_obsdata; ++i) {
                record(file22,iter_time,r0_forward_res(i),r0_forward_pha(i));
            }
        }
        file22.close();
        move_file("r0_fwd.txt",filename);
        RMS1=0.0;
        if(flag_res_pha==0) {
            for(i=1; i<=number_obsdata; ++i) {
                RMS1=RMS1+square(( std::log10(r0_forward_res(i))-std::log10(r0_obs_res(i)) ));
            }
            RMS1=RMS1/number_obsdata;
        } else if(flag_res_pha==1) {
            for(i=1; i<=number_obsdata; ++i) {
                RMS1=RMS1+square(( std::log10(r0_forward_res(i))-std::log10(r0_obs_res(i)) ))+square(( (r0_forward_pha(i)-r0_obs_pha(i))/r0_obs_pha(i) ));
            }
            RMS1=RMS1/number_obsdata/2;
        }
        RMS1=std::sqrt(RMS1);
        record(std::cout,"==================================================");
        record(std::cout,"The relative error after this iteration is",RMS1);
        record(std::cout,"==================================================");
        auto file20=output("RMS.txt",true);
        if(iter_time==1) {
            file20<<"Iterations     RMS\n";
        }
        record(file20,iter_time,RMS1);
        file20.close();
        RMS0=RMS1;
        time_end=cpu_time();
        inversion_time=time_end-time_begain;
        file22=output("time-iter.txt",true);
        record(file22,"After this iteration,Time of operation was",inversion_time," seconds");
        file22.close();
        // 这一轮的模型、响应和 RMS 均已关闭。Qt 用最后归档的计时文件判断手动停止后能展示到哪一轮。
        move_file("time-iter.txt",filename);
    }

    time_end=cpu_time();
    inversion_time=time_end-time_begain;
    record(std::cout,"Time of operation was",inversion_time," seconds");
    auto file21=output("time.txt",true);
    record(file21,"Time of operation was",inversion_time," seconds");
    file21.close();
    fs::create_directory("output");
    move_file("RMS.txt","output");
    move_file("time.txt","output");
    surface_node.release();
    node_partial.release();
    frequency.release();
    FWD_element_attribute.release();
    FWD_element_node.release();
    FWD_node_XY.release();
    FWD_node_attribute.release();
    INV_element_attribute.release();
    INV_element_node.release();
    INV_node_XY.release();
    INV_node_attribute.release();
    FWD_INV_element.release();
    csr_value_TE.release();
    csr_value_TM.release();
    csr_row.release();
    csr_col.release();
    boundary_left_node.release();
    boundary_right_node.release();
    boundary_surface_node.release();
    boundary_bottom_node.release();
    boundary_left_element.release();
    boundary_right_element.release();
    r0_obs_res.release();
    r0_obs_pha.release();
    r0_forward_res.release();
    r0_forward_pha.release();
    Cd.release();
    Cm.release();
    return 0;
} catch(const std::exception& e) {
    std::cerr<<"iag: "<<e.what()<<'\n';
    return 1;
}
