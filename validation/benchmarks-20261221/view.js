const fs=require('fs'),assert=require('assert');process.chdir(__dirname);
const data=f=>fs.readFileSync(f+'.csv','utf8').trim().split(/\r?\n/).slice(1).map(l=>l.split(',').map(x=>isNaN(+x)?x:+x));
const table=data('by-stage'), summary=data('by-mode'), truth=data('truth'), freqs=data('by-frequency');
assert.equal(table.length,31);assert.equal(table.reduce((s,r)=>s+r[3],0),31290);assert.equal(table.reduce((s,r)=>s+r[15],0),31287);
const tmpl=fs.readFileSync('template.html','utf8');
const content=tmpl.replace('/*DATA*/',JSON.stringify({table,summary,truth,freqs}));
fs.writeFileSync('index.html',content);
const els={};for(let key of ['model','stage','plot','stats','rows','csv','freq'])els[key]={innerHTML:'',value:'',options:[]};
const ctx={document:{getElementById:k=>els[k]}};require('vm').runInNewContext(content.split('<script>')[1].split('</script>')[0],ctx);
for(let [name,t] of table){
 els.model.value=name;els.stage.value=t;ctx.draw();
 assert(els.plot.innerHTML.includes('<svg'));assert(!JSON.stringify(els).includes('NaN'));
 assert(fs.existsSync(els.csv.href));
}
console.log('PASS 31 model states, 31290 phase and 31287 resistivity comparisons');

