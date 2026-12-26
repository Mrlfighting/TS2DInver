// I_inversion_preprocess.f90 — original procedure order and one-based indices.
#include "I_inversion_preprocess.h"
#include "mesh_info.h"
#include "F_matrix_csr.h"
#include "F_add_element.h"
#include "F_element_analysis.h"
#include "F_mt2d_fw.h"
#include "F_boundary.h"
#include "F_preprocess.h"
#include "F_postprocess.h"
#include <random>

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

namespace inversion_preprocess1 {

// 准备反演所需的观测数组、网格和初始模型，完成第一次正演并写出初始 RMS。
// TEM 观测先存全部 TE，再存全部 TM。每组按频率分块，块内按测点排列，须与 Jacobian 的行序一致。
// I_inversion_preprocess.f90:23
void inversion_preprocess() {
    int i{};
    int j{};
    int k{};
    int number_observation{};
    int number_bostick{};
    int flag_data{};
    int flag_noise{};
    int flag_initial_model{};
    int error{};
    f90::I element_node_temp;
    double R_noise{};
    double U_noise{};
    double G_noise{};
    double res{};
    double omg{},weight_TE_TM{};
    double measurepoint_space{},central_point_x{},central_point_z{};
    double bostick_x1{},bostick_x2{},bostick_y1{},bostick_y2{};
    f90::R bostick_h,bostick_res,bostick_phase;
    f90::R RN;
    std::string filename1{};
    bool alive{};

    mesh_info();
    element_node_temp.allocate(FWD_number_element,3);
    element_node_temp=FWD_element_node;
    matrix_change(FWD_number_element,3,element_node_temp,FWD_number_node,size_csr_value,csr_value_TE,csr_value_TM,csr_row,csr_col);
    element_node_temp.release();
    preprocess_for_BC(boundary_left_node,boundary_right_node,boundary_surface_node,boundary_bottom_node,boundary_left_element,boundary_right_element);
    preprocess_for_surface(surface_node_number,surface_node,surface_node_element,node_partial);
    filename1="inversion_settings.txt";
    alive=fs::exists(filename1);
    if(alive) {
        record(std::cout,"");
    } else {
        record(std::cout,filename1,"doesn't exist..");
        throw std::runtime_error("STOP: I_inversion_preprocess.f90:60");
    }

    Input file10(filename1);
    file10.skip();
    file10.skip();
    file10.read(flag_method);
    if(flag_method=="MT" || flag_method=="RMT") {
        record(std::cout,"");
    } else {
        record(std::cout,"input wrong method!!!");
        throw std::runtime_error("STOP: I_inversion_preprocess.f90:71");
    }

    file10.skip();
    file10.read(flag_mode);
    if(flag_mode=="TE" || flag_mode=="TM" || flag_mode=="TEM") {
        record(std::cout,"");
    } else {
        record(std::cout,"input wrong mode!!!");
        throw std::runtime_error("STOP: I_inversion_preprocess.f90:79");
    }

    file10.skip();
    file10.read(flag_res_pha);
    file10.skip();
    file10.read(flag_data);
    file10.skip();
    file10.read(flag_noise);
    // test/src/I_inversion_preprocess.f90:89-90
    file10.skip();
    file10.read(flag_initial_model,weight_TE_TM);
    if(error!=0) {
        record(std::cout,"Read",filename1,"failed!");
        throw std::runtime_error("STOP: I_inversion_preprocess.f90:89");
    }

    file10.close();
    if(flag_initial_model!=0 && flag_initial_model!=1)
        throw std::runtime_error("Expected initial model 0 (homogeneous) or 1 (Bostick)");
    if(flag_initial_model==1 && flag_res_pha!=1)
        throw std::runtime_error("Bostick requires observed phase data (flag_res_pha=1)");
    if(flag_initial_model==1 && surface_node_number<2)
        throw std::runtime_error("Bostick station spacing requires at least two stations");
    if(flag_mode=="TE" || flag_mode=="TM") {
        number_obsdata=number_frequency*surface_node_number;
    } else if(flag_mode=="TEM") {
        number_obsdata=2*number_frequency*surface_node_number;
    }

    if(flag_res_pha==0) {
        r0_obs_res.allocate(number_obsdata);
        r0_forward_res.allocate(number_obsdata);
        r0_obs_res=0.0;
        r0_forward_res=0.0;
    } else if(flag_res_pha==1) {
        r0_obs_res.allocate(number_obsdata);
        r0_forward_res.allocate(number_obsdata);
        r0_obs_res=0.0;
        r0_forward_res=0.0;
        r0_obs_pha.allocate(number_obsdata);
        r0_forward_pha.allocate(number_obsdata);
        r0_obs_pha=0.0;
        r0_forward_pha=0.0;
    }

    if(flag_data==1) {
        filename1="observed_data.txt";
        alive=fs::exists(filename1);
        if(alive) {
            record(std::cout,"");
        } else {
            record(std::cout,filename1,"doesn't exist..");
            throw std::runtime_error("STOP: I_inversion_preprocess.f90:122");
        }
        Input file11(filename1);
        file11.read(number_observation);
        if(number_observation!=number_obsdata) {
            record(std::cout,"Number of observation is wrong,Please check!!");
            throw std::runtime_error("STOP: I_inversion_preprocess.f90:129");
        }
        if(flag_res_pha==0) {
            for(i=1; i<=number_frequency; ++i) {
                for(j=1; j<=surface_node_number; ++j) {
                    file11.read(r0_obs_res((i-1)*surface_node_number+j));
                }
            }
            if(flag_mode=="TEM") {
                for(i=1; i<=number_frequency; ++i) {
                    for(j=1; j<=surface_node_number; ++j) {
                        file11.read(r0_obs_res(number_obsdata/2+(i-1)*surface_node_number+j));
                    }
                }
            }
        } else if(flag_res_pha==1) {
            for(i=1; i<=number_frequency; ++i) {
                for(j=1; j<=surface_node_number; ++j) {
                    file11.read(r0_obs_res((i-1)*surface_node_number+j),r0_obs_pha((i-1)*surface_node_number+j));
                }
            }
            if(flag_mode=="TEM") {
                for(i=1; i<=number_frequency; ++i) {
                    for(j=1; j<=surface_node_number; ++j) {
                        file11.read(r0_obs_res(number_obsdata/2+(i-1)*surface_node_number+j),r0_obs_pha(number_obsdata/2+(i-1)*surface_node_number+j));
                    }
                }
            }
        }
        if(error!=0) {
            record(std::cout,"Read",filename1,"failed!");
            throw std::runtime_error("STOP: I_inversion_preprocess.f90:167");
        }
        file11.close();
    }

    if(flag_data==0) {
        record(std::cout,"==========================================");
        record(std::cout,"Generating synthetic data for inversion...");
        record(std::cout,"==========================================");
        for(i=1; i<=number_frequency; ++i) {
            record(std::cout,"Solving for",i,"th frequent!");
            MT_FW(frequency(i),solution_u_TE,solution_u_TM);
            postprocess(frequency(i),solution_u_TE,solution_u_TM);
            if(flag_mode=="TE") {
                for(j=1; j<=surface_node_number; ++j) {
                    r0_obs_res((i-1)*surface_node_number+j)=res_surface_TE(j);
                }
            } else if(flag_mode=="TM") {
                for(j=1; j<=surface_node_number; ++j) {
                    r0_obs_res((i-1)*surface_node_number+j)=res_surface_TM(j);
                }
            } else if(flag_mode=="TEM") {
                for(j=1; j<=surface_node_number; ++j) {
                    r0_obs_res((i-1)*surface_node_number+j)=res_surface_TE(j);
                }
                for(j=1; j<=surface_node_number; ++j) {
                    r0_obs_res(number_obsdata/2+(i-1)*surface_node_number+j)=res_surface_TM(j);
                }
            }
            if(flag_res_pha==1) {
                if(flag_mode=="TE") {
                    for(j=1; j<=surface_node_number; ++j) {
                        r0_obs_pha((i-1)*surface_node_number+j)=pha_surface_TE(j);
                    }
                } else if(flag_mode=="TM") {
                    for(j=1; j<=surface_node_number; ++j) {
                        r0_obs_pha((i-1)*surface_node_number+j)=pha_surface_TM(j);
                    }
                } else if(flag_mode=="TEM") {
                    for(j=1; j<=surface_node_number; ++j) {
                        r0_obs_pha((i-1)*surface_node_number+j)=pha_surface_TE(j);
                    }
                    for(j=1; j<=surface_node_number; ++j) {
                        r0_obs_pha(number_obsdata/2+(i-1)*surface_node_number+j)=pha_surface_TM(j);
                    }
                }
            }
            res_surface_TE.release();
            res_surface_TM.release();
            pha_surface_TE.release();
            pha_surface_TM.release();
        }
    }

    if(flag_noise==1) {
        RN.allocate(number_obsdata);
        std::mt19937_64 rng(std::random_device{}());
        R_noise=std::uniform_real_distribution<double>(0,1)(rng);
        R_noise=std::abs(R_noise*5);
        U_noise=0.0;
        G_noise=double(0.05f);
        NGRNS(U_noise,G_noise,R_noise,number_obsdata,RN);
        for(i=1; i<=number_obsdata; ++i) {
            r0_obs_res(i)=r0_obs_res(i)*(1+RN(i));
        }
        if(flag_res_pha==1) {
            for(i=1; i<=number_obsdata; ++i) {
                r0_obs_pha(i)=r0_obs_pha(i)*(1+RN(i));
            }
        }
        RN.release();
    }

    if(flag_noise==2) {
        RN.allocate(number_obsdata);
        std::mt19937_64 rng(std::random_device{}());
        for(i=1;i<=number_obsdata;++i) RN(i)=std::uniform_real_distribution<double>(0,1)(rng);
        for(i=1; i<=number_obsdata; ++i) {
            RN(i)=2*(0.5-RN(i));
            r0_obs_res(i)=r0_obs_res(i)*(1+double(0.05f)*RN(i));
        }
        if(flag_res_pha==1) {
            for(i=1; i<=number_obsdata; ++i) {
                RN(i)=2*(0.5-RN(i));
                r0_obs_pha(i)=r0_obs_pha(i)*(1+RN(i));
            }
        }
        RN.release();
    }

    if(flag_data==0) {
        auto file12=output("r0_obs.txt",true);
        record(file12,"number",number_obsdata);
        if(flag_res_pha==0) {
            for(i=1; i<=number_obsdata; ++i) {
                record(file12,r0_obs_res(i));
            }
        } else if(flag_res_pha==1) {
            for(i=1; i<=number_obsdata; ++i) {
                record(file12,r0_obs_res(i),r0_obs_pha(i));
            }
        }
        file12.close();
    }

    move_extensions("input",{".txt"});
    res=0.0;
    for(i=1; i<=number_obsdata; ++i) {
        res=res+r0_obs_res(i);
    }

    res=res/number_obsdata;
    if(flag_initial_model==0) {
        for(i=1; i<=INV_number_element; ++i) {
            if(INV_element_attribute(i,1)<double(1.0e+10f)) {
                INV_element_attribute(i,1)=res;
            }
        }
        auto file21=output("time.txt",true);
        record(file21,"initial model resistivity",res);
        file21.close();
    }

    // 一维 Bostick 仅用于初值。TEM 先将同频率、同测点的两种极化按 TM 权重组合，再由相位和视电阻率求深度及电阻率。
    // test/src/I_inversion_preprocess.f90:325-346. The observations use degrees.
    if(flag_initial_model==1) {
        if(flag_mode=="TEM") {
            number_bostick=number_obsdata/2;
        } else {
            number_bostick=number_obsdata;
        }
        bostick_res.allocate(number_bostick);
        bostick_phase.allocate(number_bostick);
        bostick_h.allocate(number_bostick);
        if(flag_mode=="TEM") {
            for(i=1; i<=number_bostick; ++i) {
                bostick_res(i)=(1-weight_TE_TM)*r0_obs_res(i)+weight_TE_TM*r0_obs_res(number_bostick+i);
                bostick_phase(i)=(1-weight_TE_TM)*r0_obs_pha(i)+weight_TE_TM*r0_obs_pha(number_bostick+i);
            }
        } else {
            bostick_res=r0_obs_res;
            bostick_phase=r0_obs_pha;
        }
        bostick_h=0.0;
        for(i=1; i<=number_bostick; ++i) {
            omg=2*pi*frequency((i-1)/surface_node_number+1);
            bostick_h(i)=FWD_node_XY(surface_node((i-1)%surface_node_number+1),2)-std::sqrt(bostick_res(i)/omg/miu);
            bostick_res(i)=bostick_res(i)*(180/2/bostick_phase(i)-1);
        }

        // Restore test/src:349-391, also active in test/new src:338-380.
        // Inclusive intervals and full scans preserve the last matching assignment.
        // 用前两个测点的间距划分水平区间，按单元中心深度沿原频率序列插值。
        // 相邻闭区间可能同时命中，后一次赋值生效，提前退出会改变分区边界上的初值。
        measurepoint_space=FWD_node_XY(surface_node(2),1)-FWD_node_XY(surface_node(1),1);
        for(i=1; i<=INV_number_element; ++i) {
            if(INV_element_attribute(i,1)<double(1.0e+10f)) {
                INV_element_attribute(i,1)=res;
                central_point_x=(INV_node_XY(INV_element_node(i,1),1)+INV_node_XY(INV_element_node(i,2),1)+INV_node_XY(INV_element_node(i,3),1))/3.0;
                central_point_z=(INV_node_XY(INV_element_node(i,1),2)+INV_node_XY(INV_element_node(i,2),2)+INV_node_XY(INV_element_node(i,3),2))/3.0;

                for(j=1; j<=surface_node_number; ++j) {
                    if(j==1) {
                        bostick_x1=left;
                        bostick_x2=FWD_node_XY(surface_node(j),1)+measurepoint_space/2.0;
                    } else if(j==surface_node_number) {
                        bostick_x1=FWD_node_XY(surface_node(j),1)-measurepoint_space/2;
                        bostick_x2=right;
                    } else {
                        bostick_x1=FWD_node_XY(surface_node(j),1)-measurepoint_space/2.0;
                        bostick_x2=FWD_node_XY(surface_node(j),1)+measurepoint_space/2.0;
                    }
                    if(central_point_x>=bostick_x1 && central_point_x<=bostick_x2) {
                        if(central_point_z<=bostick_h(j)) {
                            INV_element_attribute(i,1)=bostick_res(j);
                        } else if(central_point_z>=bostick_h((number_frequency-1)*surface_node_number+j)) {
                            INV_element_attribute(i,1)=bostick_res((number_frequency-1)*surface_node_number+j);
                        } else {
                            for(k=1; k<=number_frequency-1; ++k) {
                                bostick_y1=bostick_h((k-1)*surface_node_number+j);
                                bostick_y2=bostick_h(k*surface_node_number+j);
                                if(central_point_z>=bostick_y1 && central_point_z<=bostick_y2) {
                                    INV_element_attribute(i,1)=bostick_res((k-1)*surface_node_number+j)
                                        +(bostick_res(k*surface_node_number+j)-bostick_res((k-1)*surface_node_number+j))
                                        /(bostick_y2-bostick_y1)*(central_point_z-bostick_y1);
                                }
                            }
                        }
                    }
                }
            }
        }
        // test/src:393-399. Keep the station soundings with the initial model,
        // outside the iteration loop's collection of *.dat files.
        auto file70=output("bostick_points.dat");
        for(i=1; i<=number_bostick; ++i) {
            record(file70,FWD_node_XY(surface_node((i-1)%surface_node_number+1),1),
                   bostick_h(i),bostick_res(i));
        }
        file70.close();
        move_file("bostick_points.dat","input");
        bostick_h.release();
        bostick_res.release();
        bostick_phase.release();

        // test/src:412-422. Use the same element order and plot window as output_resistivity.
        auto file24=output("initial_model.dat",true);
        for(i=1; i<=INV_number_element; ++i) {
            central_point_x=(INV_node_XY(INV_element_node(i,1),1)+INV_node_XY(INV_element_node(i,2),1)
                +INV_node_XY(INV_element_node(i,3),1))/3.0;
            central_point_z=(INV_node_XY(INV_element_node(i,1),2)+INV_node_XY(INV_element_node(i,2),2)
                +INV_node_XY(INV_element_node(i,3),2))/3.0;
            if(INV_element_attribute(i,1)<double(1.0e+10f) && central_point_x<xmax && central_point_x>xmin && central_point_z>ymin) {
                record(file24,INV_element_attribute(i,1));
            }
        }
        file24.close();
        move_file("initial_model.dat","input");
    }

    for(i=1; i<=FWD_number_element; ++i) {
        FWD_element_attribute(i,1)=INV_element_attribute(FWD_INV_element(i),1);
    }

    record(std::cout,"=====================================");
    record(std::cout,"Forward modeling for initial model...");
    record(std::cout,"=====================================");
    for(i=1; i<=number_frequency; ++i) {
        record(std::cout,"Solving for",i,"th frequent!");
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
    }

    // 联合反演的初始 RMS 沿用预测值 log10 与观测值自然对数的组合。迭代后 RMS 在 main.cpp 单独计算。
    RMS0=0.0;
    if(flag_res_pha==0) {
        for(i=1; i<=number_obsdata; ++i) {
            RMS0=RMS0+square(( std::log10(r0_forward_res(i))-std::log10(r0_obs_res(i)) ));
        }
        RMS0=RMS0/number_obsdata;
    } else if(flag_res_pha==1) {
        for(i=1; i<=number_obsdata; ++i) {
            RMS0=RMS0+square(( std::log10(r0_forward_res(i))-std::log(r0_obs_res(i)) ))+square(( (r0_forward_pha(i)-r0_obs_pha(i))/r0_obs_pha(i) ));
        }
        RMS0=RMS0/number_obsdata/2;
    }

    RMS0=std::sqrt(RMS0);
    record(std::cout,"====The initial RMS is",RMS0,"=====");
    auto file20=output("RMS.txt",true);
    record(file20,"The initial RMS is",RMS0);
    file20.close();
}

// 原程序的高斯噪声生成过程。R 是按引用更新的序列状态，A 接收 N 个样本。
// I_inversion_preprocess.f90:378
void NGRNS(double U, double G, double& R, int N, f90::R& A) {
    int I{};
    int J{};
    int M{};
    double S{};
    double W{};
    double V{};
    double T{};

    S=65536.0;
    W=2053.0;
    V=13849.0;
    for(J=1; J<=N; ++J) {
        T=0.0;
        for(I=1; I<=12; ++I) {
            R=W*R+V;
            M=R/S;
            R=R-M*S;
            T=T+R/S;
        }
        A(J)=U+G*(T-6.0);
    }

    return;
}

} // namespace inversion_preprocess1
