# TS2DInver · Windows x64

本项目使用 C++17。双击 [run.bat](examples/run.bat) 可选择生成模型、剖分网格、独立正演或完整反演。完整反演成功后，批处理自动生成离线交互页面和 SVG。

### 选择 lowblock 输入

| 运行方式 | 网格 | 反演初值 |
|---|---|---|
| 把 [lowblock.poly](examples/lowblock.poly) 拖到 run.bat 上，按 4 | 原手写模型 | 读取 [inversion_settings.txt](examples/inversion_settings.txt)，当前为一维 Bostick（`1 0.5`） |
| 双击 run.bat，按 4 | [参数模板](examples/models/lowblock) 自动生成的自适应网格 | 模板目录未提供设置时用均匀初值（`0 0.5`） |

两套网格不同。复现均匀初值的 14 轮历史基准时，使用原手写模型，并将其配套参数末行设为 `0 0.5`。详见[运行及绘图说明](TEM运行与查看反演结果.md)。

## 桌面版试用

桌面版支持均匀初值和一维 Bostick 初值。点击 **开始反演** 后可在确认框中选择初始模型和 TM 权重。完成后点击 **查看反演结果**，浏览器会打开离线交互图。

双击 [start-gui.cmd](start-gui.cmd) 或打开 `out\desktop\TS2DInver.exe`。保留项目目录结构，界面直接调用 `examples` 下的原有程序。默认从 [lowblock](examples/models/lowblock) 的 21 个测点和 29 个频率开始。

右上角可选 **MT / AMT**。两者均调用现有 MT 求解器，联合计算 TE 和 TM，关闭位移电流。切换方法保留频率表，计算输入相同时可复用网格。选择 AMT 后，在 **频率** 窗口可选填 10 至 10,000 Hz 的 31 个对数等距示例频点，点“应用”才生效。AMT 的桌面标记保存在输入目录的 `ts2d-method.txt`，求解器设置仍为 MT。桌面版暂不接入 RMT。

### 建模与导入

- **项目** 菜单可以切换到均匀半空间、三层模型或默认 lowblock。点 **水平地层** 从上往下填写电阻率和厚度，末层厚度填 0。点 **新增** 添加矩形、圆形、旋转椭圆、三角形或其他凸多边形。用下拉框选中不同异常体编辑。多边形沿边界输入，不能自交、重叠或跨地层。
- **坐标** 以地表下的深度显示，写文件时换算为 z = 高程 − 深度。椭圆按 x 向右、z 向上定义逆时针角度。矩形和多边形的实际 x、z 须为整米。圆和椭圆预览为标称轮廓，生成器会对离散顶点取整，实际边界以剖分结果为准。
- **测点** 可按起点、间距、数量和统一高程生成，x 须递增。**频率** 支持按范围和数量生成对数等距频率或保留自定义顺序，绘图按频率排序。可逐行编辑，粘贴表格或导入 Excel（`.xlsx`）、CSV、TXT，选择工作表、数据列和起始行。公式只读已有缓存值。不同高程会阻止应用，不会自动抹平。旧版 `.xls` 需要先另存为 `.xlsx`。
- **打开模型文件** 可选 `2D_model.txt`，同目录须有 `f.poly` 或 `frequency.txt`。也可选手写的 `lowblock.poly` 等模型，须配套同目录的 `model_attribute.poly`、`model_refinement.poly`、`frequency.txt` 和 `inversion_settings.txt`。有参数文件又有生成文件时，打开目录优先读参数，要保留旧分区请选择具体的模型 `.poly`。
- **旧网格** 默认保留区域编号和加密设置。对识别出的矩形和水平层可改参数。可选物性变化时固定网格，优先使用本次已完成的网格，或检查原目录内的正反演网格后复用。几何、测点或频率变化时重新剖分。要调整测线或增加异常体，请先切换自适应剖分。无法可靠识别的复杂边界只能按原模型查看和计算。
- **参数另存为** 输入一个新的目录名，保存后可用 **打开项目目录** 继续编辑。切换模板、恢复默认或关闭软件前请先保存。这里保存的是计算输入。保存任务记录和结果请用 **保存项目**。

### 保存项目与双机协作

详细步骤见 [桌面版使用说明](desktop/USAGE.md)。首次点 **项目 → 保存项目** 并输入新文件夹名，后续可用 Ctrl+S。项目用 `project.json` 指向 `draft` 内当前参数，`runs` 内每次任务有独立快照。重新打开项目后可以继续编辑，查看历史网格和正演响应。修改参数后，旧结果仍对应当时的输入。

在 **项目 → 打包项目** 里独立勾选网格和结果。两项都不选时只携带当前参数。另一台电脑用 **导入项目包** 选择 ZIP 和新目录。项目文件使用相对路径，表格只保留应用过的数值。任务日志和观测文件可能含有原始数据。请勿在两台机器同时写入同一目录。

程序包和项目包分开。开发机运行 [package-desktop.ps1](package-desktop.ps1) 会构建桌面目标，将已有计算程序、运行库和默认参数复制到 `out/release` 的新目录，离屏检查界面启动后生成便携 ZIP。两机均可解压至可写目录，直接启动其中的 `TS2DInver.exe`。脚本默认使用下文所列工具链和本地 CMake 许可文件。

### 计算与查看

1. 修改参数只更新预览。直接点 **开始正演** 会按需补齐文件和网格。也可单独点 **生成模型** 或 **剖分网格**，完成该步即停。
2. 网格页可切换粗、细网格。滚轮缩放、拖动平移，双击回到测区。修改参数后旧结果有提示，新计算成功后才更新。可以停止正演。
3. **运行目录** 打开最近一次任务目录，未保存项目在 `out/jobs/时间-编号/`，已保存项目在项目的 `runs/时间-编号/`。其中 `input/` 保存输入快照，`case/` 存放生成和计算文件，`case/output/forward.csv` 是完整响应，`run.log` 是运行日志。任务完成状态见 `task.txt`。
4. **开始反演** 须二次确认。**最大迭代次数** 默认为 15，可填正整数。桌面端按需准备网格后调用 `iag.exe --max-iterations N`，按 MT、TEM、含相位、不加噪声运行。可选合成数据、匹配的正演观测文件或手动选文件。默认模板使用均匀初值，打开原手写 `.poly` 时会预选其配套设置中的 Bostick 初值及 TM 权重。进度按完整的迭代记录更新，初始 RMS 不计入轮次。完成后由 `plot.exe` 生成两种风格的图，**反演目录** 可打开本次 `case`，**查看反演结果** 打开 `plots/index.html`。
5. 点击 **停止任务** 后，至少有一轮完整写出即可点击 **查看反演结果**，或通过 **项目 → 任务记录… → 查看** 补画。保留“已停止”状态，未完成的轮次不参与预览和最小 RMS 选择。计算时关闭窗口可选择后台运行、停止并退出或取消。单击托盘图标恢复。不支持重启后续算。

从旧版升级时请依次运行 `build.cmd` 和 `build-gui.cmd`，同步更新求解器、绘图程序和桌面端。直接调用 `iag.exe` 默认运行 15 轮，可用 `iag.exe --max-iterations 30` 指定 30 轮。

### 联动查看测深曲线和拟断面

- **项目 → 打开正演结果** 选择已完成任务的 `output/forward.csv`，可直接查看历史响应，无需重新计算。请保留原目录结构及同一任务的输入和频率文件。导入数据不会作为下一次正演的网格缓存。
- **03 正演曲线** 同时显示 TE、TM 的视电阻率与相位。移动鼠标预览最近的频点，单击选定。曲线和拟断面共享测点、频率选择器。
- **04 拟断面** 选择 TE 或 TM 的视电阻率、相位。横轴为实际测点位置，纵轴为对数频率，高频在上。单击选中最近的测点和频率，双击转到对应测深曲线。纵轴不代表地下深度。
- **平滑显示** 默认打开，按水平距离与对数频率做双线性插值。视电阻率在对数域着色，相位在线性域着色，同一物理量的 TE 与 TM 共用色标范围。关闭平滑后按最近采样值着色。底部读数始终来自所选的原始记录。

界面回放用已有默认 lowblock 的 `output/forward.csv`。`ProjectCheck` 需同一任务的完整 `case` 目录，使用临时目录里的 `TaskStub` 模拟计算程序，调用真实的 `plot.exe`，检查初始模型、RMS 进度、预览及补画、取消、后台、进程树停止、四种打包组合、旧模型和外部正演归档。以下检查不运行真实求解器。

```powershell
.\build-gui.cmd --target ResponseCheck ProjectCheck
.\out\desktop\ProjectCheck.exe "已有的 lowblock 任务路径\case"
.\out\desktop\ResponseCheck.exe "已有的 lowblock 任务路径\case\output\forward.csv"
```

### 在另一台电脑构建桌面版

先按下方说明用 `build.cmd` 准备原有计算程序。另行配置 Qt 6.8.3 MinGW x64 的 qtbase（Excel 读取使用 Qt CorePrivate 里的 ZIP 读取器，需要对应版本的私有头文件） 以及 Qt 配套的 MinGW 13.1.0 64 位工具链，双击 [build-gui.cmd](build-gui.cmd)。Qt 和求解器分别编译，避免将原求解器的 UCRT 工具链与 Qt 的 MSVCRT 库混用。构建脚本默认在 `.tools\6.8.3\mingw_64` 和 `.tools\Tools\mingw1310_64` 查找，可按实际安装路径指定。无需修改系统 PATH。

```powershell
$env:TS2D_QT = 'C:\Qt\6.8.3\mingw_64'
$env:TS2D_QT_MINGW = 'C:\Qt\Tools\mingw1310_64'
.\build-gui.cmd
```

可选测试须手动执行。三项均会做真实正演，不会反演。第一项验证分步执行、网格复用、改深重算及中止。第二项验证模型和表格导入、另存重开、旧分区与固定网格、自适应剖分及均匀半空间和层状模型正演。第三项通过隐藏的 Qt 窗口测试按钮、绘图和结果标记，并将截图保存到 `out/`。若有原始 lowblock 基准目录，可将其作为 `WorkflowCheck.exe` 的参数，额外核对所有响应。

```powershell
.\build-gui.cmd --target WorkflowCheck ModelCheck WindowCheck
$env:QT_FORCE_STDERR_LOGGING = '1'
.\out\desktop\WorkflowCheck.exe
.\out\desktop\ModelCheck.exe
.\out\desktop\WindowCheck.exe
```

## 选择运行方式

双击 [examples/run.bat](examples/run.bat) 打开菜单，默认读取 [lowblock 参数模板](examples/models/lowblock)。也可把自己的参数文件夹、已生成的模型文件夹或原手写的 [lowblock.poly](examples/lowblock.poly) 拖到 run.bat 上。窗口先显示本次输入路径，按数字选择，按 0 退出。只有选择 4 或显式指定 `--invert` 才会启动反演。

| 按键 | 操作 | 输出 | 命令行选项 |
|---|---|---|---|
| 1 | 仅生成模型文件 | `examples/generated/模型名_数字_数字/` 下的输入文件 | `--generate-only` |
| 2 | 仅剖分网格 | `inversion_model.vtk`、`forward_model.vtk` 及两套网格 | `--mesh-only` |
| 3 | 独立正演 | `output/forward.csv` 和 `output/observed_data.txt` | `--forward-only` |
| 4 | 完整反演 | 每轮模型和预测响应、`output/RMS.txt`、`plots/index.html` 和 `plots/svg` | `--invert` |

选项 1 需要包含两份参数的文件夹。选项 2、3、4 会在 `examples/run_数字_数字/` 新建独立目录，窗口中的 `Working directory` 为本次路径。从参数开始会自动生成所需输入，从已有模型开始则直接使用模型。可直接选 3，无需先按 1 和 2。双击 [generate.bat](examples/generate.bat) 仍可直接生成文件。

在项目根目录用 PowerShell 也可以直接指定操作。下面四行是独立示例，最后一行会开始反演。

```powershell
.\examples\run.bat --generate-only
.\examples\run.bat ".\examples\models\lowblock" --mesh-only
.\examples\run.bat ".\examples\models\lowblock" --forward-only
.\examples\run.bat ".\examples\lowblock.poly" --invert
```

新电脑运行 [build.cmd](build.cmd) 构建完整程序，包含独立正演 `forward.exe` 和反演 `iag.exe`。只做 1、2 时可以用 [build-model.cmd](build-model.cmd)，只需 MinGW-w64、CMake 和 Ninja，无需 MKL。

## 独立正演

正演直接使用输入模型的物性、测点和频率，按 `inversion_settings.txt` 选择 MT / RMT 及 TE、TM 或 TEM（TE 和 TM 联合），位移电流取自 `frequency.txt`。调用原有限元求解和后处理，不读取观测数据、不加噪、不构建反演映射、不迭代。首次准备矩阵可能需要等待，随后窗口按频率显示进度。

- **查看结果**。用 Excel 打开 `output/forward.csv`，依次为频率（Hz）、测点序号、水平坐标 x（m）、高程 z（m）、极化模式、视电阻率（Ω·m）、相位（°）。每行对应一组频率、测点和极化，默认模板有 29 × 21 × 2 = 1,218 行数据。
- **复用网格**。将选项 2 的运行目录拖到 run.bat 上选 3。目录中有 `forward.node` 和 `forward.ele` 时直接复用，同时读取 `model_attribute.poly`、`frequency.txt`、`inversion_settings.txt`。若改过几何、测线或需要重新加密，请从参数目录或模型 .poly 文件重新开始。
- **用正演数据做后续反演**。将 `output/observed_data.txt` 复制到目标输入目录，确保测点、频率、极化、是否含相位与正演时一致。在目标的 `inversion_settings.txt` 中将数据来源改为 1，噪声设为 0。第一行为记录数，之后按极化、频率、测点排列，联合模式先 TE 后 TM。相位开关为 0 时只写视电阻率，CSV 始终包含相位。

## 用简单参数生成模型

自定义模型时，复制 [lowblock 参数模板](examples/models/lowblock)，编辑以下两份文件，将整个参数文件夹拖到 generate.bat 上。

- [2D_model.txt](examples/models/lowblock/2D_model.txt) 设置地形、测点、地层和异常体。长度用 m，地下 z 为负，电阻率用 Ω·m。`LINE 21 -1000 100 0` 表示从 x = −1000 m 开始，间距 100 m，地表高程为 0，共 21 个测点。也可写测点数，再逐行填 `编号 x z`。
- 单层填背景电阻率。多层从上到下逐行填 `编号 电阻率 厚度`，末层厚度填 0。无异常体时数量填 0。多个异常体先列类型码，再为每个体写 `编号 电阻率` 和几何参数。圆形用 1，填 `中心x 中心z 半径`。椭圆用 2，填 `中心x 中心z 半轴a 半轴b 逆时针旋转角度`。凸多边形用顶点数，依次填 `编号 x z`，不重复首点。
- [f.poly](examples/models/lowblock/f.poly) 设置频率数、频率列表（Hz）和位移电流开关。默认 0 对应 MT，1 对应 RMT。需要自定义模式时可在参数目录放入 [inversion_settings.txt](examples/inversion_settings.txt)，位移电流仍由 f.poly 控制。

每次在 `examples/generated/` 新建一个目录，输出 `2D_model.poly`、`model_attribute.poly`、`model_refinement.poly`、`frequency.txt` 和 `inversion_settings.txt`。首轮按模型文件末尾的区域面积剖分，第二轮使用同一套区域编号和一份加密文件。MT / AMT 关闭位移电流时默认在测点附近自适应加密。自备分区加密文件会关闭自动局部加密。生成模型的空气编号为 1，原手工模型为 3，不能直接混用分区表。

平地 MT / AMT 正演已在最高 10,000 Hz 的算例中验证。二维异常体仅做过跨网格比较，起伏地形 TM 和高频 RMT 需另行验证。

## 完整反演与查看

选项 4 按需生成输入，依次启动 mesh.exe、iag.exe 和 plot.exe。默认模板使用 MT、TEM、合成数据、视电阻率与相位联合反演、无噪声、关闭位移电流。默认运行 15 轮，λ 衰减乘 0.7。若显示 `Preview unavailable`，反演结果仍保存在本次运行目录中，可单独补画。

- 反演成功后，run.bat 调用独立的 C++ 程序 plot.exe。双击本次运行目录的 `plots/index.html`，可在浏览器中切换 MATLAB 风格和论文图、选择迭代轮次并导出 SVG 或 PNG。页面可单独复制，离线使用。
- HTML 保留全部已完成轮次。`plots/svg` 只自动导出初始模型（有数据时）、最后 5 轮和最小 RMS 轮次，每项各有两种风格，重复轮次只导出一次。其他轮次可在页面中选中后点击“下载 SVG”。
- 给旧结果补画时，把包含 RMS 日志和轮次文件夹的运行目录拖到 [examples/plot.bat](examples/plot.bat)。无需再次反演。
- 完成后查看 output/RMS.txt，运行中查看 RMS.txt。每轮的编号目录包含 output_resistivity.vtk 和 r0_fwd.txt。详见[运行及绘图说明](TEM运行与查看反演结果.md)。
- 原程序会按扩展名整理工作目录中的文件。请使用 run.bat 建立独立目录，避免直接在工程目录执行 iag.exe。
- 大型反演耗时且内存占用高。查看以下历史结果无需启动计算。

## 保留的验证结果

| 内容 | 直接查看 | 复现脚本 |
|---|---|---|
| 均匀半空间，10、100、1000 Ω·m | [交互图](validation/halfspace-20261218/index.html) · [精度报告](validation/halfspace-20261218/均匀半空间验证.md) | [halfspace.ps1](validation/halfspace.ps1) |
| 两层、三层及均匀半空间网格加密 | [说明](validation/layered/README.md) · [误差汇总](validation/layered/grid-summary.csv) · [逐点值](validation/layered/grid-all/grid.csv) | [layered.ps1](validation/layered.ps1) |
| lowblock TEM 第 1～14 轮 | [原版与 C++ 对比](validation/TEM-14-20261218/iteration-comparison.csv) · [第 10 轮](validation/TEM-14-20261218/view/10/inversion.png) · [第 13 轮](validation/TEM-14-20261218/view/13/inversion.png) · [第 14 轮](validation/TEM-14-20261218/view/14/inversion.png) | [lowblock.ps1](validation/lowblock.ps1) |

以下是日后手动复现用的命令，在工程根目录用 PowerShell 执行。每个脚本单独使用，不会随构建或打开报告自动执行。

~~~powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\validation\halfspace.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\validation\layered.ps1
powershell -NoProfile -ExecutionPolicy Bypass -File .\validation\lowblock.ps1 -RunDirectory .\validation\TEM-14-20261218
~~~

半空间脚本复用基准网格，按原脚本在合成响应写完后结束自己启动的求解进程。层状脚本读取已保留的界面网格，在 MT 模式下比较一维解析解。

临时测试统一使用 `out/tests/`。上述脚本默认按测试名和时间戳创建目录，层状验证的结果位于对应目录的 `layered/run/`。Qt 检查程序按测试名分目录保存截图和任务。正式桌面任务仍在 `out/jobs/`，已归档的验证基准保留在 `validation/`。

lowblock.ps1 仅适用于均匀初值历史输入（末行 `0 0.5`）、相同网格和至少 14 轮完整输出。它复核各轮 RMS，输出相对历史 C++ 地下模型的逐单元相对 L₂，以及与归档 C++ 和 Fortran 的 RMS 差。以归档自身为输入时，模型列是自对照。原版与 C++ 的历史模型差异见 iteration-comparison.csv。

## 开发维护索引

从桌面端跟踪一次反演时，先看 `Window::start` 收集的参数，再看 `Runner::launch` 传给各进程的命令。各进程通过本次任务的 `case` 目录交换数据。数值模块的原始函数名、维度和源码位置见[函数迁移对照表](函数迁移对照表.md)。

| 要检查的行为 | 入口与数据流 |
|---|---|
| 模型编辑和导入 | [model.cpp](desktop/model.cpp) 校验并序列化模型。[legacy.cpp](desktop/legacy.cpp) 保留原始分区。[editor.cpp](desktop/editor.cpp) 和 [tables.cpp](desktop/tables.cpp) 处理测点、频率、地层及顶点表。 |
| 任务和项目 | [window.cpp](desktop/window.cpp) 管理界面状态，[project_ui.cpp](desktop/project_ui.cpp) 收集反演参数并打开历史结果。[runner.cpp](desktop/runner.cpp) 创建任务、启动进程及更新进度，[project.cpp](desktop/project.cpp) 保存和打包。 |
| 生成模型与嵌套网格 | [modelgen](contrib/modelgen/2D_model_generation.cpp) 生成参数化模型输入。[mesh](contrib/mesh/mesh_generation.cpp) 两次调用 Triangle。[mesh_info.cpp](src/mesh_info.cpp) 建立粗细单元映射。 |
| 独立正演与曲线 | [forward.cpp](src/forward.cpp) 调用 [MT_FW](src/F_mt2d_fw.cpp) 和 [postprocess](src/F_postprocess.cpp)。桌面端由 [data.cpp](desktop/data.cpp) 读取 CSV，[plot.cpp](desktop/plot.cpp) 和 [pseudosection.cpp](desktop/pseudosection.cpp) 显示曲线和拟断面。 |
| 初值及反演 | [I_inversion_preprocess.cpp](src/I_inversion_preprocess.cpp) 准备观测和初值。[main.cpp](src/main.cpp) 逐轮构造权重、计算 [Jacobian](src/I_sensitivity.cpp)、求解 [Gauss_Newton](src/I_inversion_equation.cpp)，再更新模型并正演。 |
| 反演图与提前停止 | [output.cpp](src/output.cpp) 写出单元数据。Qt 用 RMS 和每轮最后归档的 `time-iter.txt` 确认完整轮次。[绘图读取器](src/plot/data.cpp) 按该范围取数，[渲染器](src/plot/plot.cpp) 生成 SVG 和[离线预览](src/plot/viewer.html)。 |

修改默认轮数时要同时核对 [Qt 默认设置](desktop/runner.h) 和 [命令行默认设置](src/main.cpp)。Qt 显式传入 `--max-iterations`，而 `run.bat` 直接使用求解器默认值。更改每轮输出顺序或文件名时，请运行 [ProjectCheck](desktop/project_check.cpp) 检查手动停止、预览和打包恢复。

## 构建和版本

[函数迁移对照表](函数迁移对照表.md) · [CMake](CMakeLists.txt) · [运行依赖与许可](examples/licenses)

本机双击 build.cmd 可重新编译。构建使用 x86_64 MinGW-w64、CMake、Ninja、oneMKL LP64 头文件与 DLL，保留原有浮点编译选项。构建过程不会自动运行验证。运行时优先使用随程序提供的 examples 内 DLL。编译器不随便携包分发。

[绘图程序](src/plot) 单独构建为 CMake 目标 `plot`。HTML 模板编译进可执行文件。plot.exe 运行时不需要 MKL、MATLAB、Inkscape、Python、Node.js 或本地服务器。使用 `powershell -NoProfile -ExecutionPolicy Bypass -File .\validation\plot.ps1` 仅测试绘图，在 `out/tests/plot_时间戳/` 写入独立结果，不启动求解器。

本地 Git 主分支为 main。word-15、f90-30 为整理前的历史源码和脚本标签，clean-v1 为本次交付基线。查看差异可在工程根目录执行以下命令。

~~~powershell
git status
git log --oneline --decorate
git diff word-15 f90-30 -- src
git diff f90-30 clean-v1 -- src contrib
~~~

Git 记录源码、输入、构建配置、归档结果和脚本。可执行程序、DLL、编译工具、构建缓存、便携压缩包和新运行目录留在 Git 之外。单独克隆仓库时需要恢复本机工具和依赖，再运行 build.cmd。可从便携包复制 .tools/mkl-include 和 examples 的 DLL，或用 CMake 参数 MKL_INCLUDE_DIR、MKL_RUNTIME_DIR 指向同版本开发目录和运行库。可用 TS2D_TOOLS 指向含 mingw64、cmake、ninja 的原工具目录，或将相应命令加入 PATH。
