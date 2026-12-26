# Reuse the archived mesh, launch the release binary only in new case folders.
param([string]$Destination=(Join-Path $PSScriptRoot ('..\out\tests\halfspace_'+(Get-Date -Format yyyyMMdd_HHmmss_fff))))
$ErrorActionPreference='Stop'
$inputDir=Join-Path $PSScriptRoot 'TEM-14-20261218\input'
$bin=Join-Path (Split-Path $PSScriptRoot -Parent) 'examples'
$exe=Join-Path $bin 'iag.exe'
$root=(New-Item -ItemType Directory -Path $Destination).FullName
$names='inversion.node','inversion.ele','inversion.neigh','forward.node','forward.ele','frequency.txt','inversion_settings.txt','model_attribute.poly','model_refinement.poly','lowblock.poly'
$files=foreach($n in $names){
    $path=Join-Path $inputDir $n
    if($n -match '\.(poly|txt)$' -and (Get-FileHash $path).Hash -ne (Get-FileHash (Join-Path $bin $n)).Hash){throw "Inputs changed: $n"}
    $path
}
Get-FileHash -LiteralPath ($files+@($exe)) | Export-Csv "$root\baseline.csv" -NoTypeInformation -Encoding UTF8
foreach($rho in 100,10,1000){
    $dir=(New-Item -ItemType Directory -Path "$root\rho-$rho").FullName
    Copy-Item -LiteralPath $files -Destination $dir
    $file="$dir\model_attribute.poly"
    $s=[IO.File]::ReadAllText($file)
    $rx=[regex]'(?m)^([124][ \t]+)\d+(?=[ \t]+0[ \t]+1[ \t]*\r?$)'
    if($rx.Matches($s).Count -ne 3){throw 'Unexpected region assignments'}
    [IO.File]::WriteAllText($file,$rx.Replace($s,{param($m) $m.Groups[1].Value+[string]$rho}),[Text.Encoding]::ASCII)
    $p=Start-Process -FilePath $exe -WorkingDirectory $dir -WindowStyle Hidden -PassThru -RedirectStandardOutput "$dir\iag.log" -RedirectStandardError "$dir\iag.err"
    $timer=[Diagnostics.Stopwatch]::StartNew()
    # The program closes the synthetic output before moving it into input.
    $response="$dir\input\r0_obs.txt"
    try {
        while(!(Test-Path -LiteralPath $response)){
            if($p.HasExited){throw "iag stopped early in $dir"}
            if($timer.Elapsed.TotalMinutes -gt 10){throw 'Forward run timed out'}
            Start-Sleep -Milliseconds 100
        }
    } finally {
        if(!$p.HasExited){$p.Kill()}
        $p.WaitForExit()
        $p.Dispose()
    }
    $rows=[IO.File]::ReadAllLines($response)
    if($rows.Count -ne 1219 -or $rows[0].Trim() -ne 'number 1218'){throw 'Incomplete response'}
    Write-Output "$rho ohm m, $($timer.Elapsed.TotalSeconds) s, first and last responses"
    $rows[1],$rows[-1]
}
& "$PSScriptRoot\halfspace-stats.ps1" -Root $root
