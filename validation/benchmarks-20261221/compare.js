'use strict';
const fs=require('fs'),assert=require('assert');process.chdir(__dirname);
const lines=p=>fs.readFileSync(p,'utf8').trim().split(/\r?\n/);
const table=p=>lines(p).slice(1).map(l=>l.split(',').map(v=>isNaN(+v)?v:+v));
const numbers=p=>lines(p).map(l=>l.trim().split(/\s+/).map(Number));
const write=(file,h,a)=>fs.writeFileSync(file+'.csv',h+'\n'+a.map(r=>r.join(',')).join('\n')+'\n');
const sum=a=>a.reduce((x,y)=>x+y,0),avg=a=>sum(a)/a.length,sq=x=>x*x,max=a=>Math.max(...a),p95=a=>[...a].sort((a,b)=>a-b)[Math.ceil(.95*a.length)-1];
const stats=[],freqStats=[],checks=[],stages=[],ft=[],zeros=[];
const header='case,iteration,mode,n,rho_MAE_pct,rho_P95_pct,rho_max_pct,Hz_at_maxR,x_at_maxR,phase_MAE_deg,phase_P95_deg,phase_max_deg,Hz_at_maxP,x_at_maxP,rho_relL2_pct,nRhoPositive';
function summary(id,t,pol,values){
  let good=values.filter(v=>v[8]>0),r=good.map(v=>v[12]),p=values.map(v=>v[13]),wr=good[r.indexOf(max(r))],wp=values[p.indexOf(max(p))];
  return [id,t,pol,p.length,avg(r),p95(r),max(r),wr[4],wr[6],avg(p),p95(p),max(p),wp[4],wp[6],100*Math.sqrt(sum(good.map(v=>sq(v[9]-v[8])))/sum(good.map(v=>sq(v[8])))),r.length];
}
for(let id of ['MT-TEM','MT-TE','block','high2','high3','high3jd','complex','c2']){
 if(!fs.existsSync(id+'/input/forward.node'))continue;
 const config=lines(id+'/inversion_settings.txt').filter(l=>l.trim()&&!l.startsWith('#')).map(l=>l.trim());
 const hz=lines(id+'/frequency.txt').filter(l=>l.trim()&&!l.startsWith('#')).join(' ').trim().split(/\s+/).map(Number);
 const f=hz.slice(1,-1);assert.equal(f.length,hz[0]);const pol=config[1]==='TE'?['TE']:['TE','TM'];
 const markers=numbers(id+'/input/forward.node').filter(v=>v[3]===99);
 for(let t of [0,10,13,14]){
  let path=id+'/points-'+t+'.csv';if(!fs.existsSync(path))continue;
  let rows=table(path);const orig=numbers(id+'/reference/'+t+'.txt').slice(1);
  if(rows.length!==orig.length)continue;
  assert.equal(rows.length,markers.length*f.length*pol.length);
  rows.forEach((v,k)=>{
    assert.equal(v[0],config[0]);assert.equal(v[1],hz.at(-1));assert.equal(v[2],t);
    const m=pol.indexOf(v[3]),i=f.indexOf(v[4]),s=v[5]-1;
    assert.equal(k,(i*markers.length+s)*pol.length+m);assert.equal(markers[s][1],v[6]);assert.equal(markers[s][2],v[7]);
    const q=orig[(m*f.length+i)*markers.length+s];assert.equal(v[8],q.at(-2));assert.equal(v[10],q.at(-1));
    if(v[8]===0){assert.equal(v[12],'NA');zeros.push([id,...v])}else assert(Math.abs(100*Math.abs((v[9]-v[8])/v[8])-v[12])<1e-10);
    assert(Math.abs(Math.abs(v[10]-v[11])-v[13])<1e-12);
  });
  stages.push(summary(id,t,'all',rows));
  for(let m of pol){
    let a=rows.filter(r=>r[3]===m);
    stats.push(summary(id,t,m,a));
    for(let h of f)freqStats.push(summary(id,t,m,a.filter(v=>v[4]===h)));
    if(config[0]!=='RMT')continue;
    // Direct diagnostic on magnitudes only. Never impute the old TE first station's undefined epsilon.
    let err=[],raw=[],unavailable=0,invalid=0;
    for(let j=0;j<a.length;j++){
      let v=a[j];if(m==='TE'&&v[5]===1){unavailable++;continue}
      let eps=m==='TM'?v[14]:a[j-1][14],den=1-sq(2*Math.PI*v[4]*eps*v[9]);
      if(den<=0||!v[8]){invalid++;continue}
      const alt=v[9]/Math.sqrt(den),delta=Math.abs(alt/v[8]-1)*100;
      ft.push([id,t,m,v[4],v[6],v[8],v[9],eps,alt,v[12],delta]);
      err.push(delta);raw.push(v[12]);
    }
    checks.push([id,t,m,raw.length,unavailable,invalid,avg(raw),max(raw),avg(err),max(err)]);
  }
 }
}
write('by-stage',header,stages);write('by-mode',header,stats);write('by-frequency',header,freqStats);
write('formula-test','case,iteration,mode,n,undefinedTE,nonpositiveOrZeroRef,raw_mae_pct,raw_max_pct,alt_mae_pct,alt_max_pct',checks);
write('zero-reference','case,method,displacement,iteration,mode,Hz,station,x,y,rho_ref,rho_cpp,phi_ref,phi_cpp,err_pct,err_deg,eps_Fm',zeros);
write('formula-rows','case,iteration,mode,Hz,x,rho_ref,rho_cpp,eps,diagnostic_rho,raw_err_pct,diagnostic_err_pct',ft);
console.log('case step samples mean% max% maxDeg',stages.length,sum(stages.map(r=>r[3])));
for(let a of stages)console.log(a[0],a[1],a[3],...[4,6,11].map(i=>a[i].toPrecision(4)));
for(let a of checks.filter(r=>r[1]===0))console.log('formula',a[0],a[2],a[5],a[7].toPrecision(4),a[9].toPrecision(4));
if(process.argv.includes('--complete')){assert.equal(stages.length,31);assert.equal(stats.length,58)}

