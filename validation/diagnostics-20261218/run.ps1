param([string]$Task='jac',[string]$Work=$Task,[string[]]$Arguments=@())
$ErrorActionPreference='Stop'
$proj=(Resolve-Path "$PSScriptRoot\..\..").Path
$env:PATH="$proj\.tools\mingw64\bin;$proj\examples;$env:PATH"
Set-Location $PSScriptRoot
$exe="$PSScriptRoot\$Task.exe"
& "$proj\.tools\mingw64\bin\g++.exe" -O3 -DNDEBUG -std=gnu++17 -fno-fast-math -ffp-contract=off -fno-associative-math -static-libgcc -static-libstdc++ "-I$proj\src" "-I$proj\.tools\mkl-include\mkl_include-2023.1.0.data\data\Library\include" "$Task.cpp" "$proj\build\libiag_core.a" "$proj\examples\mkl_rt.2.dll" -o $exe
if($LASTEXITCODE){throw 'compile failed'}
$dest=(New-Item -ItemType Directory -Path $Work).FullName
if($Task -in 'jac','fd','tangent','predict'){
  foreach($file in 'frequency.txt','model_attribute.poly','forward.node','forward.ele','inversion.node','inversion.ele','inversion.neigh'){
    Copy-Item "..\TEM-14-20261218\input\$file" $dest
  }
}
Set-Location $dest
New-Item -ItemType File -Path isolate.marker | Out-Null
& $exe @Arguments > run.log
if($LASTEXITCODE){throw "$Task failed"}
