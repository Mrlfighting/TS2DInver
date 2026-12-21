#include "audit.h"
#include <array>
using Block=array<double,84>;
Block forward(const V& x,double hz){
    install(x);MT_FW(hz,solution_u_TE,solution_u_TM);postprocess(hz,solution_u_TE,solution_u_TM);
    Block b;for(int j=1;j<=21;j++){
        b[j-1]=log(res_surface_TE(j));b[j+20]=log(res_surface_TM(j));
        b[j+41]=pha_surface_TE(j)*constant1::pi/180.;b[j+62]=pha_surface_TM(j)*constant1::pi/180.;
    }return b;
}
int main(int argc,char** argv)try{
 setup();auto file=output("derivatives.csv");
 file<<"start,dir,h,hz,x,block,Jv,central,plus,minus\n";
 auto base=output("baseline.csv");base<<"start,hz,x,block,calculated,stored\n";
 for(int t:{13,12}){
   if(argc>1&&stoi(argv[1])!=t)continue;
   V x=model('C',t),f=model('F',t),next=model('C',t+1),stored=response('C',t);
   int s=FWD_INV_element(surface_node_element(11));
   vector<pair<string,V>> dirs;
   for(int k:{s,315,4204,5920,5944}){
      V v(x.size());v[k]=1.;dirs.push_back({to_string(k),v});
   }
   for(int z:{0,1,2}){
     V v(x.size());double peak=0;
     for(int i=1;i<=17764;i++){
       double xx=0,yy=0;for(int j=1;j<=3;j++){xx+=INV_node_XY(INV_element_node(i,j),1)/3;yy+=INV_node_XY(INV_element_node(i,j),2)/3;}
       if(INV_element_attribute(i,1)>1e10||abs(xx)>=1100||yy<=-1500)continue;
       v[i]=z<2?log10((z?next[i]:f[i])/x[i]):sin(1.3721*i);
       peak=max(peak,abs(v[i]));
     }
     for(double& a:v)a/=peak;
     dirs.push_back({z==0?"version":z==1?"update":"distributed",v});
   }
   string id="C"+to_string(t);R a;
   for(int i:{1,21,27,29,11}){
     if(t==13&&i==11) continue;
     double hz=frequency(i);auto b=forward(x,hz);
     for(int k=0;k<84;k++){
       int row=k/21*609+(i-1)*21+k%21+1;
       double ref=k<42?log(stored[row]):stored[row]*constant1::pi/180.;
       base<<t<<","<<hz<<","<<100*(k%21-10)<<","<<k/21<<","<<b[k]<<","<<ref<<"\n";
     }
     base.flush();
     for(auto& [name,v]:dirs){
       for(double h:{0.001,0.0003}){
         V xp=x,xm=x;for(int j=1;j<=17764;j++){xp[j]*=pow(10.,h*v[j]);xm[j]*=pow(10.,-h*v[j]);}
         auto p=forward(xp,hz),m=forward(xm,hz);
         if(!a.size())loadJ(a,id);
         for(int k=0;k<84;k++){
           int row=k/21*609+(i-1)*21+k%21+1;double jv=0;
           for(int j=1;j<=17764;j++)jv+=a(row,j)*v[j];
           double der=(p[k]-m[k])/(2*h);check(isfinite(jv)&&isfinite(der),"nonfinite");
           file<<t<<","<<name<<","<<h<<","<<hz<<","<<100*(k%21-10)<<","<<k/21<<","<<jv<<","<<der<<","<<p[k]<<","<<m[k]<<"\n";
         }
         file.flush();
       }
     }
     cerr<<"FD "<<id<<" "<<hz<<endl;
   }
 }
}catch(exception& e){cerr<<e.what()<<endl;return 1;}
