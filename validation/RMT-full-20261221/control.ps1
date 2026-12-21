# Read back each selected Windows VTK and independently recompute all responses.
$ErrorActionPreference='Stop'
Set-Location -LiteralPath $PSScriptRoot
$exe=(Resolve-Path 'common\compare.exe').Path
foreach($key in 'block','high2','complex'){
    $root=Join-Path $PSScriptRoot $key
    $log=if(Test-Path "$root\output\RMS.txt"){"$root\output\RMS.txt"}else{"$root\RMS.txt"}
    $r=@(Get-Content $log|Select-Object -Skip 2 -First 15|ForEach-Object {
        $z=$_.Trim() -split '\s+'
        [pscustomobject]@{step=[int]$z[0];score=[double]$z[1]}
    })
    if($r.Length -ne 15){throw 'need 15 results'}
    $t=($r|Sort-Object score,step|Select-Object -First 1).step
    $work=(New-Item -ItemType Directory -Path "$PSScriptRoot\common\cpp-$key").FullName
    New-Item -ItemType Directory -Path "$work\reference"|Out-Null
    New-Item -ItemType File -Path "$work\reference\isolate.marker"|Out-Null
    foreach($file in 'inversion.ele','inversion.node','inversion.neigh','forward.node','forward.ele','model_attribute.poly','inversion_settings.txt','frequency.txt'){
        Copy-Item -LiteralPath "$root\input\$file" -Destination $work
    }
    Copy-Item "$root\$t\r0_fwd.txt" "$work\reference\$t.txt"
    Copy-Item "$root\$t\output_resistivity.vtk" "$work\reference\$t.vtk"
    Push-Location $work
    try {& $exe > bench.log
        if($LASTEXITCODE){throw "$key stopped"}
    } finally {Pop-Location}
}
