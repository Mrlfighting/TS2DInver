// 读取 Triangle 的节点、单元及区域物性。独立正演只需细网格，反演还需粗网格和邻接关系。
// mesh_info.f90 — original procedure order and one-based indices.
#include "mesh_info.h"

using namespace f90;
using namespace constant1;

namespace mesh_info1 {

// mesh_info.f90:26
void mesh_info(bool forward_only) {
    int i{};
    int j{};
    int k{};
    int error{};
    int number_region{};
    int number_attribute{};
    double time1{};
    double time2{};
    f90::R model_attribute;
    f90::I element_temp;
    f90::R node_temp;
    std::string filename1{};
    bool alive{};
    f90::I MATLAB_element;
    double vector1_x{};
    double vector1_y{};
    double vector2_x{};
    double vector2_y{};
    double vector3_x{};
    double vector3_y{};
    double angle1{};
    double angle2{};
    double angle3{};

    filename1="frequency.txt";
    alive=fs::exists(filename1);
    if(alive) {
        record(std::cout,"");
    } else {
        record(std::cout,filename1,"doesn't exist..");
        throw std::runtime_error("STOP: mesh_info.f90:53");
    }

    Input file40(filename1);
    file40.skip();
    file40.skip();
    file40.read(number_frequency);
    file40.skip();
    frequency.allocate(number_frequency);
    file40.list(frequency,number_frequency);
    file40.skip();
    file40.read(displacement_currents);
    if(error!=0) {
        record(std::cout,"Read",filename1,"failed!");
        throw std::runtime_error("STOP: mesh_info.f90:67");
    }

    file40.close();
    record(std::cout,"frequency file has been read :-D !");
    if(!forward_only) {
        filename1="inversion.node";
        alive=fs::exists(filename1);
        if(alive) {
            record(std::cout,"");
        } else {
            record(std::cout,filename1,"doesn't exist..");
            throw std::runtime_error("STOP: mesh_info.f90:79");
        }

        Input file41(filename1);
        file41.read(INV_number_node);
        node_temp.allocate(INV_number_node,4);
        for(i=1; i<=INV_number_node; ++i) {
            file41.list(node_temp,4,i);
        }

        if(error!=0) {
            record(std::cout,"Read",filename1,"failed!");
            throw std::runtime_error("STOP: mesh_info.f90:90");
        }

        file41.close();
        INV_node_XY.allocate(INV_number_node,2);
        INV_node_attribute.allocate(INV_number_node);
        for(i=1;i<=INV_number_node;++i) for(j=1;j<=2;++j) INV_node_XY(i,j)=node_temp(i,j+1);
        for(i=1;i<=INV_number_node;++i) INV_node_attribute(i)=int(std::trunc(node_temp(i,4)));
        node_temp.release();
        record(std::cout,"inversion node file has been read :-D !");
    }
    filename1="forward.node";
    alive=fs::exists(filename1);
    if(alive) {
        record(std::cout,"");
    } else {
        record(std::cout,filename1,"doesn't exist..");
        throw std::runtime_error("STOP: mesh_info.f90:109");
    }

    Input file42(filename1);
    file42.read(FWD_number_node);
    node_temp.allocate(FWD_number_node,4);
    for(i=1; i<=FWD_number_node; ++i) {
        file42.list(node_temp,4,i);
    }

    if(error!=0) {
        record(std::cout,"Read",filename1,"failed!");
        throw std::runtime_error("STOP: mesh_info.f90:120");
    }

    file42.close();
    FWD_node_XY.allocate(FWD_number_node,2);
    FWD_node_attribute.allocate(FWD_number_node);
    for(i=1;i<=FWD_number_node;++i) for(j=1;j<=2;++j) FWD_node_XY(i,j)=node_temp(i,j+1);
    for(i=1;i<=FWD_number_node;++i) FWD_node_attribute(i)=int(std::trunc(node_temp(i,4)));
    node_temp.release();
    record(std::cout,"forward node file has been read :-D !");
    filename1="model_attribute.poly";
    alive=fs::exists(filename1);
    if(alive) {
        record(std::cout,"");
    } else {
        record(std::cout,filename1,"doesn't exist..");
        throw std::runtime_error("STOP: mesh_info.f90:139");
    }

    Input file43(filename1);
    file43.skip();
    file43.skip();
    file43.read(number_region,number_attribute);
    file43.skip();
    model_attribute.allocate(number_region,number_attribute+1);
    for(i=1; i<=number_region; ++i) {
        file43.list(model_attribute,number_attribute+1,i);
    }

    if(error!=0) {
        record(std::cout,"Read",filename1,"failed!");
        throw std::runtime_error("STOP: mesh_info.f90:152");
    }

    file43.close();
    record(std::cout,"model attribute file has been read :-D !");
    for(i=1; i<=number_region; ++i) {
        model_attribute(i,3)=model_attribute(i,3)*epsilon0;
        model_attribute(i,4)=model_attribute(i,4)*miu;
    }

    if(!forward_only) {
        filename1="inversion.ele";
        alive=fs::exists(filename1);
        if(alive) {
            record(std::cout,"");
        } else {
            record(std::cout,filename1,"doesn't exist..");
            throw std::runtime_error("STOP: mesh_info.f90:172");
        }

        Input file44(filename1);
        file44.read(INV_number_element);
        element_temp.allocate(INV_number_element,5);
        for(i=1; i<=INV_number_element; ++i) {
            file44.list(element_temp,5,i);
        }

        if(error!=0) {
            record(std::cout,"Read",filename1,"failed!");
            throw std::runtime_error("STOP: mesh_info.f90:183");
        }

        file44.close();
        INV_element_node.allocate(INV_number_element,3);
        for(i=1; i<=INV_number_element; ++i) {
            for(j=1; j<=3; ++j) {
                INV_element_node(i,j)=element_temp(i,j+1);
            }
        }

        INV_element_attribute.allocate(INV_number_element,3);
        for(i=1; i<=INV_number_element; ++i) {
            INV_element_attribute(i,1)=model_attribute(element_temp(i,5),2);
            INV_element_attribute(i,2)=model_attribute(element_temp(i,5),3);
            INV_element_attribute(i,3)=model_attribute(element_temp(i,5),4);
        }

        element_temp.release();
        record(std::cout,"inversion element file has been read :-D !");
        filename1="inversion.neigh";
        alive=fs::exists(filename1);
        if(alive) {
            record(std::cout,"");
        } else {
            record(std::cout,filename1,"doesn't exist..");
            throw std::runtime_error("STOP: mesh_info.f90:213");
        }

        Input file45(filename1);
        file45.read(INV_number_neigh);
        element_temp.allocate(INV_number_neigh,4);
        for(i=1; i<=INV_number_neigh; ++i) {
            file45.list(element_temp,4,i);
        }

        if(error!=0) {
            record(std::cout,"Read",filename1,"failed!");
            throw std::runtime_error("STOP: mesh_info.f90:224");
        }

        file45.close();
        INV_element_neigh.allocate(INV_number_neigh,3);
        for(i=1; i<=INV_number_neigh; ++i) {
            for(j=1; j<=3; ++j) {
                INV_element_neigh(i,j)=element_temp(i,j+1);
            }
        }

        element_temp.release();
        record(std::cout,"inversion neighbor file has been read :-D !");
    }
    filename1="forward.ele";
    alive=fs::exists(filename1);
    if(alive) {
        record(std::cout,"");
    } else {
        record(std::cout,filename1,"doesn't exist..");
        throw std::runtime_error("STOP: mesh_info.f90:246");
    }

    Input file46(filename1);
    file46.read(FWD_number_element);
    element_temp.allocate(FWD_number_element,5);
    for(i=1; i<=FWD_number_element; ++i) {
        file46.list(element_temp,5,i);
    }

    if(error!=0) {
        record(std::cout,"Read",filename1,"failed!");
        throw std::runtime_error("STOP: mesh_info.f90:257");
    }

    file46.close();
    FWD_element_node.allocate(FWD_number_element,3);
    for(i=1; i<=FWD_number_element; ++i) {
        for(j=1; j<=3; ++j) {
            FWD_element_node(i,j)=element_temp(i,j+1);
        }
    }

    FWD_element_attribute.allocate(FWD_number_element,3);
    for(i=1; i<=FWD_number_element; ++i) {
        FWD_element_attribute(i,1)=model_attribute(element_temp(i,5),2);
        FWD_element_attribute(i,2)=model_attribute(element_temp(i,5),3);
        FWD_element_attribute(i,3)=model_attribute(element_temp(i,5),4);
    }

    model_attribute.release();
    element_temp.release();
    record(std::cout,"forward element file has been read :-D !");
    record(std::cout,"=====================");
    left=right=FWD_node_XY(1,1);
    bottom=top=FWD_node_XY(1,2);
    for(i=1; i<=FWD_number_node; ++i) {
        left=std::min(left,FWD_node_XY(i,1));
        right=std::max(right,FWD_node_XY(i,1));
        bottom=std::min(bottom,FWD_node_XY(i,2));
        top=std::max(top,FWD_node_XY(i,2));
    }
    // A forward run uses the material IDs in forward.ele directly. It must
    // neither build inversion maps nor relocate the caller's mesh files.
    if(forward_only) return;

    // FWD_INV_element 将每个细单元映射到所属粗单元，供模型更新使用。
    // 反向表 INV_FWD_element 列出同一粗单元内的细单元，供 Jacobian 累加贡献。
    FWD_INV_element.allocate(FWD_number_element);
    FWD_INV_element=0;
    time1=cpu_time();
    for(i=1; i<=FWD_number_element; ++i) {
        center_x=(FWD_node_XY(FWD_element_node(i,1),1)+FWD_node_XY(FWD_element_node(i,2),1)+FWD_node_XY(FWD_element_node(i,3),1))/3.0;
        center_y=(FWD_node_XY(FWD_element_node(i,1),2)+FWD_node_XY(FWD_element_node(i,2),2)+FWD_node_XY(FWD_element_node(i,3),2))/3.0;
        for(j=1; j<=INV_number_element; ++j) {
            vector1_x=INV_node_XY(INV_element_node(j,1),1)-center_x;
            vector1_y=INV_node_XY(INV_element_node(j,1),2)-center_y;
            vector2_x=INV_node_XY(INV_element_node(j,2),1)-center_x;
            vector2_y=INV_node_XY(INV_element_node(j,2),2)-center_y;
            vector3_x=INV_node_XY(INV_element_node(j,3),1)-center_x;
            vector3_y=INV_node_XY(INV_element_node(j,3),2)-center_y;
            angle1=std::acos((vector1_x*vector2_x+vector1_y*vector2_y)/(std::sqrt(square(vector1_x)+square(vector1_y))*std::sqrt(square(vector2_x)+square(vector2_y))))*180.0/pi;
            angle2=std::acos((vector1_x*vector3_x+vector1_y*vector3_y)/(std::sqrt(square(vector1_x)+square(vector1_y))*std::sqrt(square(vector3_x)+square(vector3_y))))*180.0/pi;
            angle3=std::acos((vector2_x*vector3_x+vector2_y*vector3_y)/(std::sqrt(square(vector2_x)+square(vector2_y))*std::sqrt(square(vector3_x)+square(vector3_y))))*180.0/pi;
            if(std::round(angle1+angle2+angle3)==360) {
                FWD_INV_element(i)=j;
                break;
            }
        }
        if(FWD_INV_element(i)==0) {
            record(std::cout,"FWD element mapping failed!!!",i);
        }
    }

    time2=cpu_time();
    auto file21=output("time.txt",true);
    record(file21,"Time of grid mapping was",time2-time1," seconds");
    file21.close();
    MATLAB_element.allocate(FWD_number_element);
    MATLAB_element=0;
    for(i=1; i<=FWD_number_element; ++i) {
        center_x=(FWD_node_XY(FWD_element_node(i,1),1)+FWD_node_XY(FWD_element_node(i,2),1)+FWD_node_XY(FWD_element_node(i,3),1))/3.0;
        center_y=(FWD_node_XY(FWD_element_node(i,1),2)+FWD_node_XY(FWD_element_node(i,2),2)+FWD_node_XY(FWD_element_node(i,3),2))/3.0;
        if(FWD_element_attribute(i,1)<double(1.0e+10f)  &&  center_x<xmax  &&  center_x>xmin  &&  center_y>ymin) {
            MATLAB_element(i)=i;
        }
    }

    auto file47=output("x_FWD_model.dat");
    for(i=1; i<=FWD_number_element; ++i) {
        if(MATLAB_element(i)!=0) {
            record(file47,FWD_node_XY(FWD_element_node(i,1),1),FWD_node_XY(FWD_element_node(i,2),1),FWD_node_XY(FWD_element_node(i,3),1));
        }
    }

    file47.close();
    auto file48=output("y_FWD_model.dat");
    for(i=1; i<=FWD_number_element; ++i) {
        if(MATLAB_element(i)!=0) {
            record(file48,FWD_node_XY(FWD_element_node(i,1),2),FWD_node_XY(FWD_element_node(i,2),2),FWD_node_XY(FWD_element_node(i,3),2));
        }
    }

    file48.close();
    auto file49=output("color_FWD_model.dat");
    for(i=1; i<=FWD_number_element; ++i) {
        if(MATLAB_element(i)!=0) {
            record(file49,FWD_element_attribute(i,1));
        }
    }

    file49.close();
    MATLAB_element.release();
    max_num_FWD=0;
    for(i=1; i<=INV_number_element; ++i) {
        k=0;
        if(INV_element_attribute(i,1)<double(1.0e+10f)) {
            for(j=1; j<=FWD_number_element; ++j) {
                if(FWD_INV_element(j)==i) {
                    k=k+1;
                }
            }
        }
        if(k>max_num_FWD) {
            max_num_FWD=k;
        }
    }

    INV_FWD_element.allocate(INV_number_element,max_num_FWD);
    INV_FWD_element=0;
    for(i=1; i<=INV_number_element; ++i) {
        k=1;
        if(INV_element_attribute(i,1)<double(1.0e+10f)) {
            for(j=1; j<=FWD_number_element; ++j) {
                if(FWD_INV_element(j)==i) {
                    INV_FWD_element(i,k)=j;
                    k=k+1;
                }
            }
        }
    }

    fs::create_directory("input");
    move_extensions("input",{".poly",".ele",".node",".neigh",".dat"});
    return;
}

} // namespace mesh_info1
