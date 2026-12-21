param([string]$Set='all')
$ErrorActionPreference='Stop'
Set-Location $PSScriptRoot
$p=(Resolve-Path '..\..').Path
$env:PATH="$p\.tools\mingw64\bin;$p\examples;$env:PATH"
$exe="$PSScriptRoot\bench-$Set.exe"
& "$p\.tools\mingw64\bin\g++.exe" -O3 -DNDEBUG -std=gnu++17 -fno-fast-math -ffp-contract=off -fno-associative-math -static-libgcc -static-libstdc++ "-I$p\src" "-I$p\.tools\mkl-include\mkl_include-2023.1.0.data\data\Library\include" benchmark.cpp "$p\build\libiag_core.a" "$p\examples\mkl_rt.2.dll" -o $exe
if($LASTEXITCODE){throw 'compile failed'}
Get-ChildItem "$p\examples" -Filter '*.dll' -File |ForEach-Object {
 if(!(Test-Path -LiteralPath (Join-Path $PSScriptRoot $_.Name))){ Copy-Item -LiteralPath $_.FullName -Destination $PSScriptRoot }
}
$r='E:\RMT_res\2DMTRMT_inversion-6\examples'
$cases=[ordered]@{'MT-TEM'='E:\2DMTRMT_inversion\examples';'MT-TE'='E:\2DMTRMT_jac\examples';'block'="$r\something\block\block2";'high2'="$r\high2";'high3'="$r\high3-z";'high3jd'="$r\high3-jd3-z";'complex'="$r\complex2-z";'c2'="$r\c2"}
foreach($key in $cases.Keys){
 if($Set -notin 'mt','rmt','all' -and $key -ne $Set){continue}
 if($Set -eq 'mt' -and $key -notlike 'MT-*'){continue}
 if($Set -eq 'rmt' -and $key -like 'MT-*'){continue}
 $root=$cases[$key]
 $work=(New-Item -ItemType Directory -Path "$PSScriptRoot\$key").FullName
 New-Item -ItemType Directory -Path "$work\reference" |Out-Null
 New-Item -ItemType File -Path "$work\reference\isolate.marker" |Out-Null
 $files=foreach($f in 'inversion.node','inversion.ele','inversion.neigh','forward.node','forward.ele','model_attribute.poly','inversion_settings.txt','frequency.txt'){
  Copy-Item -LiteralPath "$root\input\$f" -Destination $work
  "$root\input\$f"
 }
 Copy-Item "$root\input\r0_obs.txt" "$work\reference\0.txt"
 $files+="$root\input\r0_obs.txt"
 foreach($t in 10,13,14){
   if(!(Test-Path "$root\$t\r0_fwd.txt")){continue}
   Copy-Item "$root\$t\r0_fwd.txt" "$work\reference\$t.txt"
   Copy-Item "$root\$t\output_resistivity.vtk" "$work\reference\$t.vtk"
   $files+=@("$root\$t\r0_fwd.txt","$root\$t\output_resistivity.vtk")
 }
 Get-FileHash -LiteralPath ($files+@("$p\build\libiag_core.a"))|Export-Csv "$work\origins.csv" -NoTypeInformation -Encoding UTF8
 Push-Location $work
 try {& $exe > bench.log
    if($LASTEXITCODE){Write-Warning "$key stopped"}
 } finally {Pop-Location}
}
