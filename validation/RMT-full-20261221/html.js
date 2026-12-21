'use strict';
const fs=require('fs'),path=require('path'),assert=require('assert'),out=process.argv.includes('--final')?'results':'progress';
const md=fs.readFileSync(out+'/反演验证报告.md','utf8');
assert(!/undefined|\bNaN\b|Infinity/.test(md));
const esc=s=>s.replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;');
let count=0;
const rich=s=>esc(s).replace(/\*\*(.*?)\*\*/g,'<b>$1</b>').replace(/(!?)\[([^\]]+)\]\(([^)]+)\)/g,(_,img,title,file)=>{
 if(out==='results')assert(fs.existsSync(path.resolve(out,file)),file);
 count++;if(path.isAbsolute(file))file='file:///'+file;
 return img?'<a href="'+file+'"><img src="'+file+'" alt="'+title+'"></a>':'<a href="'+file+'">'+title+'</a>';
});
const body=md.trim().split(/(?:\r?\n){2,}/).map(s=>{
 if(s.startsWith('#')){let k=s.match(/^#+/)[0].length;return '<h'+k+'>'+rich(s.slice(k+1))+'</h'+k+'>'}
 if(s.startsWith('~~~'))return '<pre>'+esc(s.split('\n').slice(1,-1).join('\n'))+'</pre>';
 if(s.startsWith('|'))return '<div><table>'+s.split('\n').filter((v,i)=>i!==1&&v.trim()).map((v,i)=>{
   const tag=i?'td':'th';
   return '<tr>'+v.split('|').slice(1,-1).map(t=>'<'+tag+'>'+rich(t)+'</'+tag+'>').join('')+'</tr>';
 }).join('')+'</table></div>';
 if(s.startsWith('- '))return '<ul>'+s.split('\n').map(t=>'<li>'+rich(t.slice(2))+'</li>').join('')+'</ul>';
 return '<p>'+rich(s)+'</p>';
}).join('\n');
const page='<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>RMT 反演验证报告</title><style>body{margin:auto;max-width:1180px;padding:20px 4vw 90px;color:#1a3345;font:16px/1.85 "Microsoft YaHei",sans-serif;overflow-wrap:anywhere;font-variant-numeric:tabular-nums}h1{font-size:32px}h2{margin-top:2.2em;padding-top:.75em;border-top:1px solid #cddfe6;color:#00645d;font-size:23px}b{color:#005e59}a{color:#006269;text-underline-offset:4px}img{width:100%}pre,div{overflow:auto}table{width:100%;border-collapse:collapse;font-size:14px;white-space:nowrap}th,td{text-align:right;padding:6px 10px;border-bottom:1px solid #d8e0ea}th{background:#18384a;color:white}tr:nth-child(odd){background:#f5f9fa}td:first-child,th:first-child{text-align:left}li{margin-bottom:8px}pre{font-size:14px;background:#f1f5f7;padding:14px}h2,h3{break-after:avoid}tr,img{break-inside:avoid}@media print{body{font-size:11pt;padding:0}table{font-size:8pt;white-space:normal}th,td{padding:3px}th{color:black}pre{white-space:pre-wrap}}</style>'+body+'</html>';
fs.writeFileSync(out+'/report.html',page);
console.log(count,'report links;',page.match(/<table>/g).length,'tables');

