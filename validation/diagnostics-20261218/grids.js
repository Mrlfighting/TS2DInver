// Standalone geometry preparation. Use only copies in a new directory.
const fs=require("fs"),cp=require("child_process"),path=require("path");
process.chdir(__dirname);
const src="../TEM-14-20261218/input/",tri=path.resolve("../../examples/triangle.exe");
const read=f=>fs.readFileSync(src+f,'utf8').trim().split(/\r?\n/).filter(l=>l.trim()&&!l.startsWith('#')).map(l=>l.trim().split(/\s+/).map(Number));
const nodes=read("forward.node"),ele=read("forward.ele");
fs.mkdirSync("conforming");process.chdir("conforming");
for (const limit of [75,18.75]){
  let name=limit===75?'medium':'fine';
  let area=[ele[0][0]];
  for(const [i,a,b,c] of ele.slice(1)){
    let x=(nodes[a][1]+nodes[b][1]+nodes[c][1])/3,y=(nodes[a][2]+nodes[b][2]+nodes[c][2])/3;
    area.push(i+" "+(Math.abs(x)<1100&&y<0&&y>-100?limit:-1));
  }
  fs.writeFileSync(name+".area",area.join("\n")+"\n");
  for(const ext of ['node','ele'])fs.copyFileSync('../'+src+'forward.'+ext,name+'.'+ext);
  const surf=nodes.slice(1).filter(v=>v[2]===0).sort((a,b)=>a[1]-b[1]);
  const lines=['0 2 0 1',(surf.length-1)+' 1'];
  for(let j=1;j<surf.length;j++)lines.push([j,surf[j-1][0],surf[j][0],3].join(' '));
  fs.writeFileSync(name+".poly",lines.join("\n")+"\n0\n0\n");
  cp.execFileSync(tri,['-rpq30a',name],{stdio:'inherit'});
}
// Conforming horizontal interfaces at 450 and 650 m, including on the flanks.
let pts=nodes.slice(1,95).map(r=>r.slice()),seg=[];
for(const y of [-450,-650])for(const x of [-20000,-1100,1100,20000])pts.push([pts.length+1,x,y,0]);
function chain(ids,tag){for(let i=1;i<ids.length;i++)seg.push([seg.length+1,ids[i-1],ids[i],tag])}
chain([1,5,8,4],3);chain([1,95,99,2,3,102,98,4,94,93,1],2);
chain([5,96,100,6,7,101,97,8],0);chain([95,96,97,98],0);chain([99,100,101,102],0);
const regions=[[0,100,3,1e6],[0,-200,1,300],[0,-500,1,300],[0,-900,1,300],[0,-3000,2,1e6]];
for(const x of [-5000,5000])for(const y of [-200,-550])regions.push([x,y,2,1e6]);
const lines=[[pts.length,2,0,1],...pts,[seg.length,1],...seg,[0],[regions.length],...regions.map((v,i)=>[i+1,...v])];
fs.writeFileSync('layers.poly',lines.map(l=>l.join(" ")).join("\n")+"\n");
cp.execFileSync(tri,['-pq30Aa','layers'],{stdio:'inherit'});
