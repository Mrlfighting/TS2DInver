const fs=require('fs'),assert=require('assert');process.chdir(__dirname);
let paths=['../TEM-14-20261218','E:/2DMTRMT_inversion/examples'];
function raw(f){return fs.readFileSync(f,'utf8').trim().split(/\r?\n/).map(x=>x.trim().split(/\s+/).map(Number))}
const freq=raw(paths[0]+'/input/frequency.txt')[4];
function read(p,i){
  const a=raw(p+'/'+(i?i+'/r0_fwd.txt':'input/r0_obs.txt')).slice(1);assert.equal(a.length,1218);
  return [...a.map(r=>Math.log(r.at(-2))),...a.map(r=>r.at(-1))];
}
const obs=paths.map(p=>read(p,0)),sq=x=>x*x,sum=a=>a.reduce((a,b)=>a+b,0),norm=a=>Math.sqrt(sum(a.map(sq))),diff=(a,b)=>a.map((v,i)=>v-b[i]),rel=(a,b)=>norm(diff(a,b))/norm(b),max=a=>Math.max(...a.map(Math.abs)),labels=['TE_lnR','TM_lnR','TE_deg','TM_deg'];
const save=(n,h,a)=>fs.writeFileSync(n+'.csv',h+'\n'+a.map(l=>l.join(',')).join('\n')+'\n');
const stats=[],points=[],decomp=[],parts=[];
for(let t=1;t<=14;t++){
 const y=paths.map((p,i)=>read(p,t)),[c,f]=y.map((v,i)=>diff(obs[i],v));
 const [w,u]=[c,f].map(a=>a.map(e=>2/Math.abs(e)));
 const meta=i=>[labels[Math.floor(i/609)],freq[Math.floor(i%609/21)],100*(i%21-10)];
 const flip=c.filter((r,i)=>r*f[i]<0).length;
 const ratio=c.map((v,i)=>Math.max(w[i]/u[i],u[i]/w[i]));
 stats.push([t,t+1,rel(c,f),rel(w,u),max(w),...meta(w.indexOf(max(w))),max(u),...meta(u.indexOf(max(u))),flip,ratio.filter(v=>v>10).length,max(ratio),...meta(ratio.indexOf(max(ratio)))]);
 const contrib=[c,f].map((a,l)=>labels.map((_,j)=>sum(a.slice(j*609,(j+1)*609).map((v,i)=>sq(v/(j<2?Math.LN10:obs[l][j*609+i]))))/2436));
 for(let j=0;j<4;j++)parts.push([t,labels[j],contrib[0][j],contrib[1][j],contrib[0][j]-contrib[1][j]]);
 if(![12,13].includes(t))continue;
 const bins=['C','F'].map(k=>'J'+k+t+'.bin');
 if(!bins.every(p=>fs.existsSync(p)&&fs.statSync(p).size===346184832))continue;
 let [a,b]=bins.map(p=>{let z=fs.readFileSync(p);return new Float64Array(z.buffer,z.byteOffset,z.byteLength/8)});
 let s=c.map(()=>[0,0,0,0]);
 for(let k=0;k<a.length;k++){
  let i=k%2436,z=s[i];z[0]+=sq(a[k]);z[1]+=sq(b[k]);z[2]+=sq(a[k]-b[k]);z[3]+=sq(w[i]*a[k]-u[i]*b[k]);
 }
 for(let j=0;j<=4;j++){
   const from=j===4?0:j*609,to=j===4?2436:from+609;let e=Array(8).fill(0);
   for(let i=from;i<to;i++){
    const [aa,bb,dd,wd]=s[i];e[0]+=dd;e[1]+=bb;e[2]+=wd;e[3]+=bb*sq(u[i]);e[4]+=dd*sq(w[i]);e[5]+=bb*sq(w[i]-u[i]);e[6]+=sq(c[i]-f[i]);e[7]+=sq(f[i]);
    if(j===4)points.push([t,i+1,...meta(i),c[i],f[i],w[i],u[i],ratio[i],Math.sqrt(aa),Math.sqrt(bb),Math.sqrt(dd),Math.sqrt(wd)]);
   }
   decomp.push([t,labels[j]||'all',Math.sqrt(e[0]/e[1]),Math.sqrt(e[2]/e[3]),Math.sqrt(e[4]/e[3]),Math.sqrt(e[5]/e[3]),Math.sqrt(e[6]/e[7])]);
 }
}
save('weights','start,next,resRel,cdRel,Cmax,Cblock,Chz,Cx,Fmax,Fblock,Fhz,Fx,signFlips,ratiosAbove10,maxRatio,block,hz,x',stats);
save('rms-components','iter,block,C_ms,F_ms,diff',parts);
save('weight-rows','start,row,block,hz,x,Cres,Fres,Ccd,Fcd,ratio,CrowNorm,FrowNorm,dJnorm,dWeightedJnorm',points);
save('matrix-gap','start,block,Jrel,weightedJrel,atCweight_Jonly,atFJ_weightOnly,resRel',decomp);
console.log(stats.slice(9,13),decomp.filter(g=>g[1]==='all'));
