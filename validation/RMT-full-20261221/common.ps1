# Rescore each selected historical model against current synthetic data; no optimizer changes.
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$p=(Resolve-Path '..\..').Path
$d=New-Item -ItemType Directory -Path "$PSScriptRoot\common"
$env:PATH="$p\.tools\mingw64\bin;$p\examples;$env:PATH"
$exe="$d\compare.exe"
$driver=[IO.File]::ReadAllText("$PSScriptRoot\..\benchmarks-20261221\benchmark.cpp")
if(!$driver.Contains('for(int t:{0,10,13,14})')){throw 'Unexpected validation driver'}
[IO.File]::WriteAllText("$d\compare.cpp",$driver.Replace('for(int t:{0,10,13,14})','for(int t=1;t<=15;t++)').Replace('../diagnostics-20261218/','../../diagnostics-20261218/'))
& "$p\.tools\mingw64\bin\g++.exe" -O3 -DNDEBUG -std=gnu++17 -fno-fast-math -ffp-contract=off -fno-associative-math -static-libgcc -static-libstdc++ "-I$p\src" "-I$p\.tools\mkl-include\mkl_include-2023.1.0.data\data\Library\include" "$d\compare.cpp" "$p\build\libiag_core.a" "$p\examples\mkl_rt.2.dll" -o $exe
if($LASTEXITCODE){throw 'compile failed'}
Copy-Item "$p\examples\*.dll" -Destination $d
foreach($key in 'block','high2','complex'){
 $root=Split-Path (Split-Path (Import-Csv "$PSScriptRoot\$key\hashes.csv")[0].Path)
 $a=Get-Content "$root\output\RMS.txt" |Select-Object -Skip 2| ForEach-Object {$z=$_.Trim() -split '\s+'; [pscustomobject]@{step=[int]$z[0];score=[double]$z[1]}} |Where-Object {$_.step -ge 1 -and $_.step -le 15}|Sort-Object score,step|Select-Object -First 1
 $t=$a.step
 $work=(New-Item -ItemType Directory -Path "$d\$key").FullName
 New-Item -ItemType Directory -Path "$work\reference" |Out-Null
 New-Item -ItemType File -Path "$work\reference\isolate.marker" |Out-Null
 foreach($f in 'inversion.ele','inversion.node','inversion.neigh','forward.node','forward.ele','model_attribute.poly','inversion_settings.txt','frequency.txt'){
  Copy-Item -LiteralPath "$root\input\$f" -Destination $work
 }
 Copy-Item "$root\$t\r0_fwd.txt" "$work\reference\$t.txt"
 Copy-Item "$root\$t\output_resistivity.vtk" "$work\reference\$t.vtk"
 Push-Location $work
 try {& $exe > bench.log
    if($LASTEXITCODE){throw "$key stopped"}
 } finally {Pop-Location}
}
