// Offline comparison. Reads result folders only; never starts either implementation.
#include "runtime.h"
#include <array>
#include <cstdlib>
#include <map>
using namespace f90;

static void require(bool ok,const std::string& context) {
    if(!ok) throw std::runtime_error(context);
}
static std::ifstream open_file(const fs::path& path) {
    std::ifstream f(path);
    require(bool(f),"Cannot open "+path.u8string());
    return f;
}
static bool numeric(std::string word,double& x) {
    for(auto& c:word) if(c=='d'||c=='D') c='e';
    char* end=nullptr;
    x=std::strtod(word.c_str(),&end);
    if(end==word.c_str() || *end) return false;
    require(std::isfinite(x),"Nonfinite numeric value: "+word);
    return true;
}
static double number(std::istream& in) {
    std::string s;double x=0;
    require(bool(in>>s)&&numeric(s,x),"Missing or invalid number: "+s);
    return x;
}
static void expect(std::istream& in,const std::string& value) {
    std::string s;
    require(bool(in>>s)&&s==value,"Expected "+value+", got "+s);
}
static std::vector<double> history(const fs::path& root) {
    auto f=open_file(root/"output/RMS.txt");
    for(auto s:{"The","initial","RMS","is"})expect(f,s);
    std::vector<double> rms{number(f)};
    expect(f,"Iterations");expect(f,"RMS");
    for(int i=1;i<=30;i++){
        require(number(f)==i,"RMS iteration mismatch");
        rms.push_back(number(f));
    }
    std::string tail;
    require(!(f>>tail),"Extra records in RMS.txt");
    return rms;
}
static std::array<double,2> parameters(const fs::path& root) {
    auto f=open_file(root/"output/time.txt");
    for(auto s:{"initial","model","resistivity"})expect(f,s);
    double rho=number(f);
    for(auto s:{"initial","lmd","is"})expect(f,s);
    return {rho,number(f)};
}
struct Errors {
    size_t count=0,zero=0,location=0;
    double absolute=0,relative=0,sq=0,base=0;
    void add(double x,double y){
        ++count;
        double a=std::abs(x-y);
        if(a>absolute){absolute=a;location=count;}
        if(y!=0) relative=std::max(relative,a/std::abs(y)); else if(x!=0) ++zero;
        sq+=a*a;base+=y*y;
    }
    void print(const std::string& name) const {
        std::cout<<name<<','<<count<<','<<absolute<<','<<location<<','<<relative<<','<<zero<<',';
        if(base>0) std::cout<<std::sqrt(sq/base); else std::cout<<"NA";
        std::cout<<'\n';
    }
};
static void check_run(const fs::path& root) {
    auto rms=history(root);
    auto p=parameters(root);
    auto settings=open_file(root/"input/inversion_settings.txt");
    std::string row,mode;
    auto setting=[&](){
        require(bool(std::getline(settings,row)),"Invalid settings");
        std::string word;std::istringstream(row)>>word;
        return word;
    };
    setting();setting();setting();setting();mode=setting();setting();
    bool phase=setting()=="1";setting();
    bool real=setting()=="1";setting();
    bool noise=setting()!="0";
    auto obs=open_file(root/(real?"input/observed_data.txt":"input/r0_obs.txt"));
    if(!real)expect(obs,"number");
    int n=int(number(obs));
    require(n>0,"empty observations");
    R rho(n),phi(n);
    double sum=0;
    for(int i=1;i<=n;i++){
        rho(i)=number(obs);sum+=rho(i);
        if(phase)phi(i)=number(obs);
    }
    std::string tail;
    require(!(obs>>tail),"Extra observations or appended records");
    auto ele=open_file(root/"input/inversion.ele");
    int m=int(number(ele));
    require(m>0,"empty mesh");
    double max_error=0;
    bool reproducible=!(real&&noise);
    for(int k=1;k<=30;k++){
        auto dir=root/std::to_string(k);
        auto response=open_file(dir/"r0_fwd.txt");
        expect(response,"number");
        require(number(response)==n,"Response count mismatch");
        double err=0;
        for(int i=1;i<=n;i++){
            require(number(response)==k,"Response iteration mismatch");
            double prediction=number(response);
            if(reproducible)err+=square(std::log10(prediction)-std::log10(rho(i)));
            if(phase){
                double angle=number(response);
                if(reproducible)err+=square((angle-phi(i))/phi(i));
            }
        }
        require(!(response>>tail),"Extra responses");
        if(reproducible){
            double calculated=std::sqrt(err/n/(phase?2:1));
            require(std::isfinite(calculated),"Nonfinite reconstructed RMS");
            max_error=std::max(max_error,std::abs(calculated-rms[k]));
        }
        auto vtk=open_file(dir/"output_resistivity.vtk");
        while(vtk>>row && row!="CELL_DATA") {}
        require(number(vtk)==m,"Wrong VTK cell count");
        for(auto s:{"SCALARS","output_res","double","1","LOOKUP_TABLE","default"})expect(vtk,s);
        for(int i=1;i<=m;i++)number(vtk);
        require(!(vtk>>tail),"Extra VTK cells");
        for(auto name:{"x_INV_model.dat","y_INV_model.dat","color_INV_res.dat","time-iter.txt"})
            require(fs::exists(dir/name),"Missing "+std::string(name));
    }
    std::cout<<"# mode="<<mode<<" cells="<<m<<" observations="<<n<<" iterations=30\n"
             <<"# initial_rho="<<p[0]<<" lambda_1="<<p[1]<<" RMS_0="<<rms.front()<<" RMS_30="<<rms.back()<<'\n';
    if(reproducible)
        std::cout<<"# initial_rho_abs_diff="<<std::abs(sum/n-p[0])<<" max_reconstructed_RMS_abs_diff="<<max_error<<'\n';
    else std::cout<<"# Observed data with random noise: post-noise observations unavailable\n";
}
static void compare(const fs::path& root,const fs::path& ref){
    auto compare_file=[&](const std::string& name,bool exact=false) {
        auto a=open_file(root/name),b=open_file(ref/name);
        std::string s,t;Errors errors;
        while(a>>s){
            require(bool(b>>t),"Short reference: "+name);
            double x,y;
            if(numeric(s,x)){
                require(numeric(t,y),"Non-numeric reference: "+name);
                if(exact)require(x==y,"Integer mismatch: "+name);
                errors.add(x,y);
            } else require(s==t,"Different tokens: "+name+" "+s+"/"+t);
        }
        require(!(b>>t),"Long reference: "+name);
        errors.print(name);
    };
    std::cout<<"file,count,max_abs,position_1based,max_rel_nonzero,zero_ref_mismatches,relative_L2\n";
    for(auto file:{"inversion.node","forward.node","inversion.ele","forward.ele","inversion.neigh"}){
        std::string name="input/"+std::string(file);
        auto a=open_file(root/name),b=open_file(ref/name);
        const bool node=name.find(".node")!=std::string::npos;
        const int columns=node?4:(name.find(".ele")!=std::string::npos?5:4);
        int count=int(number(a));require(number(b)==count,"Mesh counts: "+name);
        std::string tail;std::getline(a,tail);std::getline(b,tail);
        Errors e;
        for(int i=1;i<=count;i++)for(int j=1;j<=columns;j++){
            double x=number(a),y=number(b);
            if(!node||j==1||j==4)require(x==y,"Mesh index/marker: "+name);
            e.add(x,y);
        }
        e.print(name);
    }
    auto p=parameters(root),q=parameters(ref);
    Errors rho,lambda;rho.add(p[0],q[0]);lambda.add(p[1],q[1]);
    rho.print("initial_model");lambda.print("initial_lmd");
    for(auto file:{"frequency.txt","inversion_settings.txt","model_attribute.poly","model_refinement.poly"})
        compare_file("input/"+std::string(file),true);
    compare_file(fs::exists(root/"input/r0_obs.txt")?"input/r0_obs.txt":"input/observed_data.txt");
    for(auto file:{"x_FWD_model.dat","y_FWD_model.dat","color_FWD_model.dat"})compare_file("input/"+std::string(file));
    compare_file("output/RMS.txt");
    for(int i=1;i<=30;i++)
        for(auto file:{"r0_fwd.txt","x_INV_model.dat","y_INV_model.dat","color_INV_res.dat","output_resistivity.vtk"})
            compare_file(std::to_string(i)+"/"+file);
}
int wmain(int argc,wchar_t** argv) try {
    require(argc==2||argc==3,"Usage: check_results.exe RUN_DIR [REFERENCE_DIR]");
    std::cout<<std::setprecision(17);
    check_run(argv[1]);
    if(argc==3){check_run(argv[2]);compare(argv[1],argv[2]);}
    return 0;
} catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
