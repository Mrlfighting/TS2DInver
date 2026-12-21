'use strict';
const fs=require('fs'),assert=require('assert');process.chdir(__dirname)
const exists=fs.existsSync,read=f=>fs.readFileSync(f,'utf8').trim().split(/\r?\n/),csv=f=>read(f).slice(1).map(l=>l.replace(/"/g,'').split(',').map(v=>isNaN(+v)?v:+v));
function save(f,header,rows){fs.writeFileSync(f,header+'\n'+rows.map(r=>r.join(',')).join('\n')+'\n')}
function group(a,keys){
 let map=new Map;for(let row of a){let k=keys.map(i=>row[i]).join(',');if(!map.has(k))map.set(k,[]);map.get(k).push(row)}return map;
}
const sq=x=>x*x,sum=a=>a.reduce((s,x)=>s+x,0),norm=a=>Math.sqrt(sum(a.map(sq))),dot=(a,b)=>sum(a.map((x,i)=>x*b[i])),sub=(a,b)=>a.map((v,i)=>v-b[i]),rel=(a,b)=>norm(sub(a,b))/norm(b),max=a=>Math.max(...a.map(Math.abs)),avg=a=>sum(a)/a.length;
const blocks=['TE_lnR','TM_lnR','TE_rad','TM_rad'];
function fd(){
 const rows=['fd','fd12'].filter(d=>exists(d+'/derivatives.csv')).flatMap(d=>csv(d+'/derivatives.csv'));
 const result=[];
 for(const [key,g] of group(rows,[0,1,3,5])){
    const [t,dir,hz,k]=key.split(','),s=g.filter(r=>r[2]===.0003),l=g.filter(r=>r[2]===.001);
    if(s.length!==21)continue;assert.equal(l.length,21);
    const v=s.map(r=>r[7]),w=l.map(r=>r[7]),j=s.map(r=>r[6]);
    const a=norm(v),err=norm(sub(v,j)),drift=norm(sub(v,w));
    result.push([t,dir,hz,blocks[k],a,err,drift,a>1e-6?err/a:'',a>1e-6?drift/a:'',max(sub(j,v))]);
 }
 save('fd-group.csv','start,dir,hz,block,FDnorm,absL2,stepDriftL2,relativeL2,relativeDrift,maxAbs',result);
 const table=[];
 for(const [key,g] of group(rows,[0,5])){
    const [t,k]=key.split(','),s=g.filter(r=>r[2]===.0003),l=g.filter(r=>r[2]===.001);
    const v=s.map(r=>r[7]),w=l.map(r=>r[7]),j=s.map(r=>r[6]);
    let z=[t,blocks[k],v.length,norm(v),rel(j,v),rel(w,v),max(sub(j,v)),dot(j,v)/dot(v,v)];
    if(k>1)z.push(rel(j,v.map(x=>x*180/Math.PI)),dot(j,v)/dot(v,v)*Math.PI/180);else z.push('','');
    table.push(z);
 }
 save('fd-summary.csv','start,block,n,FDnorm,relL2,stepDrift,maxAbs,LSratio,relToDegrees,LSratioToDegrees',table);
 console.log('FD',table.map(r=>r.slice(0,6).join(' ')));
 const baselines=['fd','fd12'].filter(d=>exists(d+'/baseline.csv')).flatMap(d=>csv(d+'/baseline.csv'));
 console.log('max restored response error',max(baselines.map(r=>r[4]-r[5])));
}
function grid(){
 if(!exists('grid-all/grid.csv'))return;
 const g=csv('grid-all/grid.csv'),h=csv('../halfspace-20261218/points.csv').filter(v=>v[0]===100).map(v=>['original',31997,63864,'uniform',v[2],v[3],v[1],100,45,v[5],v[6],v[8],v[10]]);
 const result=[],by=[];
 for(const [key,rows] of group([...h,...g],[0,3,6])){
   if(rows.length!==609)continue;
   function summarize(a){let r=a.map(v=>v[11]),p=a.map(v=>v[12]);return [avg(r),max(r),avg(p),max(p),a[r.indexOf(max(r))][4],a[p.indexOf(max(p))][4]]}
   result.push([key,...summarize(rows)]);
   for(let [f,a] of group(rows,[4]))by.push([key,f,...summarize(a)]);
 }
 let tail='meanR_pct,maxR_pct,meanP_deg,maxP_deg,rWorstHz,pWorstHz';
 save('grid-summary.csv','mesh,model,mode,'+tail,result);save('grid-frequency.csv','mesh,model,mode,hz,'+tail,by);
 console.log('grids',result.map(r=>r.join(' ')));
}
function replay(){
 const out=[],compare=[];
 for(let t of [12,13]){
  const edits=fs.readdirSync('.').filter(f=>f.startsWith('step'+t)&&f.endsWith('.csv'));
  let runs={};
  for(let f of edits){
   const a=csv(f);if(a.length!==14227)continue;
   const id=f.slice(6,10);
   let x=a.map(r=>r[1]),d=a.map(r=>r[2]),y=a.map(r=>r[3]),ref=a.map(r=>r[4]),upd=y.map((v,i)=>Math.log10(v/x[i]));
   let bound=d.map(v=>v>Math.log10(1.5)?1:v<Math.log10(.5)?-1:0);
   runs[id]={x,d,y,ref,upd,bound,a};out.push([t,id,rel(y,ref),max(sub(y,ref)),norm(d),norm(upd),bound.filter(v=>v<0).length,bound.filter(v=>v>0).length]);
  }
  const c=runs.CCCC,f=runs.FFFF;if(!c||!f)continue;
  for(const [id,u] of Object.entries(runs)){
   const m=sub(f.upd,c.upd),v=sub(u.upd,c.upd);
   compare.push([t,id,norm(v),norm(m),norm(v)/norm(m),dot(v,m)/dot(m,m),norm(sub(v,m))/norm(m),norm(sub(u.d,c.d)),u.bound.filter((b,i)=>b!==c.bound[i]).length]);
  }
  const cols=Object.keys(runs);
  const detail=c.a.map((row,i)=>[row[0],row[1],f.x[i],row[4],f.ref[i],...cols.flatMap(k=>[runs[k].d[i],runs[k].upd[i]])]);
  save('updates-'+t+'.csv','id,Cbefore,Fbefore,Cafter,Fafter,'+cols.map(k=>k+'_raw,'+k+'_applied').join(','),detail)
 }
 save('replay.csv','start,code,relativeModelL2,maxModelDiff,rawStepL2,appliedStepL2,lowClips,highClips',out);
 save('exchange.csv','start,code,changeL2,fullGapL2,ratio,projection,remainingRatio,rawChangeL2,clipStatusChanges',compare);
 console.log('replay',out.map(r=>r.join(' ')),compare.map(r=>r.join(' ')));
}
function tangent(){
 const rows=['fd','fd12'].flatMap(d=>csv(d+'/derivatives.csv'));
 const data=csv('tangent/tangent.csv'),results=[];
 for(const [key,g] of group(data,[0,1,3])){
   let [t,f,k]=key.split(',').map(Number);
   let a=rows.filter(r=>r[0]===t&&r[1]==='version'&&r[2]===.0003&&r[3]===f&&r[5]===k);
   assert.equal(g.length,21);assert.equal(a.length,21);
   a.forEach((r,i)=>{assert.equal(r[4],g[i][2]);assert.equal(r[6],g[i][4])});
   const fd=a.map(r=>r[7]),j=g.map(r=>r[4]),raw=g.map(r=>r[5]),bc=g.map(r=>r[6]);
   results.push([t,f,blocks[k],norm(fd),rel(j,fd),rel(raw,fd),rel(bc,fd),rel(raw,j)]);
 }
 save('tangent-summary.csv','start,hz,block,FDnorm,prodRel,withoutBCRel,withBCRel,rawVsProd',results);
}
fd();grid();replay();if(exists('tangent/tangent.csv')&&csv('tangent/tangent.csv').length===672&&csv('fd12/derivatives.csv').length===6720)tangent();
