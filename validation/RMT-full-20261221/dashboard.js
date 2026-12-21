'use strict';
const fs=require('fs'),vm=require('vm'),assert=require('assert');
const out=process.argv.includes('--final')?'results':'progress';
const read=f=>fs.readFileSync(f,'utf8');
const html=read('viewer.html').replace('/*PLOT*/',()=>read('plot.js')).replace('/*DATA*/',()=>read(out+'/display.json'));
const elements={};
const canvas={getContext(){return new Proxy({}, {get:()=>()=>{}})},getBoundingClientRect(){return {width:1200,height:600,top:0,left:0}}};
const dom=id=>elements[id]??=Object.assign(Object.create(canvas),{style:{}});
const ctx=vm.createContext({document:{getElementById:dom},ImageData:class{}});
vm.runInContext(html.split('<script>')[1].split('</script>')[0],ctx);
for(let id of ['high2','block','complex']){
 vm.runInContext('start("'+id+'")',ctx);
 for(let control of ['thirteen','fourteen','last','reset']){
  dom(control).onclick();
  assert(!/NaN|undefined|Infinity/.test(dom('metric').textContent+dom('chart').innerHTML+dom('regions').innerHTML));
  dom('p2').onpointermove({clientX:600,clientY:400});
  assert(dom('read').textContent.includes('Ω·m'));
 }
 assert(dom('note').textContent.includes('入选结果'));
 const gap=vm.runInContext('d.gap',ctx);
 assert(dom('metric').textContent.includes(gap.lg.toFixed(4))&&dom('metric').textContent.includes(gap.l2.toFixed(2)));
 console.log(id,dom('metric').textContent);
}
fs.writeFileSync(out+'/index.html',html);
