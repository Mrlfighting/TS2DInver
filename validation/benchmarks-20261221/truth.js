'use strict';
const fs=require('fs'),assert=require('assert');process.chdir(__dirname);
const lines=f=>fs.readFileSync(f,'utf8').trim().split(/\r?\n/);
const base='../TEM-14-20261218/',ref='E:/2DMTRMT_inversion/examples/';
function triangles(f){let a=lines(base+'input/inversion.'+f);return [null,...a.slice(1,1+Number(a[0].trim().split(/\s+/)[0])).map(s=>s.trim().split(/\s+/).map(Number))]}
const p=triangles('node'),e=triangles('ele');
const regions=new Map(lines(base+'input/model_attribute.poly').slice(4).map(s=>s.trim().split(/\s+/).map(Number)).filter(a=>a.length===4).map(r=>[r[0],r[1]]));
assert(regions.get(4)===10&&regions.get(1)===100&&regions.get(2)===100);
const sum=a=>a.reduce((u,v)=>u+v,0),sq=x=>x*x;
const cells=e.slice(1).map(([id,i,j,k,r])=>{
  let [,a,b]=p[i],[,c,d]=p[j],[,g,h]=p[k];let x=(a+c+g)/3,y=(b+d+h)/3;
  return {id,r,x,y,area:Math.abs((c-a)*(h-b)-(d-b)*(g-a))/2,rho:regions.get(r)}
});
const block=cells.filter(c=>c.r===4);assert.equal(block.length,614);assert(Math.abs(sum(block.map(c=>c.area))-200000)<1e-5);
const read=(dir,t)=>{
 const v=lines(dir+t+'/output_resistivity.vtk'),i=v.findIndex(v=>v.includes('LOOKUP_TABLE'));
 const a=[0,...v.slice(i+1).map(Number)];assert.equal(a.length,e.length);return a;
}
let out=['iteration,version,zone,n,area_m2,areaMeanRho,areaMeanTruth,areaWeightedAbsErrorOhmM,areaWeightedRelL2pct,areaLog10RMSE,areaPctWithinFactor2,areaPctBelowGeometricMidpoint'];
for(let t=1;t<=14;t++)for(let [id,dir] of [['F',ref],['C',base]]){
 const a=read(dir,t);
 for(let [zone,sub] of [['block',block],['near_background',cells.filter(c=>c.r===1)],['central',cells.filter(c=>c.r===1||c.r===4)]]){
   let area=sum(sub.map(c=>c.area)),mean=fn=>sum(sub.map(c=>c.area*fn(c,a[c.id])))/area;
   let r=[t,id,zone,sub.length,area,mean((c,v)=>v),mean(c=>c.rho),mean((c,v)=>Math.abs(v-c.rho)),100*Math.sqrt(mean((c,v)=>sq(v-c.rho))/mean(c=>sq(c.rho))),Math.sqrt(mean((c,v)=>sq(Math.log10(v/c.rho)))),100*mean((c,v)=>v>=c.rho/2&&v<=c.rho*2?1:0),100*mean((c,v)=>v<Math.sqrt(100*10)?1:0)];
   assert(r.slice(3).every(Number.isFinite));out.push(r.join(','));
   if([10,13,14].includes(t))console.log(t,id,zone,...r.slice(5).map(v=>v.toFixed(4)));
 }
}
fs.writeFileSync('truth.csv',out.join('\n')+'\n');

