#include "audit.h"
void readmesh(string name){
 ifstream nodes("../conforming/"+name+".1.node"),els("../conforming/"+name+".1.ele");
 int id,b,c,d;nodes>>FWD_number_node>>b>>c>>d;check(nodes&&b==2&&c==0&&d==1,"nodes");
 els>>FWD_number_element>>c>>d;check(els&&c==3&&d==1,"elements");
 FWD_node_XY.allocate(FWD_number_node,2);FWD_node_attribute.allocate(FWD_number_node);
 for(int i=1;i<=FWD_number_node;i++){
   nodes>>id>>FWD_node_XY(i,1)>>FWD_node_XY(i,2)>>FWD_node_attribute(i);check(nodes&&id==i,"node id");}
 FWD_element_node.allocate(FWD_number_element,3);FWD_element_attribute.allocate(FWD_number_element,3);
 for(int i=1;i<=FWD_number_element;i++){
   double label; // Triangle may interpolate this unused label. Layers are assigned by depth below.
   els>>id>>FWD_element_node(i,1)>>FWD_element_node(i,2)>>FWD_element_node(i,3)>>label;check(els&&id==i,"element id");
   double lo=1e9,hi=-1e9;
   for(int j=1;j<=3;j++){double y=FWD_node_XY(FWD_element_node(i,j),2);lo=min(lo,y);hi=max(hi,y);}
   check(!(lo<0&&hi>0),"air crossing");
   if(name=="layers")for(int y:{-450,-650})check(!(lo<y&&hi>y),"layer crossing");
   FWD_element_attribute(i,1)=lo>=0?1e16:100;FWD_element_attribute(i,2)=0;FWD_element_attribute(i,3)=1;
 }
 mesh_info1::left=bottom=-20000;mesh_info1::right=top=20000;flag_method="MT";displacement_currents=0;
 I a=FWD_element_node;matrix_change(FWD_number_element,3,a,FWD_number_node,size_csr_value,csr_value_TE,csr_value_TM,csr_row,csr_col);
 preprocess_for_BC(boundary_left_node,boundary_right_node,boundary_surface_node,boundary_bottom_node,boundary_left_element,boundary_right_element);
 preprocess_for_surface(surface_node_number,surface_node,surface_node_element,node_partial);
 check(surface_node_number==21,"station count");
 for(int j=1;j<=21;j++)for(int k=1;k<=4;k++){
  int nd=node_partial(j,k);check(FWD_node_XY(nd,1)==100*(j-11)&&FWD_node_XY(nd,2)==1-k,"stencil");
 }
}
Z ref(double f,V rho){
 const double omu=2*constant1::pi*f*constant1::miu;
 Z z=sqrt(Z(0,omu*rho.back()));
 for(int k=int(rho.size())-2;k>=0;--k){
    Z w=sqrt(Z(0,omu*rho[k])),q=tanh(w/rho[k]*(k?200.:450.));
    z=w*(z+w*q)/(w+z*q);
 }return z;
}
int main()try{
 set_lp64();
 auto out=output("grid.csv");out<<"mesh,nn,ne,case,hz,x,mode,refR,refP,rho,phase,errPct,errDeg\n";
 Input in(archive+"input/frequency.txt");int nf;in.skip();in.skip();in.read(nf);in.skip();R freq(nf);in.list(freq,nf);
 for(string grid:{"layers","medium","fine"}){
  readmesh(grid);
  for(string name:{"2low","2high","3low","3high","uniform"}){
   if((name=="uniform")!=(grid!="layers"))continue;
   V r{100};if(name!="uniform"){r.push_back(name.find("low")!=string::npos?10:1000);if(name[0]=='3')r.push_back(100);}
   for(int i=1;i<=FWD_number_element;i++){
      double depth=0;for(int j=1;j<=3;j++)depth-=FWD_node_XY(FWD_element_node(i,j),2)/3;
      FWD_element_attribute(i,1)=depth<0?1e16:r[min(int(r.size())-1,int(depth>450)+int(depth>650))];
   }
   for(int i=1;i<=nf;i++){
     double f=freq(i);Z z=ref(f,r);double refR=norm(z)/(2*constant1::pi*f*constant1::miu),refP=arg(z)*180/constant1::pi;
     MT_FW(f,solution_u_TE,solution_u_TM);postprocess(f,solution_u_TE,solution_u_TM);
     for(int j=1;j<=21;j++)for(int tm:{0,1}){
       double a=tm?res_surface_TM(j):res_surface_TE(j),p=tm?pha_surface_TM(j):pha_surface_TE(j);
       check(isfinite(a)&&isfinite(p),"invalid");
       out<<grid<<","<<FWD_number_node<<","<<FWD_number_element<<","<<name<<","<<f<<","<<100*(j-11)<<","<<(tm?"TM":"TE")<<","<<refR<<","<<refP<<","<<a<<","<<p<<","<<100*abs(a/refR-1)<<","<<abs(p-refP)<<"\n";
     }out.flush();
   }
   cerr<<grid<<" "<<name<<" done\n";
  }
 }
}catch(exception& e){cerr<<e.what()<<endl;return 1;}
