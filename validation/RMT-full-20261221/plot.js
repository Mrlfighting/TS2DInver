'use strict';
// Draw flat cell data on their own triangles. No interpolation or contour smoothing.
const palette=[[23,66,135],[46,133,187],[135,207,214],[242,238,204],[248,176,98],[218,85,51],[140,30,56]];
const ramp=palette.map(c=>'rgb('+c.join(',')+')').join(',');
function color(r){
 const u=Math.min(1,Math.max(0,(Math.log10(r)-2)/2))*6,i=Math.min(5,Math.floor(u)),s=u-i;
 return palette[i].map((a,k)=>Math.round(a+(palette[i+1][k]-a)*s));
}
function boundaries(view){
 let edges=new Map(),out=[];
 for(let [id,reg,r,...p] of view){
  for(let j=0;j<3;j++){
   let a=p.slice(j*2,j*2+2),b=p.slice((j+1)%3*2,(j+1)%3*2+2);
   let k=[a.join(','),b.join(',')].sort().join('/');
   if(edges.has(k)){if(edges.get(k)!==r)out.push([...a,...b]);edges.delete(k)}else edges.set(k,r);
  }
 }
 return out;
}
function raster(d,values,w){
 const h=w/2,pixels=new Uint8ClampedArray(4*w*h).fill(255),at=new Int32Array(w*h).fill(-1);
 d.view.forEach(([id,r,rho,...p],n)=>{
   const [a,b,c,e,f,g]=p.map((v,i)=>(i%2?100-v:600+v)*w/1200);
   const det=(e-g)*(a-f)+(f-c)*(b-g),[red,green,blue]=color(values?values[n]:rho);
   const x1=Math.max(0,Math.floor(Math.min(a,c,f))),x2=Math.min(w,Math.ceil(Math.max(a,c,f)));
   const y1=Math.max(0,Math.floor(Math.min(b,e,g))),y2=Math.min(h,Math.ceil(Math.max(b,e,g)));
   for(let y=y1;y<y2;y++)for(let x=x1;x<x2;x++){
     const u=((e-g)*(x+.5-f)+(f-c)*(y+.5-g))/det,v=((g-b)*(x+.5-f)+(a-f)*(y+.5-g))/det;
     if(u>=-1e-10&&v>=-1e-10&&u+v<=1+1e-10){
       let k=y*w+x;
       at[k]=n;pixels[4*k]=red;pixels[4*k+1]=green;pixels[4*k+2]=blue;
     }
   }
 });
 return {w,h,pixels,at};
}
if(typeof module!=='undefined')module.exports={palette, boundaries, raster};

