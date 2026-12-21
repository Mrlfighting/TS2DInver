# 二维 MT / RMT 反演 · Windows x64

## 运行已有程序

打开 [examples](examples)，双击 [run.bat](examples/run.bat)。保留该目录中的 EXE、DLL、模型及参数文件。运行时无需 Linux、WSL、Intel Fortran、Python、Anaconda 或 C++ 编译器。

默认模型是 `lowblock.poly`。批处理每次新建 `examples/run_数字_数字`，只复制本次输入，在该工作副本中先运行 `mesh.exe`，再运行 `iag.exe`。最后一行会显示结果位置。批处理无参数双击时会等待按键再关闭。若改用其他模型，可在 examples 的 PowerShell 窗口运行 `.\run.bat 模型文件名`，例如 `.\run.bat lowblock`。传入同目录中的模型基名，不含空格。模型名及路径请避免命令行特殊字符。

**不要在存放其他材料的目录中直接运行 iag.exe。** 原主流程按扩展名将当前目录内的输入和结果移入子目录，并对部分文件采用追加写入。需要手动分步运行时，先建立空工作副本，复制所需输入，在该副本内用完整路径启动 mesh.exe 并输入模型基名，完成后再启动 iag.exe。网格程序从自身所在目录调用 triangle.exe。

大网格计算会长时间占用 CPU 和内存。默认算例有 17,764 个反演单元，单个稠密模型矩阵约 2.35 GiB，Cm 与方程矩阵同时存在，另有灵敏度和工作区。一次运行一个大型算例。调用 MKL 求解期间控制台可能暂时没有输出，以编号目录中的响应文件和 RMS.txt 判断进度。时间文件记录进程 CPU 累计时间，多线程时可能大于实际等待时间。

## 输入与输出

| 文件 | 约定 |
|---|---|
| lowblock.poly | Triangle 的几何模型，地表测点标记 99，配套差分点标记 999 |
| model_refinement.poly | 区域细化参数，保留区域顺序 |
| model_attribute.poly | 区域编号、电阻率、介电参数、磁导参数 |
| frequency.txt | 频率数量、频率列表、位移电流开关 0 或 1 |
| inversion_settings.txt | 按原行序读取 MT/RMT、TE/TM/TEM、是否含相位、数据来源及噪声模式 |
| observed_data.txt | 选择实测输入时提供，首行仅为记录数，后续每行视电阻率或视电阻率和相位（度） |

保留原参数文件的注释行及行序。解析器按原 READ 顺序跳过对应记录，缺行会影响读取。TEM 为 TE 和 TM 联合反演，先全部 TE 再全部 TM，各块按频率优先、测点次之排列。记录数为频率数乘测点数，TEM 再乘 2。含相位时同一行增加相位列，记录数不翻倍。合成输出 `r0_obs.txt` 的首行带 number 标签，不能将其不加处理地当成实测输入。

默认配置为 MT、TEM、含相位、合成观测、无噪声、关闭位移电流。29 个频率、21 个测点，TE 和 TM 各 609 条，共 1,218 条观测。配置末尾的 Bostick 选项在原读取过程中没有被读取，本版保持原行为。均匀初始模型取观测视电阻率的算术平均值，并保留原高阻阈值条件。

- `input/` 存放输入、正反演网格、建模 DAT 和合成观测（如适用）。
- `1/` 至 `30/` 存放各轮的 `r0_fwd.txt`、`output_resistivity.vtk`、三个反演 DAT 和 `time-iter.txt`。第一轮目录还包含两份网格 VTK。
- `output/RMS.txt` 和 `output/time.txt` 存放完成后的 RMS 历史、初始电阻率、初始 λ 和 CPU 时间。运行期间它们在工作副本根目录。
- [DrawRes.m](DrawRes.m) 为原脚本。如使用 MATLAB，将 input 下三个正演 DAT 和选定轮次的三个反演 DAT 放在同一个单独绘图目录运行脚本。该脚本不参与反演。

## 算法版本

主工程采用方案 B，与 [本次运行的 Fortran 源码](E:/2DMTRMT_inversion/src) 对齐。保留 30 轮上限。首轮 Jacobian 最大奇异值覆盖 λ 初值 10，每轮求解后若 λ 大于原默认实数 0.01，则乘原默认实数 0.7。绘图范围为 −1000 < x < 1000 且 y > −1000。TEM 灵敏度独立使用 −1100 < x < 1100 且 y > −1500。程序按原流程输出各轮，不根据 RMS 自动选轮。

[Word 版目录](versions/Word-15) 保留 15 轮源码、原程序、输入和工具链。使用 [Word 版 run.bat](versions/Word-15/examples/run.bat) 运行该版。[迁移对照表](versions/Word-15/函数迁移对照表.md)、[旧版精度验证报告](versions/Word-15/精度验证报告.md) 和 [三方复核](versions/Word-15/三方复核与原版精度对比.md) 均记录调整前的 Word 版。

## 重新构建

仅开发和重新编译时需要工具链。本机工程根目录下运行 `.\build.cmd`。不要在正在运行求解程序时重新链接相同的 EXE。

- `.tools/mingw64` 使用 WinLibs GCC 14.2.0、x86_64-w64-mingw32、UCRT、POSIX 线程、配套 CMake 和 Ninja。脚本只在当前进程内设 PATH，未替换原 32 位 MinGW。
- MKL LP64 使用 Intel 2023.1 Windows x64 运行库。默认构建时从 `D:/SoftwareInstallation/Anaconda/Library/bin` 复制，运行时从 EXE 同目录加载。头文件从工程内的 mkl-include 2023.1.0 读取。其他机器构建时可传入 `-DMKL_INCLUDE_DIR=...` 和 `-DMKL_RUNTIME_DIR=...`。迁移构建目录时重新配置 CMake 缓存。
- CMake 在 build 内生成适配 Windows LLP64 的 Triangle 编译副本，保持指针标签和地址对齐使用的无符号整数为 64 位。原始 C 文件不改。编译使用 NO_TIMER、ANSI_DECLARATORS，原两组剖分开关不变。
- 第三方声明见 [licenses](examples/licenses) 和 [Triangle 原文件](contrib/triangle/triangle.c)。本工程供本机使用，分发前核对各组件条款。
- [原输入与源码哈希](validation/source-files.csv) 和 [方案 B 二进制哈希](validation/windows-binaries-f90.csv) 记录本轮测试所用版本。重新编译后 EXE 哈希可能变化。

## 验证

[方案 B 两轮对比](validation/F90-TEM-20261218) 使用原版 TEM 输入，仅作短程核对。新版默认输入已与原 TEM 算例对齐。详见 [运行与查看反演结果](TEM运行与查看反演结果.md)。`validation/lowblock` 为 Word 版 15 轮历史结果，保留原版比较器的用法如下。

```powershell
.\versions\Word-15\examples\check_results.exe .\validation\lowblock
```

方案 B 的完整结果比较器要求两个目录都含 input、1 至 30 及 output。仅在已有完整且同配置的结果时使用。将示例的新结果路径改为实际路径。

```powershell
.\examples\check_results.exe "D:\新版完整TEM结果" "E:\2DMTRMT_inversion\examples"
```

程序检查网格整数编号、文件结构、有限性及轮次，并报告逐文件最大绝对误差、最大非零参考相对误差、零参考差异数和相对二范数。比较器不设跨版本验收阈值。
