# Synthetic-only mechanism checks. These exercise random draws without assuming a seed.
param([string]$Destination = (Join-Path $PSScriptRoot ("io-"+(Get-Date -Format yyyyMMdd-HHmmss))))
$ErrorActionPreference='Stop'
$bin=Join-Path (Split-Path $PSScriptRoot -Parent) 'examples'
$root=(New-Item -ItemType Directory -Path $Destination).FullName
$previousThreads=$env:MKL_NUM_THREADS
try {
    $env:MKL_NUM_THREADS='1'
    foreach($noise in 0,1,2){
        $dir=(New-Item -ItemType Directory -Path (Join-Path $root "noise-$noise")).FullName
        Copy-Item "$PSScriptRoot\fixture\*.poly" $dir
        Push-Location $dir
        try {
            @('# frequencies','# number','2','# Hz','100 1000','# displacement','0')|Set-Content frequency.txt -Encoding ascii
            @('# test','# method','MT','# mode','TE','# phase','1','# observed','0','# noise',"$noise")|Set-Content inversion_settings.txt -Encoding ascii
            'small'| & "$bin\mesh.exe" > mesh.log
            if($LASTEXITCODE){throw "Mesh error"}
            & "$bin\iag.exe" > iag.log
            if($LASTEXITCODE){throw "Inversion error"}
            & "$bin\check_results.exe" .
            if($LASTEXITCODE){throw "Output error"}
            $data=Get-Content input/r0_obs.txt
            if(!$noise){$clean=$data;continue}
            for($i=1;$i -le 4;$i++){
                $x=$data[$i].Trim() -split '\s+'
                $y=$clean[$i].Trim() -split '\s+'
                $a=[double]$x[0]/[double]$y[0]
                $b=[double]$x[1]/[double]$y[1]
                if($noise -eq 1 -and [Math]::Abs($a-$b) -gt 1e-12){throw 'NGRNS scale mismatch'}
                if($noise -eq 2 -and [Math]::Abs($b-(2-2*($a-1)/[double][single]0.05)) -gt 1e-11){throw 'Random noise second transform mismatch'}
            }
            Write-Output "PASS noise $noise"
        } finally { Pop-Location }
    }
    $dir=(New-Item -ItemType Directory -Path (Join-Path $root 'wrong-count')).FullName
    Copy-Item "$root\noise-0\input\*.poly","$root\noise-0\input\*.ele","$root\noise-0\input\*.node","$root\noise-0\input\*.neigh","$root\noise-0\input\frequency.txt" $dir
    Push-Location $dir
    try {
        @('# test','# method','MT','# mode','TE','# phase','1','# observed','1','# noise','0')|Set-Content inversion_settings.txt -Encoding ascii
        '3'|Set-Content observed_data.txt -Encoding ascii
        & "$bin\iag.exe" > iag.log 2> expected-error.log
        if(!$LASTEXITCODE -or !(Select-String 'Number of observation is wrong' iag.log -Quiet)){throw 'Expected bad count rejection'}
        Write-Output 'PASS observation count rejection'
    } finally {Pop-Location}
} finally {$env:MKL_NUM_THREADS=$previousThreads}
