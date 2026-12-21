'use strict';
// Read-only model and response readers. Matching is verified against the copied Triangle mesh.
const fs=require("fs"),path=require("path"),assert=require("assert");
process.chdir(__dirname);
const files={high2:"high2",block:"something/block/block2",complex:"complex2-z"};
const names={high2:"高阻体",block:"双异常体",complex:"复杂地形"};
const zones={high2:{1:"高阻覆盖层",2:"下伏背景",5:"深部高阻体"},block:{1:"背景",4:"左侧高阻体",5:"右侧低阻体"},complex:{1:"背景",5:"倾斜低阻体"}};
const cases=Object.keys(files);
const history=id=>"E:/RMT_res/2DMTRMT_inversion-6/examples/"+files[id];
const lines=f=>fs.readFileSync(f,"utf8").trim().split(/\r?\n/).map(l=>l.trim());
const split=s=>s.trim().split(/\s+/).map(v=>Number(v.replace(/[dD]/g,'e')));
const clean=f=>lines(f).filter(l=>l.length&&!l.startsWith("#"));
const write=(f,header,rows)=>fs.writeFileSync(f+".csv","\uFEFF"+header+"\n"+rows.map(row=>row.join(",")).join("\n")+"\n");
const sum=a=>a.reduce((s,v)=>s+v,0),sq=x=>x*x;
function mesh(id) {
 const d=id+"/input/";
 const n=clean(d+"inversion.node"),e=clean(d+"inversion.ele"),attr=clean(d+"model_attribute.poly");
 const p=[null,...n.slice(1).map(split)],els=e.slice(1).map(split);
 assert.equal(p.length-1,split(n[0])[0]);assert.equal(els.length,split(e[0])[0]);
 const a=new Map(attr.slice(1).map(row=>split(row).slice(0,2)));
 assert.equal(a.size,split(attr[0])[0]);
 const cells=els.map(([idx,i,j,k,r],u)=>{
   assert.equal(idx,u+1);
   const corners=[p[i],p[j],p[k]],[[,x,y],[,b,c],[,f,g]]=corners;
   const area=Math.abs((b-x)*(g-y)-(c-y)*(f-x))/2,rho=a.get(r);
   assert(area>0&&rho>0);
   return {id:idx,verts:[i,j,k],r,x:(x+b+f)/3,y:(y+c+g)/3,area,rho,central:Object.hasOwn(zones[id],r)};
 });
 const earth=cells.filter(c=>c.rho<1e10),roi=earth.filter(c=>c.central);
 const groups={earth,central:roi,cpp_display:earth.filter(c=>Math.abs(c.x)<1000&&c.y>-1000)};
 for(let tag of Object.keys(zones[id]))groups["r"+tag]=roi.filter(c=>c.r===Number(tag));
 assert(roi.every(c=>c.x>-600&&c.x<600&&c.y>-500));
 assert(earth.every(c=>c.central||Math.abs(c.x)>=600||c.y<=-500));
 assert(Math.abs(sum(roi.map(c=>c.area))-600000)<.01);
 const stations=clean(d+"forward.node").slice(1).map(split).filter(r=>r[3]===99);
 const freq=clean(d+"frequency.txt").flatMap(split);assert.equal(freq.shift(),25);assert.equal(freq.pop(),1);
 assert.equal(freq.length,25);assert.equal(stations.length,21);
 return {p,cells,earth,roi,groups,stations,freq,truth:[0,...cells.map(c=>c.rho)]};
}
function vtk(file,m){
 const v=lines(file),at=key=>v.findIndex(l=>l.startsWith(key+" "));
 let ip=at("POINTS"),ic=at("CELLS"),is=at("LOOKUP_TABLE");
 assert(ip>0&&ic>ip&&is>ic,file);
 assert.equal(+v[ip].split(/\s+/)[1],m.p.length-1);
 assert.equal(+v[ic].split(/\s+/)[1],m.cells.length);
 for(let i=1;i<m.p.length;i++){
  const [x,y,z]=split(v[ip+i]);assert(Math.abs(x-m.p[i][1])<1e-8&&Math.abs(y-m.p[i][2])<1e-8&&z===0,file+" node "+i);
 }
 for(let c of m.cells){let q=split(v[ic+c.id]);assert(q[0]===3&&c.verts.every((n,i)=>q[i+1]===n-1),file+" cell "+c.id)}
 const vals=[0,...v.slice(is+1).map(Number)];assert.equal(vals.length,m.cells.length+1);
 return vals;
}
function readResp(file,t){
 const v=lines(file);assert.equal(v.length,1051,file);assert.equal(v[0].split(/\s+/).at(-1),'1050');
 return v.slice(1).map(l=>{let a=split(l);if(t)assert.equal(a.shift(),t,file);assert.equal(a.length,2);return a;});
}
function rms(pred,obs){
 const terms=pred.map(([r,p],i)=>[sq(Math.log10(r)-Math.log10(obs[i][0])),sq((p-obs[i][1])/obs[i][1])]);
 return Math.sqrt(sum(terms.map(([r,p])=>r+p))/2100);
}
function responseGap(a,b){
 let r=a.map((v,i)=>100*Math.abs(v[0]/b[i][0]-1)),p=a.map((v,i)=>Math.abs(v[1]-b[i][1]));
 return [sum(r)/r.length,Math.max(...r),sum(p)/p.length,Math.max(...p)];
}
function summary(g,a,b){
 const area=sum(g.map(c=>c.area));
 const mean=fn=>sum(g.map(c=>fn(a[c.id],b[c.id])*c.area))/area;
 const ma=mean(x=>x),mb=mean((x,y)=>y),lg=Math.sqrt(mean((x,y)=>sq(Math.log10(x/y))));
 return {area,ma,mb,mae:mean((x,y)=>Math.abs(x-y)),l2:100*Math.sqrt(mean((x,y)=>sq(x-y))/mean((x,y)=>y*y)),lg,fac:10**lg,meanLog:mean((x,y)=>Math.log10(x/y)),mape:100*mean((x,y)=>Math.abs(x/y-1)),mx:Math.max(...g.map(c=>Math.abs(a[c.id]-b[c.id])))};
}
function trace(dir,m,isArchive){
 const logFile=fs.existsSync(dir+"/output/RMS.txt")?dir+"/output/RMS.txt":dir+"/RMS.txt";
 if(!fs.existsSync(logFile))return [];
 const observed=readResp(dir+"/input/r0_obs.txt",0);
 assert(observed.every(([r,p])=>r>0&&Number.isFinite(r)&&p!==0&&Number.isFinite(p)));
 const logs=lines(logFile).slice(2).filter(l=>l.length);
 const out=[];
 for(let row of logs){
  const [t,value]=split(row),d=dir+"/"+t;
  if(!fs.existsSync(d+"/time-iter.txt")&&!isArchive)break;
  assert.equal(t,out.length+1);
  const pred=readResp(d+"/r0_fwd.txt",t),score=rms(pred,observed),model=vtk(d+"/output_resistivity.vtk",m);
  const valid=m.earth.every(c=>model[c.id]>0&&Number.isFinite(model[c.id]))&&Number.isFinite(score)&&Number.isFinite(value);
  if(valid)assert(Math.abs(value-score)<1e-10*Math.max(1,value),dir+" "+t+" "+value+" vs "+score);
  out.push({t,value,score,model,pred,valid});
 }
 return out;
}
const best=a=>a.filter(z=>z.valid&&z.t<=15).sort((a,b)=>a.value-b.value||a.t-b.t)[0];
module.exports={files,names,zones,cases,history,lines,split,write,sum,sq,mesh,vtk,readResp,rms,responseGap,summary,trace,best};
if(require.main===module)for(const id of cases){
 const m=mesh(id);
 for(const [name,g] of Object.entries(m.groups)) console.log(id,name,g.length,sum(g.map(c=>c.area)).toFixed(1),[...new Set(g.map(c=>c.rho))]);
 for(const d of [history(id),id]){
  const t=trace(d,m,d!==id);console.log(d,t.length,best(t)?.t,best(t)?.value,t.at(-1)?.value);
 }
}
