#include "../diagnostics-20261218/audit.h"
void restore(const string& file){
 ifstream in(file); string s; int n,k,q; double x,y,z;
 while((in>>s)&&s!="POINTS"){}
 in>>n>>s;check(in&&n==INV_number_node,"vtk points");
 for(int i=1;i<=n;i++){
   in>>x>>y>>z; check(in&&abs(x-INV_node_XY(i,1))<1e-8&&abs(y-INV_node_XY(i,2))<1e-8&&z==0,"vtk coordinates");
 }
 in>>s>>n>>k;check(in&&s=="CELLS"&&n==INV_number_element,"vtk cells");
 for(int i=1;i<=n;i++){
   in>>q;check(q==3,"triangle");
   for(int j=1;j<=3;j++){in>>q;check(in&&q+1==INV_element_node(i,j),"cell numbering");}
 }
 while((in>>s)&&s!="LOOKUP_TABLE"){}in>>s;check(in&&s=="default","lookup");
 for(int i=1;i<=n;i++){
   in>>x;check(in&&x>0&&isfinite(x),"vtk value");
   if(INV_element_attribute(i,1)<1e10)INV_element_attribute(i,1)=x;
 }
 check(!(in>>s),"multiple vtk");
 for(int i=1;i<=FWD_number_element;i++)FWD_element_attribute(i,1)=INV_element_attribute(FWD_INV_element(i),1);
}
int main()try{
 check(fs::exists("reference/isolate.marker")&&!fs::exists("input"),"fresh dir");
 set_lp64();mesh_info();
 I el=FWD_element_node;
 matrix_change(FWD_number_element,3,el,FWD_number_node,size_csr_value,csr_value_TE,csr_value_TM,csr_row,csr_col);
 preprocess_for_BC(boundary_left_node,boundary_right_node,boundary_surface_node,boundary_bottom_node,boundary_left_element,boundary_right_element);
 preprocess_for_surface(surface_node_number,surface_node,surface_node_element,node_partial);
 Input settings("inversion_settings.txt");settings.skip();settings.skip();settings.read(flag_method);settings.skip();settings.read(flag_mode);
 int phase,data,noise;settings.skip();settings.read(phase);settings.skip();settings.read(data);settings.skip();settings.read(noise);
 check((flag_method=="MT"||flag_method=="RMT")&&(flag_mode=="TE"||flag_mode=="TEM")&&phase==1&&!data&&!noise,"synthetic only");
 int m=surface_node_number*number_frequency,nn=m*(flag_mode=="TEM"?2:1);
 for(int t:{0,10,13,14}){
    string prefix="reference/"+to_string(t);
    if(!fs::exists(prefix+".txt"))continue;
    if(t)restore(prefix+".vtk");
    ifstream in(prefix+".txt");int n=0;string h;in>>h>>n;check(in&&h=="number"&&n==nn,"count");
    V ar(n),ph(n);
    for(int i=0;i<n;i++){
      if(t){int x;in>>x;check(x==t,"iteration");}
      in>>ar[i]>>ph[i];check(in&&ar[i]>=0&&isfinite(ar[i])&&isfinite(ph[i]),"reference response");
    }
    check(!(in>>h),"multiple outputs");
    auto out=output("points-"+to_string(t)+".csv");out<<setprecision(17);
    out<<"method,displacement,iteration,mode,Hz,station,x,y,rho_ref,rho_cpp,phi_ref,phi_cpp,err_pct,err_deg,eps_Fm\n";
    for(int i=1;i<=number_frequency;i++){
      MT_FW(frequency(i),solution_u_TE,solution_u_TM);postprocess(frequency(i),solution_u_TE,solution_u_TM);
      for(int j=1;j<=surface_node_number;j++)for(int tm=0;tm<nn/m;tm++){
        int k=(i-1)*surface_node_number+j-1+tm*m;
        double r=tm?res_surface_TM(j):res_surface_TE(j),p=tm?pha_surface_TM(j):pha_surface_TE(j);
        check(isfinite(p)&&isfinite(r)&&r>0,"invalid response");
        out<<flag_method<<","<<displacement_currents<<","<<t<<","<<(tm?"TM":"TE")<<","<<frequency(i)<<","<<j<<","<<FWD_node_XY(surface_node(j),1)<<","<<FWD_node_XY(surface_node(j),2)<<","<<ar[k]<<","<<r<<","<<ph[k]<<","<<p<<",";
        if(ar[k]>0)out<<abs(r/ar[k]-1)*100;else out<<"NA";
        out<<","<<abs(p-ph[k])<<","<<FWD_element_attribute(surface_node_element(j),2)<<"\n";
      }
      out.flush();
    }
    cerr<<fs::current_path().filename().string()<<" "<<t<<" "<<n<<" ok\n";
 }
}catch(exception& e){cerr<<e.what()<<endl;return 1;}
