# TS2DInver · Windows x64

当前为 C++17 迁移版，默认算例 lowblock，MT、TEM、合成数据、视电阻率与相位联合反演、无噪声、关闭位移电流。程序上限为 30 轮，λ 衰减乘 0.7。保留的历史基准止于第 14 轮。

## 用简单参数生成模型

双击 [generate.bat](examples/generate.bat) 使用默认模板，只生成文件。新电脑先运行 [build-model.cmd](build-model.cmd)，配套构建 modelgen、mesh 和 triangle，需要 MinGW-w64、CMake 和 Ninja，无需 MKL。

自定义模型时，复制 [lowblock 参数模板](examples/models/lowblock)，编辑以下两份文件，将整个参数文件夹拖到 generate.bat 上。

- [2D_model.txt](examples/models/lowblock/2D_model.txt) 设置地形、测点、地层和异常体。长度用 m，地下 z 为负，电阻率用 Ω·m。`LINE 21 -1000 100 0` 表示从 x = −1000 m 开始，间距 100 m，地表高程为 0，共 21 个测点。也可写测点数，再逐行填 `编号 x z`。
- 单层填背景电阻率。多层从上到下逐行填 `编号 电阻率 厚度`，末层厚度填 0。无异常体时数量填 0。多个异常体先列类型码，再为每个体写 `编号 电阻率` 和几何参数。圆形用 1，填 `中心x 中心z 半径`。椭圆用 2，填 `中心x 中心z 半轴a 半轴b 逆时针旋转角度`。凸多边形用顶点数，依次填 `编号 x z`，不重复首点。
- [f.poly](examples/models/lowblock/f.poly) 设置频率数、频率列表（Hz）和位移电流开关。默认 0 对应 MT，1 对应 RMT。需要自定义模式时可在参数目录放入 [inversion_settings.txt](examples/inversion_settings.txt)，位移电流仍由 f.poly 控制。

每次在 `examples/generated/` 新建一个目录，输出 `2D_model.poly`、`model_attribute.poly`、`model_refinement.poly`、`frequency.txt` 和 `inversion_settings.txt`。首轮按模型文件末尾的区域面积剖分，第二轮使用同一套区域编号和一份加密文件。MT / AMT 关闭位移电流时默认在测点附近自适应加密。自备分区加密文件会关闭自动局部加密。生成模型的空气编号为 1，原手工模型为 3，不能直接混用分区表。

只检查网格时，在项目根目录运行以下命令，将目录名换成实际生成的目录。**去掉 `--mesh-only` 或直接把输出目录拖到 run.bat 上会启动反演。**

```powershell
.\examples\run.bat ".\examples\generated\实际目录名" --mesh-only
```

平地 MT / AMT 正演已在最高 10,000 Hz 的算例中验证。二维异常体仅做过跨网格比较，起伏地形 TM 和高频 RMT 需另行验证。

## 运行与查看

双击 [examples/run.bat](examples/run.bat)。每次在 examples 下创建独立的 run_数字_数字 目录，依次启动 mesh.exe 与 iag.exe。Triangle 和所需运行库随本地程序提供。直接使用程序无需 Python、Linux、Intel Fortran 或编译器。

- 完成后查看运行目录中的 output/RMS.txt，运行中查看 RMS.txt。
- 每轮的编号目录包含 output_resistivity.vtk 和 r0_fwd.txt。用 ParaView 打开 VTK，或按 [运行及绘图说明](TEM运行与查看反演结果.md) 使用 MATLAB。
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

lowblock 脚本只读取已有结果。将最后一行的路径替换为新生成的 examples 下的运行目录即可比较新旧结果。脚本要求默认输入、相同网格和至少 14 轮完整输出，复核各轮 RMS，输出相对历史 C++ 地下模型的逐单元相对 L₂，以及与归档 C++ 和 Fortran 的 RMS 差。以归档自身为输入时，模型列是自对照。原版与 C++ 的历史模型差异见 iteration-comparison.csv。

## 构建和版本

[函数迁移对照表](函数迁移对照表.md) · [CMake](CMakeLists.txt) · [运行依赖与许可](examples/licenses)

本机双击 build.cmd 可重新编译。构建使用 x86_64 MinGW-w64、CMake、Ninja、oneMKL LP64 头文件与 DLL，保留原有浮点编译选项。构建过程不会自动运行验证。运行时优先使用随程序提供的 examples 内 DLL。编译器不随便携包分发。

本地 Git 主分支为 main。word-15、f90-30 为整理前的历史源码和脚本标签，clean-v1 为本次交付基线。查看差异可在工程根目录执行以下命令。

~~~powershell
git status
git log --oneline --decorate
git diff word-15 f90-30 -- src
git diff f90-30 clean-v1 -- src contrib
~~~

Git 记录源码、输入、构建配置、三组验证结果和脚本。可执行程序、DLL、编译工具、构建缓存、便携压缩包和新运行目录留在 Git 之外。单独克隆仓库时需要恢复本机工具和依赖，再运行 build.cmd。可从便携包复制 .tools/mkl-include 和 examples 的 DLL，或用 CMake 参数 MKL_INCLUDE_DIR、MKL_RUNTIME_DIR 指向同版本开发目录和运行库。可用 TS2D_TOOLS 指向含 mingw64、cmake、ninja 的原工具目录，或将相应命令加入 PATH。
