'use strict';
const fs=require('fs'),zlib=require('zlib'),{palette,boundaries,raster}=require('./plot');
const out=process.argv.includes('--final')?'results':'progress',report=require('./'+out+'/display.json');
const put=x=>{let b=Buffer.alloc(4);b.writeUInt32BE(x);return b};
function chunk(t,...a){let b=Buffer.concat([Buffer.from(t),...a]);return Buffer.concat([put(b.length-4),b,put(zlib.crc32(b))])}
function png({w,h,pixels}){
 const data=Buffer.from(pixels),rows=[];
 for(let y=0;y<h;y++)rows.push(Buffer.from([0]),data.subarray(y*w*4,(y+1)*w*4));
 return Buffer.concat([Buffer.from([137,80,78,71,13,10,26,10]),chunk('IHDR',put(w),put(h),Buffer.from([8,6,0,0,0])),
 chunk('IDAT',zlib.deflateSync(Buffer.concat(rows))),chunk('IEND')]).toString('base64');
}
let svg='<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" viewBox="0 0 1680 1260" width="1680" height="1260"><defs><linearGradient id="scale">'+palette.map((c,i)=>'<stop offset="'+i/6+'" stop-color="rgb('+c+')"/>').join('')+'</linearGradient></defs><rect width="1680" height="1260" fill="white"/>';
const txt=(x,y,s,size=16,weight=400,align='start',color='#182e44')=>svg+='<text font-family="Microsoft YaHei, sans-serif" x="'+x+'" y="'+y+'" font-size="'+size+'" text-anchor="'+align+'" font-weight="'+weight+'" fill="'+color+'">'+s+'</text>';
const path=(d,c,w=1,other='')=>svg+='<path d="'+d+'" fill="none" stroke="'+c+'" stroke-width="'+w+'" '+other+'/>';
txt(42,52,'RMT 联合反演  /  三组模型剖面对照',34,700);
txt(44,88,'原程序与 C++ 分别取第 1–15 轮中数据 RMS 最小的一轮     ·     等比例坐标（米）     ·     黑线为真实分区边界，倒三角为测点',18);
svg+='<rect x="1120" y="40" width="514" height="16" rx="3" fill="url(#scale)"/>';
txt(1120,30,'电阻率  ρ（Ω·m）   /   对数色标',16,600);
for(let [j,t] of ['≤100','316','1,000','3,162','≥10,000'].entries())txt(1120+j*128.5,81,t,15,400,j===0?'start':j===4?'end':'middle');
path('M42 115H1638','#a1b4be');
for(let [i,d] of Object.values(report).entries()){
 const top=184+i*356;
 const f=d.f[d.af-1],c=d.c[d.ac-1];
 for(let [j,v] of [null,f,c].entries()){
  const left=76+538*j;
  txt(left,top-26,j===0?'0'+(i+1)+'    '+d.name+'   /   真实模型':(j===1?'原程序':'C++')+'   第 '+v.t+' 轮',22,700,'start',j===1?'#803b1c':j===2?'#00645d':'#182e44');
  if(v)txt(left+484,top-26,'RMS  '+v.rms.toFixed(6),17,500,'end');
  const {w,h,pixels,at}=raster(d,v?.rho,1200);
  if(!j)console.log(d.name,'display area (1 m pixels)',at.reduce((s,a)=>s+(a>=0),0));
  svg+='<g transform="translate('+left+','+top+')"><image width="484" height="242" xlink:href="data:image/png;base64,'+png({w,h,pixels})+'"/>';
  const X=x=>(x+600)*484/1200,Y=y=>(100-y)*484/1200;
  path(boundaries(d.view).map(([x,y,a,b])=>'M'+X(x)+' '+Y(y)+' L'+X(a)+' '+Y(b)).join(''),'#202733',1.2);
  for(let [x,y] of d.stations)svg+='<path d="M'+X(x)+' '+Y(y)+'l-3.7 -7h7.4Z" fill="#152838" stroke="white" stroke-width=".75"/>';
  path('M0 0H484V242H0Z','#a2afba',.95);
  for(let x=-600;x<=600;x+=200){
   path('M'+X(x)+' 242v5','#a2afba');
   txt(X(x),264,x,14,400,'middle');
  }
  for(let y=-500;y<=100;y+=100){
   path('M0 '+Y(y)+'h-5','#a2afba');txt(-9,Y(y)+5,y,14,400,'end');
  }
  svg+='</g>';
 }
}
path('M42 1182H1638','#a1b4be');
txt(42,1223,'同一反演网格，按三角形单元原值着色。色标以外的单元使用端点颜色，定量误差按未截断的输出计算。',18);
txt(1638,1223,'TEM     /     21 测点 × 25 频率 × 2 极化',17,600,'end');
fs.writeFileSync(out+'/sections.svg',svg+'</svg>');

