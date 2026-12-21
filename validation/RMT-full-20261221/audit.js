'use strict';
const {cases,history,mesh,split,lines,write,readResp,summary,sum,sq,vtk}=require('./models');
const fs=require('fs'),crypto=require('crypto'),assert=require('assert');
const final=process.argv.includes('--final'),out=final?'results':'progress';
const csv=path=>{const [head,...data]=lines(path).map(l=>l.split(','));
 return data.map(row=>Object.fromEntries(head.map((key,i)=>[key,row[i]])))};
const rows=csv(out+'/iteration.csv'),proof=[],hashlist=[],formula=[],checks=[],test=[],tail=[],settings=[],matlab=[];
const control=[];
const hash=file=>crypto.createHash('sha256').update(fs.readFileSync(file)).digest('hex').toUpperCase();
const stamp=(id,k,f)=>{let h=hash(f);hashlist.push([id,k,f,h]);return h};
for(const f of ['common/compare.cpp','common/compare.exe','../../build/libiag_core.a','../../examples/mkl_rt.2.dll','../../src/main.cpp','../../src/I_sensitivity.cpp','../../src/F_postprocess.cpp','E:/RMT_res/2DMTRMT_inversion-6/src/main.f90','E:/RMT_res/2DMTRMT_inversion-6/src/I_sensitivity.f90','E:/RMT_res/2DMTRMT_inversion-6/src/F_postprocess.f90'])stamp('all','context',f);
for(let id of cases){
 const d=history(id),m=mesh(id),n=lines(id+'/hashes.csv').slice(1);
 for(let l of n){
  let [,expected,src]=l.replaceAll('"','').split(','),base=src.split('\\').at(-1);
  assert.equal(stamp(id,'source',src),expected);
  if(base!=='iag.exe')assert.equal(stamp(id,'copy',id+'/input/'+base),expected);
 }
 const clean=f=>lines(id+'/input/'+f).filter(l=>l&&!l.startsWith('#')).slice(1).map(split);
 // Confirm consistency of the two input meshes independently, by equal regional areas.
 const nodes=[null,...clean('forward.node')],el=clean('forward.ele'),ar={};
 for(const [,i,j,k,r] of el){let [[,a,b],[,c,d],[,e,f]]=[nodes[i],nodes[j],nodes[k]];
   ar[r]=(ar[r]||0)+Math.abs((c-a)*(f-b)-(d-b)*(e-a))/2;}
 const regs=[...new Set(m.cells.map(c=>c.r))];
 const attrs=Object.fromEntries(clean('model_attribute.poly').map(a=>a.slice(0,2)));
 const fwd=el.map(([id,i,j,k,r])=>({id,verts:[i,j,k],rho:attrs[r],x:(nodes[i][1]+nodes[j][1]+nodes[k][1])/3,y:(nodes[i][2]+nodes[j][2]+nodes[k][2])/3}));
 assert.equal(regs.length,Object.keys(ar).length);
 for(const r of regs){
  let cells=m.cells.filter(c=>c.r===r),s=sum(cells.map(c=>c.area));
  assert(Math.abs(s-ar[r])<1e-8*s);
  checks.push([id,r,cells[0].rho,cells.length,el.filter(c=>c[4]===r).length,s,ar[r],ar[r]-s]);
 }
 const winner=v=>rows.find(r=>r.case===id&&r.version===v&&r.selected==='true');
 const ft=+winner('F').iteration,ct=+winner('C').iteration;
 const points=csv('common/'+id+'/points-'+ft+'.csv').sort((a,b)=>(a.mode==='TM')-(b.mode==='TM')||a.Hz-b.Hz||a.station-b.station);
 assert(points.every(p=>p.method==='RMT'&&p.displacement==='1'));
 assert(clean('model_attribute.poly').every(a=>a[2]===1));
 const raw=readResp(id+'/input/r0_obs.txt'),ref=readResp(d+'/input/r0_obs.txt');
 const testFile='common/cpp-'+id+'/points-'+ct+'.csv';
 const reread=csv(testFile).sort((a,b)=>(a.mode==='TM')-(b.mode==='TM')||a.Hz-b.Hz||a.station-b.station);
 const recorded=readResp(id+'/'+ct+'/r0_fwd.txt',ct),delta=[],phi=[];
 assert.equal(reread.length,1050);
 for(let i=0;i<1050;i++){
   const q=reread[i];
   assert(q.method==='RMT'&&q.displacement==='1'&&+q.iteration===ct&&+q.Hz===+points[i].Hz&&q.mode===points[i].mode&&q.station===points[i].station&&q.x===points[i].x&&q.y===points[i].y);
   assert(+q.rho_ref===recorded[i][0]&&+q.phi_ref===recorded[i][1]);
   delta.push(100*Math.abs(q.rho_cpp/q.rho_ref-1));phi.push(Math.abs(q.phi_cpp-q.phi_ref));
 }
 stamp(id,'recheck',testFile);stamp(id,'rescore','common/'+id+'/points-'+ft+'.csv');
 control.push([id,ct,1050,sum(delta)/1050,Math.max(...delta),sum(phi)/1050,Math.max(...phi)]);
 const fixed=points.map(p=>[+p.rho_cpp,+p.phi_cpp]),saved=points.map(p=>[+p.rho_ref,+p.phi_ref]);
 for(let [label,calc,orig] of [['observed',raw,ref],['historical-'+ft,fixed,saved]]){
  let set=[];
  for(let i=0;i<1050;i++){
   let p=points[i];assert.equal(p.mode,i<525?'TE':'TM');assert.equal(+p.station,i%21+1);assert.equal(+p.Hz,m.freq[Math.floor(i%525/21)]);
   if(p.mode==='TE'&&p.station==='1')continue;
   const rho=calc[i][0],old=orig[i][0],eps=+points[i-(p.mode==='TE'?1:0)].eps_Fm;
   const den=1-sq(2*Math.PI*p.Hz*eps*rho);
   assert(den>0&&old>0);
   const value=rho/Math.sqrt(den),a=100*Math.abs(rho/old-1),b=100*Math.abs(value/old-1);
   set.push([a,b]);test.push([id,label,p.mode,p.Hz,p.station,rho,old,eps,value,a,b]);
  }
  assert.equal(set.length,1025);
  formula.push([id,label,set.length,...[0,1].flatMap(k=>[sum(set.map(x=>x[k]))/set.length,Math.max(...set.map(x=>x[k]))])]);
 }
 const read=(dir,t)=>vtk(dir+'/'+t+'/output_resistivity.vtk',m);
 for(const [u,v] of [[ft,ct],[ft,ft],[ct,ct],[10,10],[13,13],[14,14],[15,15],[15,30],[ft,30]]){
  if(!rows.some(r=>r.case===id&&r.version==='C'&&+r.iteration===v)||tail.some(t=>t[0]===id&&t[1]===u&&t[2]===v))continue;
  const a=read(d,u),b=read(id,v),get=(t,ver)=>rows.find(r=>r.case===id&&r.version===ver&&+r.iteration===t);
  let g=summary(m.roi,b,a),f=get(u,'F'),c=get(v,'C');
  tail.push([id,u,v,f.RMS_log,c.RMS_log,f.central_logRMSE,c.central_logRMSE,g.lg,g.l2,g.mae]);
 }
 for(const [loc,version] of [[d,'F'],[id,'C']]){
  const seq=rows.filter(r=>r.case===id&&r.version===version);
  let max=Math.max(...seq.map(r=>+r.absDiff));
  assert(Number.isFinite(max)&&max<1e-10);
  let logged=fs.existsSync(loc+'/finished.csv')?lines(loc+'/finished.csv')[0].split(',')[0]:'unknown';
  const time=lines(loc+(fs.existsSync(loc+'/output/time.txt')?'/output/time.txt':'/time.txt'));
  const init=+time[0].split(/\s+/).at(-1),lmd=+time[1].split(/\s+/).at(-1),mean=sum((version==='C'?raw:ref).map(v=>v[0]))/1050;
  assert(Math.abs(init-mean)<1e-8);
  const [width,depth]=version==='F'?[600,500]:[1000,1000];
  const inside=z=>z.rho<1e10&&Math.abs(z.x)<width&&z.y>-depth;
  const fv=fwd.filter(inside),iv=m.cells.filter(inside);
  settings.push([id,version,init,mean,lmd,width,depth,fv.length,iv.length,m.earth.filter(z=>Math.abs(z.x)<(version==='F'?1000:1100)&&z.y>-(version==='F'?1000:1500)).length]);
  function verify(folder,kind,t,group,pts,values){
   let [x,y,r]=['x_'+kind+'_model','y_'+kind+'_model','color_'+kind+(kind==='FWD'?'_model':'_res')].map(name=>lines(folder+'/'+name+'.dat').map(split));
   assert(x.length===group.length&&y.length===group.length&&r.length===group.length,folder+' number of cells '+x.length+' / '+group.length);
   let dx=0,dv=0;
   for(let i=0;i<group.length;i++){
    const z=group[i];
    for(let k=0;k<3;k++){
     const v=pts[z.verts[k]];
     dx=Math.max(dx,Math.abs(v[1]-x[i][k]),Math.abs(v[2]-y[i][k]));
    }
    dv=Math.max(dv,Math.abs(r[i][0]/(values?values[z.id]:z.rho)-1));
   }
   assert(dx<1e-8&&dv<1e-11,folder+' DAT '+dx+' / '+dv);
   matlab.push([id,version,kind,t,group.length,dx,dv]);
  }
  verify(loc+'/input','FWD',0,fv,nodes);
  for(let r of seq)if(final||r.selected==='true')verify(loc+'/'+r.iteration,'INV',r.iteration,iv,m.p,read(loc,r.iteration));
  if(final){
    for(let f of ['output/RMS.txt','input/r0_obs.txt',...seq.flatMap(r=>[r.iteration+'/r0_fwd.txt',r.iteration+'/output_resistivity.vtk'])])stamp(id,version,loc+'/'+f);
    if(version==='C'){
      for(let r of seq)assert(/Time of operation was/.test(lines(id+'/'+r.iteration+'/time-iter.txt').at(-1)));
      for(let f of ['iag.log','iag.err','output/time.txt'])stamp(id,version,loc+'/'+f);
    }
  }
  proof.push([id,version,seq.length,seq.length*1050,max,m.cells.length,el.length,m.roi.length,logged]);
 }
 if(final){
   let path=out+'/'+id+'/';assert.deepEqual(vtk(path+'truth.vtk',m),m.truth);
   const v=lines(path+'compare.vtk'),tags=v.flatMap((l,i)=>l.startsWith('SCALARS ')?[i]:[]);
   assert.equal(tags.length,7);const f=read(d,ft),c=read(id,ct);
   for(let i of tags){
    const tag=v[i].split(' ')[1];
    for(let z of m.cells){
     let k=z.id;
     const want={true_R:z.rho,central:+z.central,region:z.r,is_ground:+(z.rho<1e10),cpp_R:c[k],archive_R:f[k],log10_C_over_F:z.rho<1e10?Math.log10(c[k]/f[k]):0};
     assert.equal(+v[i+1+k],want[tag]);
    }
   }
   for(let name of fs.readdirSync(path))stamp(id,'selected',path+name);
 }
}
const save=(key,h,r)=>write(out+'/'+key,h,r);
save('audit','case,version,steps,responses,max_abs_RMS_diff,inverse_cells,forward_cells,central_cells,process_exit',proof);
save('control','case,C_step,n,avg_R_pct,max_R_pct,avg_phase_deg,max_phase_deg',control);
save('dat-check','case,version,mesh,step,triangles,max_coord_diff_m,max_R_relative_diff',matlab);
save('start','case,version,initial_R,obs_mean,initial_lmd,plot_half_width,plot_depth,fwd_plot_cells,inv_plot_cells,geometric_TEM_window_ground_cells',settings);
save('mesh-check','case,region,rho,n_inverse,n_forward,area_inverse,area_forward,delta_area',checks);
save('diagnosis','case,object,n,direct_mean_pct,direct_max_pct,converted_mean_pct,converted_max_pct',formula);
save('diagnosis-points','case,object,mode,Hz,station,cpp_R,archive_R,eps_Fm,diagnostic_R,direct_abs_pct,converted_abs_pct',test);
save('rounds','case,F_iteration,C_iteration,F_RMS,C_RMS,F_truth_dex,C_truth_dex,C_F_dex,C_F_L2_pct,C_F_MAE',tail);
save('sha256','case,source,file,sha256',hashlist);
console.log('Checks complete',proof.length,'traces,',hashlist.length,'file hashes,',test.length,'formula checks');

