# TS2DInver · Windows x64

当前为 C++17 迁移版，默认算例 lowblock，MT、TEM、合成数据、视电阻率与相位联合反演、无噪声、关闭位移电流。程序上限为 30 轮，λ 衰减乘 0.7。默认采用一维 Bostick 初始模型（`1 0.5`）。要复现均匀初值的 14 轮历史基准，请将 [inversion_settings.txt](examples/inversion_settings.txt) 末行改为 `0 0.5`。

## 运行与查看

双击 [examples/run.bat](examples/run.bat)。每次在 examples 下创建独立的 run_数字_数字 目录，依次启动 mesh.exe 与 iag.exe。Triangle 和所需运行库随本地程序提供。直接使用程序无需 Python、Linux、Intel Fortran 或编译器。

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

半空间脚本复用基准网格，按原脚本在合成响应写完后结束自己启动的求解进程。层状脚本读取已保留的界面网格，在 MT 模式下比较一维解析解。两项均写入带时间戳的新目录。

lowblock.ps1 仅适用于均匀初值历史输入（末行 `0 0.5`）、相同网格和至少 14 轮完整输出。它复核各轮 RMS，输出相对历史 C++ 地下模型的逐单元相对 L₂，以及与归档 C++ 和 Fortran 的 RMS 差。以归档自身为输入时，模型列是自对照。原版与 C++ 的历史模型差异见 iteration-comparison.csv。

## 构建和版本

[函数迁移对照表](函数迁移对照表.md) · [CMake](CMakeLists.txt) · [运行依赖与许可](examples/licenses)

本机双击 build.cmd 可重新编译。构建使用 x86_64 MinGW-w64、CMake、Ninja、oneMKL LP64 头文件与 DLL，保留原有浮点编译选项。构建过程不会自动运行验证。运行时优先使用随程序提供的 examples 内 DLL。编译器不随便携包分发。

[绘图程序](src/plot) 单独构建为 CMake 目标 `plot`。HTML 模板编译进可执行文件。plot.exe 运行时不需要 MKL、MATLAB、Inkscape、Python、Node.js 或本地服务器。使用 `powershell -NoProfile -ExecutionPolicy Bypass -File .\validation\plot.ps1` 仅测试绘图，在 build-plot 下写入独立结果，不启动求解器。

本地 Git 主分支为 main。word-15、f90-30 为整理前的历史源码和脚本标签，clean-v1 为本次交付基线。查看差异可在工程根目录执行以下命令。

~~~powershell
git status
git log --oneline --decorate
git diff word-15 f90-30 -- src
git diff f90-30 clean-v1 -- src contrib
~~~

Git 记录源码、输入、构建配置、归档结果和脚本。可执行程序、DLL、编译工具、构建缓存、便携压缩包和新运行目录留在 Git 之外。单独克隆仓库时需要恢复本机工具和依赖，再运行 build.cmd。可从便携包复制 .tools/mkl-include 和 examples 的 DLL，或用 CMake 参数 MKL_INCLUDE_DIR、MKL_RUNTIME_DIR 指向同版本开发目录和运行库。可用 TS2D_TOOLS 指向含 mingw64、cmake、ninja 的原工具目录，或将相应命令加入 PATH。
