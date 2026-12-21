// Independent checks against the archived text files and regional model changes.
const fs=require('fs'),assert=require('assert');process.chdir(__dirname);
const lines=f=>fs.readFileSync(f,'utf8').trim().split(/\r?\n/);
const csv=f=>lines(f).slice(1).map(s=>s.replaceAll('"','').split(',').map(x=>isNaN(+x)?x:+x));
const raw=f=>lines(f).slice(1).map(l=>l.trim().split(/\s+/).map(Number));
const sum=a=>a.reduce((a,b)=>a+b,0),sq=x=>x*x;
const paths=['../TEM-14-20261218','E:/2DMTRMT_inversion/examples'];
const cells=new Map(csv('../TEM-14-20261218/cells-14.csv').map(r=>[r[0],r[1]]));
const read=(p,t)=>raw(p+'/'+(t?t+'/r0_fwd.txt':'input/r0_obs.txt'));
const vtk=(p,t)=>{const v=lines(p+'/'+t+'/output_resistivity.vtk');const i=v.findIndex(x=>x.includes('LOOKUP_TABLE'));assert(i>0);return [0,...v.slice(i+1).map(Number)]};
const ms=csv('rms-components.csv'),rms=csv('../TEM-14-20261218/iteration-comparison.csv');
for(let t=1;t<=14;t++)for(let j=0;j<2;j++){
  const obs=read(paths[j],0),fw=read(paths[j],t);
  assert(fw.length===1218&&obs.length===1218);
  const score=Math.sqrt(sum(fw.map(([id,r,p],i)=>sq(Math.log10(r/obs[i][0]))+sq(p/obs[i][1]-1)))/2436);
  assert(Math.abs(score-rms[t-1][2-j])<1e-12);
  assert(Math.abs(sq(score)-sum(ms.filter(r=>r[0]===t).map(r=>r[2+j])))<1e-12)
}
const out=['target,region,n,code,remainingUpdateRatio,relModelGapToFortran,meanAbsGapOhmM'];
for(const t of [12,13]){
 const runs={},fwd=csv('predict/predict.csv').filter(r=>r[0]===t);
 assert.equal(fwd.length,3);
 for(const r of fwd)assert(Math.abs(sq(r[2])-sum(r.slice(3)))<1e-12);
 const bs=paths.map(p=>vtk(p,t)),ns=paths.map(p=>vtk(p,t+1));
 for(const code of ['CCCC','FFFF','CFCC','CCFF','CCCF']){
    const j=code[0]==='F'?1:0;
    const a=csv('step'+t+code+'.csv');assert.equal(a.length,14227);
    for(const [i,x,d,y,z] of a){
       assert(cells.has(i)&&x===bs[j][i]&&z===ns[j][i]);
       assert(Math.abs(x*Math.min(1.5,Math.max(.5,10**d))/y-1)<1e-12);
    }
    runs[code]=new Map(a.map(([i,x,d,y])=>[i,[Math.log10(y/x),y]]));
 }
 for(const region of ['earth','lowblock','outside']){
    const ids=[...cells.keys()].filter(i=>region==='earth'||(region==='lowblock')===(cells.get(i)===4));
    const dist=code=>Math.sqrt(sum(ids.map(i=>sq(runs[code].get(i)[0]-runs.FFFF.get(i)[0]))));
    for(const key of ['CCCC','CFCC','CCFF','FFFF']){
       const model=ids.map(i=>ns[1][i]),gap=ids.map(i=>Math.abs(runs[key].get(i)[1]-ns[1][i]));
       out.push([t+1,region,ids.length,key,dist(key)/dist('CCCC'),Math.sqrt(sum(gap.map(sq))/sum(model.map(sq))),sum(gap)/ids.length].join(','));
    }
 }
}
for(const [f,n] of [['fd/derivatives',5376],['fd12/derivatives',6720],['grid-all/grid',7308],['weight-rows',4872],['tangent/tangent',672],['fd-group',288],['exchange',10]]){
 const a=csv(f+'.csv');assert.equal(a.length,n);assert(a.every(r=>r.every(v=>!['NaN','Infinity','-Infinity'].includes(v))));
}
fs.writeFileSync('region-check.csv',out.join('\n')+'\n'); console.log(out.filter(l=>l.includes('lowblock')).join('\n'));
console.log('PASS 28 RMS, 10 model steps, 6 predicted RMS component sums, sample counts');
