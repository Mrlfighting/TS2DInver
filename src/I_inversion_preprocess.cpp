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

// I_inversion_preprocess.f90:23
void inversion_preprocess() {
    int i{};
    int j{};
    int number_observation{};
    int flag_data{};
    int flag_noise{};
    int error{};
    f90::I element_node_temp;
    double R_noise{};
    double U_noise{};
    double G_noise{};
    double res{};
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
    if(error!=0) {
        record(std::cout,"Read",filename1,"failed!");
        throw std::runtime_error("STOP: I_inversion_preprocess.f90:89");
    }

    file10.close();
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
    auto file21=output("time.txt",true);
    record(file21,"initial model resistivity",res);
    file21.close();
    for(i=1; i<=INV_number_element; ++i) {
        if(INV_element_attribute(i,1)<double(1.0e+10f)) {
            INV_element_attribute(i,1)=res;
        }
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
