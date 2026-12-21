在 ParaView 中打开 compare.vtk，按单元字段 central = 1 做 Threshold，依次显示 true_R、archive_R、cpp_R，统一对数色标 100～10000 Ω·m。log10_C_over_F 正值表示 C++ 更高，负值表示 C++ 更低。查看外部区域时先选择 is_ground = 1。交互页用 8 位有效数字显示单元电阻率，CSV 和模型指标用原始文件精度。

[逐轮数据](iteration.csv) · [入选模型](selected.csv) · [分区逐轮](regions.csv) · [统一重评](common.csv) · [合成观测](observations.csv) · [离线公式](diagnosis.csv) · [公式逐点](diagnosis-points.csv) · [初始量](start.csv) · [网格](mesh-check.csv) · [DAT 核查](dat-check.csv) · [完整性](audit.csv) · [哈希清单](sha256.csv)

### 用现有输出重建报告

在验证目录内执行下列命令。依赖本机 Node.js 24 和 Inkscape 命令行，仅用于分析与制图。查看现有网页和 PNG 无需这些工具。

~~~powershell
Set-Location 'E:\TS2DInver\validation\RMT-full-20261221'
powershell -NoProfile -ExecutionPolicy Bypass -File .\summarize.ps1
~~~

### 在新目录中重做反演

以下命令使用独立空目录，按顺序运行以便控制资源占用。原目录和两版源码均保留。统一重评另需现有 build/libiag_core.a、MinGW、MKL 和相邻 benchmarks-20261221、diagnostics-20261218 目录。

~~~powershell
Set-Location 'E:\TS2DInver\validation\RMT-full-20261221'
$dest = New-Item -ItemType Directory -Path ("..\RMT-replay-" + (Get-Date -Format 'yyyyMMdd-HHmmss')) -ErrorAction Stop
Copy-Item -Path *.js, *.ps1, viewer.html, reproduce.md -Destination $dest.FullName
Set-Location $dest.FullName
foreach ($k in 'high2','block','complex') {
    powershell -NoProfile -ExecutionPolicy Bypass -File .\run.ps1 -Case $k
    if ($LASTEXITCODE -ne 0) { throw "Check $k" }
}
powershell -NoProfile -ExecutionPolicy Bypass -File .\common.ps1
if ($LASTEXITCODE -ne 0) { throw 'Check common' }
powershell -NoProfile -ExecutionPolicy Bypass -File .\control.ps1
if ($LASTEXITCODE -ne 0) { throw 'Check control' }
powershell -NoProfile -ExecutionPolicy Bypass -File .\summarize.ps1
~~~

脚本自动复核本次入选轮次。若复跑时入选轮次改变，先检查新生成的 selected.csv 和 iteration.csv，并重新核对文字结论。原始计算程序不依赖 Node.js、Inkscape 或验证脚本。
