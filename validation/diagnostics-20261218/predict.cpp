#include "audit.h"
#include <thread>
#include <chrono>
int main()try{
 setup();auto out=output("predict.csv");out<<"start,case,rms,TE_rho_MS,TM_rho_MS,TE_phase_MS,TM_phase_MS\n";
 auto obs=response('C',0);for(int t:{13,12})for(string code:{"CCCC","CCFF","CFCC"}){
   string name="../step"+to_string(t)+code+".csv";
   for(int i=0;i<600&&!fs::exists(name);i++)this_thread::sleep_for(chrono::seconds(1));
   this_thread::sleep_for(chrono::seconds(1));
   ifstream in(name);string line;getline(in,line);V x=model('C',t);int n=0;
   while(getline(in,line)){
     replace(line.begin(),line.end(),',',' ');istringstream row(line);int id;double old,step,next,archive;
     row>>id>>old>>step>>next>>archive;check(row&&old==x.at(id),"cell");x[id]=next;n++;
   }
   check(n==14227,"number of cells");install(x);
   V a(4);for(int i=1;i<=number_frequency;i++){
     MT_FW(frequency(i),solution_u_TE,solution_u_TM);
     postprocess(frequency(i),solution_u_TE,solution_u_TM);
     for(int tm:{0,1})for(int j=1;j<=21;j++){
       int k=tm*609+(i-1)*21+j;
       a[tm]+=square(log10(tm?res_surface_TM(j):res_surface_TE(j))-log10(obs[k]));
       a[tm+2]+=square(((tm?pha_surface_TM(j):pha_surface_TE(j))-obs[k+1218])/obs[k+1218]);
     }
   }
   double ms=0;for(auto& z:a){z/=2436;ms+=z;}
   out<<t<<","<<code<<","<<sqrt(ms);for(auto z:a)out<<","<<z;out<<endl;cerr<<t<<code<<" "<<sqrt(ms)<<endl;
 }
}catch(exception& e){cerr<<e.what()<<endl;return 1;}
