'use strict';
const fs=require('fs'),assert=require('assert');
const {names,zones,cases,history,lines,split,write,sum,sq,mesh,readResp,rms,responseGap,summary,trace,best}=require('./models');
const final=process.argv.includes('--final'),archiveOnly=process.argv.includes('--archive');
const out=archiveOnly?'precheck':final?'results':'progress';
fs.mkdirSync(out,{recursive:true});
const metrics=[],all=[],choice=[],compare=[],state=[],synthetic=[],historyRms=[],common=[];
const report={};
for(let id of cases){
 const d=history(id),m=mesh(id),f=trace(d,m,true),c=archiveOnly?[]:trace(id,m,false);
 const ff=best(f),cc=best(c),o1=readResp(d+'/input/r0_obs.txt'),o2=readResp(id+'/input/r0_obs.txt');
 assert(f.length===15&&f.every(r=>r.valid));
 if(final){
   assert.equal(c.length,30);assert(c.every(r=>r.valid));
   assert.equal(fs.statSync(id+'/iag.err').size,0);
   assert.equal(lines(id+'/output/RMS.txt').length,32);
   for(let file of ['iag.log','output/time.txt'])assert(/Time of operation was.*seconds/.test(lines(id+'/'+file).at(-1)));
   if(fs.existsSync(id+'/finished.csv'))assert(['unknown','0'].includes(lines(id+'/finished.csv')[0].split(',')[0]));
 }
 const models=[['F',f,ff],['C',c,cc]];
 const hist=lines(d+'/input/inversion_settings.txt').filter(l=>l&&!l.startsWith('#'));
 assert.equal(hist.slice(0,5).join(','),'RMT,TEM,1,0,0');
 synthetic.push([id,...responseGap(o2,o1),rms(o2,o1)]);
 const groupNames=Object.keys(m.groups);
 const metricsFor=(series,t,a,b)=>{
  const value={};
  for(const g of groupNames){
   const cells=m.groups[g],q=summary(cells,a,b);value[g]=q;
   metrics.push([id,series,t,g,cells.length,q.area,q.ma,q.mb,q.mae,q.l2,q.lg,q.fac,q.mape,q.mx]);
  }return value;
 };
 for(const [k,seq,v] of models){
  for(const z of seq){
   if(z.valid){
    z.regions=metricsFor(k+'-truth',z.t,z.model,m.truth);
    all.push([id,k,z.t,z.value,z.score,Math.abs(z.value-z.score),z.t<=15,z===v,z.regions.central.lg,z.regions.central.l2,z.regions.central.mae]);
   }else all.push([id,k,z.t,z.value,z.score,'invalid',z.t<=15,false,'','','']);
  }
  if(v)state.push([id,k,seq.length,v.t,v.value,v.regions.central.lg,v.regions.central.l2,seq[14]?.value,seq.at(-1).value,seq.filter(y=>!y.valid).length]);
 }
 console.log(id,'archived',ff.t,ff.value,'C++',c.length,'selected',cc?.t,cc?.value,'last',c.at(-1)?.value);
 if(!cc||archiveOnly)continue;
 for(let i=0;i<Math.min(c.length,f.length);i++){
  let x=c[i],y=f[i];if(!x.valid||!y.valid)continue;
  let r=metricsFor('C-F-same',x.t,x.model,y.model);
  historyRms.push([id,x.t,y.value,x.value,r.central.lg,r.central.l2,r.central.mae,...responseGap(x.pred,y.pred)]);
 }
 const gap=metricsFor('C-F-selected',cc.t+'-'+ff.t,cc.model,ff.model);
 const celldetail=m.earth.map(a=>{
   let y=ff.model[a.id],x=cc.model[a.id];return [a.id,a.r,a.central,a.x,a.y,a.area,a.rho,y,x,x-a.rho,y-a.rho,x-y,100*(x/y-1),Math.log10(x/y)];
 });
 write(out+'/'+id+'-cells','cell,region,central,x_m,y_m,area_m2,true_R,archive_R,cpp_R,cpp_minus_true,archive_minus_true,cpp_minus_archive,cpp_vs_archive_signed_pct,log10_cpp_over_archive',celldetail);
 for(const g of groupNames){
   const a=ff.regions[g],b=cc.regions[g],r=gap[g];
   compare.push([id,g,ff.t,cc.t,a.mb,a.ma,b.ma,100*(a.ma/a.mb-1),100*(b.ma/b.mb-1),100*(b.ma/a.ma-1),a.lg,b.lg,r.lg,a.l2,b.l2,r.l2,r.mae]);
 }
 const p='common/'+id+'/points-'+ff.t+'.csv';
 let rescore=null;
 if(fs.existsSync(p)&&lines(p).length===1051){
   const parsed=lines(p).slice(1).map(l=>l.split(',')),arr=Array(1050),det=[];
   for(let v of parsed){
     let i=m.freq.indexOf(+v[4]),j=+v[5]-1,k=i*21+j+(v[3]==='TM'?525:0);
     assert(i>=0&&j>=0&&j<21&&+v[2]===ff.t&&!arr[k]&&m.stations[j][1]===+v[6]&&m.stations[j][2]===+v[7]);
     assert(+v[8]===ff.pred[k][0]&&+v[10]===ff.pred[k][1]);
     arr[k]=[+v[9],+v[11]];
     det.push([v[3],v[4],v[5],v[6],v[7],...o1[k],...o2[k],...ff.pred[k],...arr[k],...cc.pred[k]]);
   }
   assert.equal(arr.filter(Boolean).length,1050);
   rescore=rms(arr,o2);
   write(out+'/'+id+'-responses','mode,hz,station,x,y,obsF_r,obsF_phi,obsC_r,obsC_phi,F_r,F_phi,F_recalculated_r,F_recalculated_phi,C_r,C_phi',det);
   common.push([id,ff.t,cc.t,ff.value,rescore,cc.value,...responseGap(arr,ff.pred),...responseGap(cc.pred,arr)]);
 }else if(final)throw Error('missing common comparison '+id);
 choice.push([id,ff.t,cc.t,ff.value,cc.value,rescore,ff.regions.central.lg,cc.regions.central.lg,gap.central.lg,gap.central.l2,gap.central.mae]);
 const targets=Object.keys(zones[id]).map(k=>'r'+k);
 const view=m.roi.map(cell=>[cell.id,cell.r,cell.rho,...cell.verts.flatMap(j=>m.p[j].slice(1,3))]);
 const info=a=>a.map(z=>({t:z.t,rms:z.value,ok:z.valid,logRMSE:z.regions?.central.lg,areaMean:targets.map(k=>z.regions?.[k].ma),rho:z.valid?m.roi.map(el=>+z.model[el.id].toPrecision(8)):[]}));
 report[id]={name:names[id],title:targets.map(k=>zones[id][k.slice(1)]),targets,truth:targets.map(k=>ff.regions[k].mb),view,af:ff.t,ac:cc.t,rescore,f:info(f),c:info(c),stations:m.stations.map(a=>a.slice(1,3)),gap:gap.central};
 if(final){
   const dest=out+'/'+id;fs.mkdirSync(dest,{recursive:true});
   for(const [label,src,s] of [['archive',d,ff],['cpp',id,cc]]){
    for(let file of ['output_resistivity.vtk','r0_fwd.txt','time-iter.txt'])if(fs.existsSync(src+'/'+s.t+'/'+file))fs.copyFileSync(src+'/'+s.t+'/'+file,dest+'/'+label+'-'+s.t+'-'+file);
   }
   const orig=lines(d+'/'+ff.t+'/output_resistivity.vtk');
   const head=orig.slice(0,orig.findIndex(v=>v.startsWith('LOOKUP_TABLE'))+1);
   fs.writeFileSync(dest+'/truth.vtk',head.concat(m.cells.map(a=>a.rho)).join('\n')+'\n');
   const mask=m.cells.map(a=>a.central?1:0);
   let pair=head.slice(0,-2);
   for(const [field,a] of [['central',mask],['is_ground',m.cells.map(x=>x.rho<1e10?1:0)],['region',m.cells.map(x=>x.r)],['true_R',m.truth.slice(1)],['archive_R',ff.model.slice(1)],['cpp_R',cc.model.slice(1)],['log10_C_over_F',m.cells.map(x=>x.rho<1e10?Math.log10(cc.model[x.id]/ff.model[x.id]):0)]])pair.push('SCALARS '+field+' double 1','LOOKUP_TABLE default',...a);
   fs.writeFileSync(dest+'/compare.vtk',pair.join('\n')+'\n');
 }
}
const w=(key,h,r)=>write(out+'/'+key,h,r);
w('iteration','case,version,iteration,RMS_log,RMS_recalculated,absDiff,eligibleWindow,selected,central_logRMSE,central_relativeL2_pct,central_MAE_R',all);
w('regions','case,pair,iteration,region,cells,area_m2,meanA_R,meanB_R,MAE_R,relL2_pct,log10RMSE,mult_factor,MAPE_pct,max_abs_R',metrics);
w('selection','case,version,computed,selected,RMS,central_logRMSE,central_relL2_pct,RMS15,RMS_last,invalid',state);
w('selected','case,F_step,C_step,F_score,C_score,F_model_on_C_data,F_truth_logRMSE,C_truth_logRMSE,C_F_logRMSE,C_F_relL2_pct,C_F_MAE_R',choice);
w('compare','case,region,F_step,C_step,truth_mean,F_mean,C_mean,F_mean_bias_pct,C_mean_bias_pct,C_F_mean_bias_pct,F_truth_logRMSE,C_truth_logRMSE,C_F_logRMSE,F_truth_relL2_pct,C_truth_relL2_pct,C_F_relL2_pct,C_F_MAE_R',compare);
w('same-iteration','case,iteration,F_score,C_score,central_C_F_logRMSE,central_C_F_relL2_pct,central_C_F_MAE_R,avg_r_pct,max_r_pct,avg_phase_deg,max_phase_deg',historyRms);
w('observations','case,avg_r_pct,max_r_pct,avg_phase_deg,max_phase_deg,rms_C_to_F',synthetic);
w('common','case,F_step,C_step,F_native_RMS,F_model_on_C_data,C_native_RMS,recF_F_mean_pct,recF_F_max_pct,recF_F_phase_mean,recF_F_phase_max,C_recF_mean_pct,C_recF_max_pct,C_recF_phase_mean,C_recF_phase_max',common);
if(!archiveOnly)fs.writeFileSync(out+'/display.json',JSON.stringify(report));

