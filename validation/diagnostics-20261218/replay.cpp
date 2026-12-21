#include "audit.h"
#include <thread>
#include <chrono>
int main(int argc,char** argv) try{
  set_lp64();int m=17764,n=1218;
  INV_number_element=INV_number_neigh=m;number_obsdata=n;flag_res_pha=1;
  INV_element_neigh.allocate(m,3);INV_element_attribute.allocate(m,3);
  ifstream mapfile("../mapping.csv");string line;getline(mapfile,line);vector<int> air(m+1);
  for(int i=1;i<=m;i++){
    getline(mapfile,line);replace(line.begin(),line.end(),',',' ');istringstream row(line);int id;
    row>>id>>air[i]>>INV_element_neigh(i,1)>>INV_element_neigh(i,2)>>INV_element_neigh(i,3);check(row&&id==i,"map");}
  r0_obs_res.allocate(n);r0_obs_pha.allocate(n);r0_forward_res.allocate(n);r0_forward_pha.allocate(n);
  for(int a=1;a<argc;a++){
    // step source, J source, residual source, weight source
    string key=argv[a];int t=stoi(key.substr(0,2));char base=key[2], jac=key[3], res=key[4], wt=key[5];
    auto x=model(base,t),target=model(base,t+1);
    for(int i=1;i<=m;i++)INV_element_attribute(i,1)=air[i]?1e16:x[i];
    auto setData=[&](char c){
        auto obs=response(c,0),fw=response(c,t);for(int i=1;i<=n;i++){
          r0_obs_res(i)=obs[i];r0_obs_pha(i)=obs[n+i];r0_forward_res(i)=fw[i];r0_forward_pha(i)=fw[n+i];}};
    setData(wt);data_covariance(n,Cd);setData(res);
    double l=thermal(base,t+1);
    auto file="../J"+string(1,jac)+to_string(t)+".bin";
    for(int w=0;w<900&&(!fs::exists(file)||fs::file_size(file)!=uintmax_t(2436)*17764*8);w++)this_thread::sleep_for(chrono::seconds(1));
    loadJ(sensitivity_TEM,jac+to_string(t));model_covariance(m,Cm);
    cerr<<"solve "<<key<<" lambda="<<l<<endl;
    Gauss_Newton(l,sensitivity_TEM,Cd,Cm,delta_m);
    Cd.release();Cm.release();sensitivity_TEM.release();
    auto out=output("../step"+key+".csv");out<<setprecision(17)<<"cell,old,delta_log10,new,archive\n";
    double de=0,no=0,ma=0;int lo=0,hi=0;
    for(int i=1;i<=m;i++)if(!air[i]){
      double u=delta_m(i);check(isfinite(u),"nonfinite");double f=pow(10.,u);lo+=f<.5;hi+=f>1.5;
      double y=x[i]*clamp(f,.5,1.5);
      de+=square(y-target[i]);no+=square(target[i]);ma=max(ma,abs(y-target[i]));
      out<<i<<","<<x[i]<<","<<u<<","<<y<<","<<target[i]<<"\n";
    }
    cerr<<key<<" l2="<<sqrt(de/no)<<" max="<<ma<<" low="<<lo<<" high="<<hi<<endl;
    cout<<key<<" "<<sqrt(de/no)<<" "<<ma<<" "<<lo<<" "<<hi<<endl;
  }
}catch(exception& e){cerr<<e.what()<<endl;return 1;}
