'use strict';
const fs=require('fs'),assert=require('assert'),{names,zones,cases,history,lines}=require('./models');
const final=process.argv.includes('--final'),out=final?'results':'progress';
const load=key=>{const [h,...data]=lines(out+'/'+key+'.csv').map(s=>s.split(','));return data.map(r=>Object.fromEntries(h.map((k,i)=>[k,r[i]])))};
const comparison=load('compare'),pick=load('selected'),common=load('common'),obs=load('observations'),audit=load('audit'),start=load('start'),matrix=load('dat-check'),diag=load('diagnosis'),same=load('same-iteration'),rounds=load('rounds'),each=load('iteration');
const fix=(x,n=2)=>Number(x).toFixed(n),err=(x,n=2)=>Number(x).toExponential(n),pct=x=>fix(x)+'%',sign=x=>(x>0?'+':'')+pct(x),rms=x=>fix(x,6),dex=x=>fix(x,4);
const name=x=>names[x.case],get=(group,id)=>group.find(x=>x.case===id);
const max=(seq,k)=>Math.max(...seq.map(v=>+v[k]));
const small=x=>+x<.0001?err(x):rms(x);
if(final){assert(matrix.length===141&&each.length===135);assert.deepStrictEqual(pick.map(r=>[r.case,+r.F_step,+r.C_step]),[['high2',9,15],['block',8,11],['complex',10,15]]);}
let text='';
const add=(...paras)=>{for(let p of paras)text+=p+'\n\n'};
function table(h,rows){
 let line=r=>'| '+r.join(' | ')+' |\n';
 const head=h.split('|'); text+=line(head)+line(head.map((s,i)=>i?'---:':':---'));
 for(let row of rows){assert.equal(row.length,head.length);text+=line(row)}
 text+='\n';
}
add('# RMT 三组完整反演验证','2026-12-21　·　[离线交互剖面](index.html)　·　[三组总图](sections.png)　·　[逐轮 RMS](iteration.csv)　·　[分区统计](compare.csv)',
'**结论**　前 15 轮分别选取最低数据 RMS 后，两版在双异常体上的空间分布最接近。高阻覆盖层下的深部高阻体都明显偏低，复杂地形的倾斜低阻体都偏高。三组入选模型相对原程序的面积加权相对 L₂ 差为 16.92%～22.37%。这组历史对比不能证明转换语言造成了同样大小的误差，也不能据此认定精度等价。',
'原程序采用本地历史归档的 15 轮结果。C++ 使用现有 Windows 可执行文件，三组各运行 30 轮。未重新运行 Fortran，未改动原程序、当前计算代码、默认算例或反演参数。原版和 C++ 均只在各自第 1～15 轮内按原始数据 RMS 由小到大选择，排除初始态。第 16～30 轮、真实模型和重新评分均不参与选轮。',
'## 1　入选结果',
'各自 RMS 按各自生成的合成观测计算。为消除观测定义不同带来的评分差异，另将入选的历史模型读回，用当前 C++ 正演器预测，并与同一份 C++ 合成观测比较。表中的“统一重评”仅指这一项，C++ 的本轮 RMS 已使用该观测。');
table('算例|原程序轮次|原 RMS|C++ 轮次|C++ RMS|原模型统一重评|同一观测下 C++ RMS 相对变化',pick.map(r=>[name(r),r.F_step,rms(r.F_score),r.C_step,rms(r.C_score),rms(r.F_model_on_C_data),sign(100*(r.C_score/r.F_model_on_C_data-1))]));
add('高阻体和双异常体的入选 C++ 模型更贴合当前合成观测。复杂地形中原程序入选模型的数据拟合更好。双异常体第 11 轮的 C++ 数据 RMS 最低，但第 15 轮中心区域的真值对数误差更小（0.1291 对 0.1473 dex），说明两个指标的最小值可能落在不同轮次。仍按指定规则选择第 11 轮。',
'![同一比例的真实模型、原程序与 C++ 反演结果](sections.png)',
'黑线是根据三角形两侧真实电阻率变化绘制的分区边界。上下、左右坐标等比例，纵轴为相对高程。电阻率色标统一为 100～10,000 Ω·m。颜色在两端饱和，统计使用文件中的原始数值。图中三角形按单元着色，未平滑或插值。',
'## 2　对真值与对原程序的差异',
'主区域采用两版 MATLAB 绘图的重合范围，即单元重心满足 −600 < x < 600 m、y > −500 m 的地下单元。每组总面积 600,000 m²，复杂地形采用真实起伏地表。按原网格编号比对，避免将不同输出范围的 DAT 行号直接配对。');
function mainTable(zone){
 table('算例|原 对真值 dex|C++ 对真值 dex|两版间 dex|原 对真值 L₂|C++ 对真值 L₂|C++ 对原 L₂|两版 MAE（Ω·m）',comparison.filter(r=>r.region===zone).map(r=>[name(r),dex(r.F_truth_logRMSE),dex(r.C_truth_logRMSE),dex(r.C_F_logRMSE),pct(r.F_truth_relL2_pct),pct(r.C_truth_relL2_pct),pct(r.C_F_relL2_pct),fix(r.C_F_MAE_R)]));
}
mainTable('central');
add('三组 C++ 中心区域对真值的对数均方根误差均略低。在线性电阻率相对 L₂ 指标上，复杂地形原程序较低。低阻异常体仅占复杂地形中心区面积的 6.67%，背景误差下降会掩盖低阻体内部误差增加。不能从全区平均直接推断异常体恢复精度。','### 按真实地质分区比较','下表给出每个真实分区内的面积加权电阻率算术均值（Ω·m）。偏差按均值计算，有正负抵消，最后一列是该区逐单元两版间相对 L₂。');
table('分区|真值|原程序|C++|原均值偏差|C++ 均值偏差|C++ 相对原均值|两版 L₂',comparison.filter(r=>/^r\d/.test(r.region)).map(r=>[name(r)+' · '+zones[r.case][r.region.slice(1)],fix(r.truth_mean,0),fix(r.F_mean),fix(r.C_mean),sign(r.F_mean_bias_pct),sign(r.C_mean_bias_pct),sign(r.C_F_mean_bias_pct),pct(r.C_F_relL2_pct)]));
add('- **高阻体**　覆盖层厚 100 m，真值 10,000 Ω·m。两版覆盖层均值偏差均在 2% 内，但分区内仍有明显起伏。深部高阻体位于 x = ±200 m 之间，深 200～300 m，真值为下伏背景的 10 倍。按恢复的分区均值计算，原程序和 C++ 的深部高阻体与下伏背景之比分别仅为 1.04 和 1.28，深部电阻率反差恢复很弱。\n- **双异常体**　背景 1,000 Ω·m，深 50～150 m。左右两侧分别为 x = −200～−100 m 的高阻体和 x = 100～200 m 的低阻体。两版能区分高低阻及大致位置。C++ 左侧均值更接近真值，右侧均值偏高更多。图中可见低阻向下延伸，高阻区存在局部高值，不能用峰值代替整个异常体。\n- **复杂地形**　地表高程起伏 ±100 m。低阻体向右下方倾斜，x 从 −200 至 200 m，顶面高程从 −50 降至 −200 m，垂向厚 100 m。两版能反映倾向，低阻体下部恢复偏弱。与原程序相比，C++ 的异常体均值高 24.10%，该区单元相对 L₂ 差达 49.58%。',
'### 扩大统计范围的核查',
'在两版的完整 VTK 上同时使用当前 C++ 绘图窗口（−1000 < x < 1000 m，y > −1000 m，排除空气）重算。区域改变后，复杂地形对真值的对数误差排序也发生变化。以下为补充结果。');
mainTable('cpp_display');
add('## 3　同轮次与末轮','第 1、10、13、14、15 轮按相同轮次比较。最后三行对比归档末轮与 C++ 末轮。更多配对见 [轮次表](rounds.csv) 和 [前 15 轮同轮对照](same-iteration.csv)。');
const by=(id,k,t)=>each.find(r=>r.case===id&&r.version===k&&+r.iteration===+t);
const lines2=same.filter(r=>[1,10,13,14,15].includes(+r.iteration)).map(r=>[name(r),r.iteration,r.iteration,rms(r.F_score),rms(r.C_score),dex(by(r.case,'F',r.iteration).central_logRMSE),dex(by(r.case,'C',r.iteration).central_logRMSE),pct(r.central_C_F_relL2_pct)]);
table('算例|原轮次|C++ 轮次|原 RMS|C++ RMS|原 对真值 dex|C++ 对真值 dex|两版 L₂',lines2.concat(rounds.filter(r=>+r.F_iteration===15&&+r.C_iteration===30).map(r=>[name(r),15,30,rms(r.F_RMS),rms(r.C_RMS),dex(r.F_truth_dex),dex(r.C_truth_dex),pct(r.C_F_L2_pct)])));
add('两版第 1 轮的模型相对 L₂ 差约为 0.014%～0.272%。至第 15 轮，同轮差异已扩大到 32.78%～55.86%。入选轮次不同能缩小这三组的模型间差异，但不能用入选模型代替同轮次的程序复现检验。','## 4　位移电流、视电阻率定义与历史版本',
'三个算例的历史输入及工作副本均为 RMT、TEM、联合反演视电阻率与相位、合成观测、无噪声。25 个频率从 1,000 至 251,000 Hz，21 个测点，每轮含 TE 和 TM 共 1,050 对视电阻率与相位。frequency.txt 最后一项为 1。先前 [MT 半空间测试](../../halfspace-20261218/均匀半空间验证.md) 的位移电流开关为 0。应针对同一算例核对开关、频段和输出定义。',
'当前 [系统矩阵](../../../src/F_add_element.cpp)、[边界](../../../src/F_boundary.cpp) 和 [TM 后处理](../../../src/F_postprocess.cpp) 均有位移电流分支。当前 [C++ 后处理](../../../src/F_postprocess.cpp) 与 [指定迁移的 Fortran](E:/2DMTRMT_inversion/src/F_postprocess.f90) 使用 ρ₀ = |Z|²/(ωμ)。[历史 RMT 后处理](E:/RMT_res/2DMTRMT_inversion-6/src/F_postprocess.f90) 第 42 和 68 行还带介电项。在分母有效时，可用 ρ₀/√(1−(ωερ₀)²) 离线核查后一种定义。',
'下表的直接对比均保留完整的 1,050 点。前两列比较真实模型的两份合成观测，后两列固定同一历史入选模型，对比当前正演响应与该模型的历史响应。相对差取绝对值，分母为历史值。');
table('算例|观测平均差 %|观测最大差 %|同一入选模型平均差 %|同一入选模型最大差 %|同模型最大相位差 °',common.map(r=>[name(r),small(get(obs,r.case).avg_r_pct),small(get(obs,r.case).max_r_pct),small(r.recF_F_mean_pct),small(r.recF_F_max_pct),err(r.recF_F_phase_max)]));
add('历史源码 TE 第一测点在赋值前使用 ε，各频率的首个 TE 点无法从代码可靠还原。仅离线公式试验排除这 25 点，每组每个状态余 1,025 点。其余 TE 使用同频前一测点 ε，TM 使用当前测点 ε，三组相对介电常数均为 1。');
table('算例|对象|点数|换算前最大差 %|离线换算后最大差 %',diag.map(r=>[name(r),r.object==='observed'?'合成观测':'历史入选模型',r.n,small(r.direct_max_pct),small(r.converted_max_pct)]));
add('高阻体和复杂地形的同模型差异可由该公式解释到极小残差。双异常体原始响应已高度一致，再换算反而偏离。这一试验只检验视电阻率定义，未改动入选模型、RMS、观测或求解过程。它也不能单独解释后期反演轨迹的差异。',
'### 初值与迭代路径',
'由各自 1,050 条合成视电阻率的算术平均复算初值，与日志相符。历史工程的 [main.f90](E:/RMT_res/2DMTRMT_inversion-6/src/main.f90) 描述 15 轮、λ 衰减乘 0.5，[Jacobian_TEM](E:/RMT_res/2DMTRMT_inversion-6/src/I_sensitivity.f90) 的几何范围为横向 ±1000 m、y > −1000 m。当前 [main.cpp](../../../src/main.cpp) 对应 30 轮、衰减乘 0.7，[Jacobian_TEM](../../../src/I_sensitivity.cpp) 使用横向 ±1100 m、y > −1500 m。下表按源码条件列出几何上落在 TEM 范围内的地下单元数，实际 Jacobian 非零列数未作推断。');
table('算例|版本|初始电阻率 Ω·m|首次 λ|TEM 范围单元数|MATLAB 反演单元数',start.map(r=>[name(r),r.version==='F'?'历史':'C++',rms(r.initial_R),rms(r.initial_lmd),r.geometric_TEM_window_ground_cells,r.inv_plot_cells]));
add('历史归档缺少每次运行的二进制文件与编译版本对应记录，不能直接认定所有结果由同一份历史源码生成。初始模型、λ、灵敏度范围和正则化衰减都可能影响迭代。双异常体即使同一模型的正演高度一致，后续也出现了明显反演差异。当前证据不足以量化各项原因所占比例，或把差异直接归于编程语言、线性求解器或位移电流开关。');
fs.writeFileSync(out+'/反演验证报告.md',text);
