'use strict';
const fs=require('fs'),{lines,names,history}=require('./models');
const out=process.argv.includes('--final')?'results':'progress';
const read=k=>{let [h,...rows]=lines(out+'/'+k+'.csv').map(s=>s.split(','));return rows.map(r=>Object.fromEntries(h.map((v,i)=>[v,r[i]])))};
const audit=read('audit'),dat=read('dat-check'),manifest=read('sha256'),selections=read('selected');
const max=(group,key)=>Math.max(...group.map(r=>+r[key])).toExponential(3),recs=a=>a.reduce((s,r)=>s+Number(r.responses),0);
const target=out+'/反演验证报告.md';
let report=fs.readFileSync(target,'utf8').split('## 5　')[0];
const add=(...arr)=>report+=arr.join('\n\n')+'\n\n';
const line=a=>'| '+a.join(' | ')+' |\n';
const ctrl=read('control');
report=report.replace('### 初值与迭代路径','**独立回读验证**　同一正演器分别回读三组 C++ 入选 VTK，重新计算 3,150 条响应。相对各自原始 r0_fwd.txt，视电阻率最大相对差为 '+max(ctrl,'max_R_pct')+'%，相位最大绝对差为 '+max(ctrl,'max_phase_deg')+'°。这支持了由 VTK 回读并统一重评的做法。该误差只衡量本版文件回读和正演的一致性。[回读记录](control.csv)\n\n### 初值与迭代路径');
add('## 5　计算口径与核验记录',
'三角形 i 的面积记作 Aᵢ，待评价电阻率为 mᵢ，参考值为 rᵢ。评价恢复能力时 r 为真值，两版对比时 r 为原程序输出。',
'- 模型对数误差（dex）为 √[Σ Aᵢ log₁₀²(mᵢ/rᵢ) / Σ Aᵢ]，高低电阻率按倍数衡量。\n- 相对 L₂（%）为 100 × √[Σ Aᵢ (mᵢ−rᵢ)² / Σ Aᵢ rᵢ²]。大电阻率单元对线性误差影响更大。\n- MAE（Ω·m）为 Σ Aᵢ |mᵢ−rᵢ| / Σ Aᵢ。分区均值为 Σ Aᵢ mᵢ / Σ Aᵢ。\n- 数据 RMS 为 √{Σ[(log₁₀ρ预测 − log₁₀ρ观测)² + ((φ预测 − φ观测)/φ观测)²] / 2100}。每个测点、频率、极化组合贡献两个量。仅复算更新后轮次，初始化的单独日志未用于选轮。',
'复核了原程序 '+recs(audit.filter(r=>r.version==='F')).toLocaleString('en-US')+' 条和 C++ '+recs(audit.filter(r=>r.version==='C')).toLocaleString('en-US')+' 条响应对，复算 RMS 与对应日志的最大绝对差为 '+max(audit,'max_abs_RMS_diff')+'。这项检查只反映各自输出的内部一致性。');
report+=line(['算例','版本','有效轮次','每轮响应对','反演单元数','正演单元数','中心区单元数','最大 RMS 复算差'])+line([':---','---:','---:','---:','---:','---:','---:','---:']);
for(let r of audit)report+=line([names[r.case],r.version==='F'?'原程序':'C++',r.steps,1050,r.inverse_cells,r.forward_cells,r.central_cells,Number(r.max_abs_RMS_diff).toExponential(2)]);
add('\n每轮 VTK 节点和三角形连接关系均按输入网格逐个核查。真实电阻率从 inversion.ele 的区域号和 model_attribute.poly 获取。逐区核对了正反演两套网格的真实面积。另检查正演真值与 MATLAB 导出，坐标最大绝对差 '+max(dat,'max_coord_diff_m')+' m，电阻率最大相对差 '+max(dat,'max_R_relative_diff')+'。输出 VTK 中空气可能用 1,000 占位，统计和绘图均使用输入网格真值空气掩码。',
audit.some(r=>r.version==='C'&&r.process_exit==='unknown')?'**进程记录限制**　此次启动任务的 PowerShell 脚本在等待进程结束后读取 ExitTime 时发生空值错误，外层脚本返回 1，未取得 iag.exe 的退出码，记录为 unknown。三组均检查第 30 轮的模型、逐点响应、30 个单轮耗时文件、完整 RMS 表、最终耗时行和空标准错误流。完整性结论依据输出内容。验证目录的 run.ps1 已单独改为保留进程句柄、记录等待完成时间并容许退出码缺失。运行中的求解程序未替换。':'复跑退出码见 audit.csv。',
'## 6　文件与复现',
'使用 [现有程序](../../../examples/iag.exe)，SHA-256 为 '+manifest.find(r=>r.file.endsWith('iag.exe')).sha256+'。各算例直接使用相应归档的 forward.node、forward.ele、inversion.node、inversion.ele、inversion.neigh、全部输入 poly、frequency.txt 和 inversion_settings.txt。逐个校验哈希。未复制历史反演结果作为起始模型，未重新剖分网格。');
for(let r of selections){
 const id=r.case;
 add('**'+names[id]+'**　[历史归档]('+history(id)+')　·　[本次完整运行](../'+id+'/)　·　[真值]('+id+'/truth.vtk)　·　[原第 '+r.F_step+' 轮]('+id+'/archive-'+r.F_step+'-output_resistivity.vtk)　·　[C++ 第 '+r.C_step+' 轮]('+id+'/cpp-'+r.C_step+'-output_resistivity.vtk)　·　[配对 VTK]('+id+'/compare.vtk)　·　[逐单元]('+id+'-cells.csv)　·　[逐响应]('+id+'-responses.csv)');
}
add(fs.readFileSync('reproduce.md','utf8'));
fs.writeFileSync(target,report);
