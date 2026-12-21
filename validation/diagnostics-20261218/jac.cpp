#include "audit.h"
int main() try{
    setup();check(number_obsdata==1218&&INV_number_element==17764,"dimensions");
    auto nodes=output("../mapping.csv");nodes<<"inv,air,n1,n2,n3\n";
    for(int i=1;i<=17764;i++)nodes<<i<<","<<(INV_element_attribute(i,1)>1e10)<<","<<INV_element_neigh(i,1)<<","<<INV_element_neigh(i,2)<<","<<INV_element_neigh(i,3)<<"\n";
    nodes.close();
    for(int t:{13,12})for(char c:{'C','F'}){
        string id=c+to_string(t);
        install(model(c,t));double l=thermal(c,t+1);
        cerr<<id<<" starting\n";
        Jacobian_TEM(t+1,l,sensitivity_TEM);
        ofstream out("../J"+id+".bin",ios::binary);
        check(bool(out.write((char*)sensitivity_TEM.data(),sensitivity_TEM.size()*8)),"save");
        out.close();sensitivity_TEM.release();cerr<<id<<" done\n";
    }
}catch(exception& e){cerr<<e.what()<<endl;return 1;}
