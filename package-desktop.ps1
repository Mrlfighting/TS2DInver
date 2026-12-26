# Build the desktop target only. Use the existing solver binaries without relinking.
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
& "$root\build-gui.cmd" --target TS2DInver
if ($LASTEXITCODE -ne 0) { throw "Desktop build failed" }
$tools = if ($env:TS2D_TOOLS) { $env:TS2D_TOOLS } else { "$root\.tools" }
$qt = if ($env:TS2D_QT) { $env:TS2D_QT } else { "$tools\6.8.3\mingw_64" }
$gnu = if ($env:TS2D_QT_MINGW) { $env:TS2D_QT_MINGW } else { "$tools\Tools\mingw1310_64" }
$source = "$root\out\desktop"
$dest = "$root\out\release\TS2DInver-" + (Get-Date -Format 'yyyyMMdd-HHmmss-fff')
New-Item -ItemType Directory -Path $dest | Out-Null
foreach ($dir in 'platforms','examples','examples\models\lowblock','licenses') {
    New-Item -ItemType Directory -Path "$dest\$dir" | Out-Null
}
foreach ($name in 'TS2DInver.exe','qt.conf','Qt6Core.dll','Qt6Gui.dll','Qt6Widgets.dll',
                  'libgcc_s_seh-1.dll','libstdc++-6.dll','libwinpthread-1.dll','platforms\qwindows.dll','platforms\qoffscreen.dll') {
    Copy-Item -LiteralPath "$source\$name" -Destination "$dest\$name"
}
foreach ($name in 'modelgen','mesh','triangle','forward','iag','plot') {
    Copy-Item -LiteralPath "$root\examples\$name.exe" -Destination "$dest\examples"
}
foreach ($name in '2D_model.txt','f.poly') {
    Copy-Item -LiteralPath "$root\examples\models\lowblock\$name" -Destination "$dest\examples\models\lowblock"
}
Copy-Item -Path "$root\examples\mkl*.dll" -Destination "$dest\examples"
Copy-Item -LiteralPath "$root\examples\libiomp5md.dll","$root\examples\libwinpthread-1.dll" -Destination "$dest\examples"
Copy-Item -LiteralPath "$root\examples\licenses" -Recurse -Destination "$dest\examples"
Copy-Item -LiteralPath "$gnu\licenses\gcc\COPYING3","$gnu\licenses\gcc\COPYING.RUNTIME","$gnu\licenses\gcc\COPYING3.LIB" -Destination "$dest\licenses"
Copy-Item -LiteralPath "$gnu\licenses\winpthreads\COPYING" -Destination "$dest\licenses\qt-mingw-winpthreads.txt"
Copy-Item -Path "$qt\sbom\qtbase-*.spdx" -Destination "$dest\licenses"
$lgpl = Get-ChildItem -Path "$tools\cmake\cmake\data\share\cmake-*\Licenses\LGPLv3.txt" | Select-Object -First 1
if (!$lgpl) { throw "Missing LGPLv3.txt under the local CMake installation" }
Copy-Item -LiteralPath $lgpl.FullName -Destination "$dest\licenses"
Copy-Item -LiteralPath "$root\desktop\USAGE.md" -Destination "$dest\README.md"
$before = $env:QT_QPA_PLATFORM
$oldPath = $env:PATH
try {
    $env:QT_QPA_PLATFORM = 'offscreen'
    $env:PATH = "$env:SystemRoot\System32;$env:SystemRoot"
    $test = Start-Process -FilePath "$dest\TS2DInver.exe" -ArgumentList '--smoke-test' -WorkingDirectory $dest -Wait -PassThru -WindowStyle Hidden
    if ($test.ExitCode -ne 0) { throw "Portable application check failed ($($test.ExitCode))" }
} finally {
    $env:QT_QPA_PLATFORM = $before
    $env:PATH = $oldPath
}
Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Compression.ZipFile]::CreateFromDirectory($dest, "$dest.zip", [System.IO.Compression.CompressionLevel]::Fastest, $true)
Write-Output "$dest.zip"
