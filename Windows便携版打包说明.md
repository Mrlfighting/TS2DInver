# TS2DInver Windows x64 便携版

## 在本机打包

1. 保存项目，关闭正在使用本工程的 TS2DInver 窗口，等待正在执行的求解任务结束。编译器要重新写入可执行文件。
2. 在工程根目录运行 `git status -sb`，确认当前代码是要发布的版本。打包脚本使用磁盘上的文件，包含未提交的本地修改，不会自动切换分支、提交或推送。
3. 在工程根目录双击 [pack-win64.cmd](pack-win64.cmd)。也可以在 PowerShell 中执行以下命令，工程位置不同时请替换第一行的路径。

~~~powershell
Set-Location -LiteralPath 'E:\TS2DInver'
.\pack-win64.cmd --no-pause
if ($LASTEXITCODE -ne 0) { throw '打包失败，请检查上方输出' }
~~~

4. 等待最后打印 ZIP 路径和 SHA256。命令行中较早出现的 `Ready: ...TS2DInver.exe` 只表示界面已编译完成。失败时不要分发本次的中间产物。
5. 在 `out\release\` 找到同一时间戳的 `TS2DInver-年月日-时分秒-毫秒.zip` 和 `.zip.sha256`。分发软件只需 ZIP，校验文件可一起发送。重复打包会生成新文件。

将 `pack-win64.cmd` 和 [pack-win64.ps1](pack-win64.ps1) 与本说明一起保留在工程根目录。脚本根据自身位置定位工程，始终将便携版文件夹、ZIP 和校验文件写入 `out\release\`。该输出目录由 Git 忽略。双击运行时，命令窗口会在结束后等待按键，使用 `--no-pause` 可跳过等待。

### 脚本做了什么

- 运行 `build.cmd -DTS2D_MODEL_ONLY=OFF` 构建建模、剖分、正演、反演和绘图程序。
- 调用工程自带的 `package-desktop.ps1` 构建 Qt，复制运行库、参数模板、说明和许可文件，使用离屏模式检查界面，然后压缩。
- 将三个批处理入口、手写 `lowblock.poly` 和四份配套参数补充进包，核对内容并写出 SHA-256。它们来自本机 `examples`，发布前请确认参数适合分发。手写算例使用的初值开关和权重在 `inversion_settings.txt` 末行。

完整打包需要开发机上的 `.tools` 工具链、Qt 6.8.3 及匹配的 MinGW、MKL 头文件、`examples` 下的 MKL / OpenMP DLL 和许可文件。仅克隆 Git 仓库无法恢复全部本地依赖。

### 仅制作基础桌面包

若只需默认参数模板，可在已配置工具链的工程根目录执行以下命令。此方式不额外收录手写算例和批处理入口。

~~~powershell
.\build.cmd -DTS2D_MODEL_ONLY=OFF
if ($LASTEXITCODE -ne 0) { throw '计算程序构建失败' }
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\package-desktop.ps1
if ($LASTEXITCODE -ne 0) { throw '桌面打包失败' }
~~~

## 在另一台电脑运行

1. 将 ZIP 复制到 Windows x64 电脑，选择“全部解压”，放到有写权限的本地目录，例如 `D:\TS2DInver\`。不要在压缩包内启动，也不要只复制主程序。
2. 保留 `examples`、`platforms`、`licenses`、`qt.conf` 和所有 DLL 的相对位置。双击解压后的 `TS2DInver.exe`。操作说明见同目录的 `README.md`。
3. 默认模板可直接试用。要用手写模型，打开 `examples\lowblock.poly`，保留旧分区，开始反演时核对 Bostick、权重和轮数。先用 1 轮检查运行和绘图，再按需要运行完整轮数。
4. 在解压后的程序根目录也可用 PowerShell 调用 `.\examples\run.bat --forward-only`。手写模型剖分示例为 `.\examples\run.bat .\examples\lowblock.poly --mesh-only`。
5. 软件包不带个人项目和计算记录。需要转移项目时，在原电脑选择“项目 → 打包项目”，在目标电脑选择“项目 → 导入项目包”。

Qt 及数值运行库随包提供。离线结果页面使用浏览器查看，无需在目标电脑安装开发工具或 MATLAB。
