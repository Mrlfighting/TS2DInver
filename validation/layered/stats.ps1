# Same per-mode averages, maxima and worst frequencies as the archived grid summary.
param([Parameter(Mandatory=$true)][string]$RunDirectory)
$ErrorActionPreference='Stop'
$dir=(Resolve-Path -LiteralPath $RunDirectory).Path
if($dir -eq $PSScriptRoot -or $dir -eq "$PSScriptRoot\grid-all"){throw 'Choose a new run directory'}
$points=@(Import-Csv -LiteralPath "$dir\grid.csv")
if($points.Count -ne 7308){throw 'Expected 7308 calculated grid responses'}
$original=@(Import-Csv -LiteralPath "$PSScriptRoot\..\halfspace-20261218\points.csv" |Where-Object {$_.rho -eq '100'}|ForEach-Object {
    [pscustomobject]@{mesh='original';case='uniform';mode=$_.mode;hz=$_.Hz;errPct=$_.abs_rho_pct;errDeg=$_.abs_phase_deg}
})
if($original.Count -ne 1218){throw 'Expected 1218 archived 100 ohm m responses'}
function Measure-GridResponses($records,[bool]$byFrequency){
    $rs=0.0;$ps=0.0;$rm=-1.0;$pm=-1.0
    foreach($r in $records){
        $a=[double]$r.errPct;$b=[double]$r.errDeg
        if(!($a -ge 0 -and $a -lt [double]::PositiveInfinity -and $b -ge 0 -and $b -lt [double]::PositiveInfinity)){throw 'Invalid response'}
        $rs+=$a;$ps+=$b
        if($a -gt $rm){$rm=$a;$rf=$r.hz}
        if($b -gt $pm){$pm=$b;$pf=$r.hz}
    }
    $first=$records[0]
    $row=[ordered]@{mesh=$first.mesh;model=$first.case;mode=$first.mode}
    if($byFrequency){$row['hz']=$first.hz}
    $row['meanR_pct']=$rs/$records.Count;$row['maxR_pct']=$rm
    $row['meanP_deg']=$ps/$records.Count;$row['maxP_deg']=$pm
    $row['rWorstHz']=$rf;$row['pWorstHz']=$pf
    [pscustomobject]$row
}
$groups=@(($original+$points) | Group-Object -Property mesh,case,mode)
if($groups.Count -ne 14){throw 'Unexpected number of model groups'}
$freq=New-Object 'System.Collections.Generic.List[object]'
$summary=foreach($g in $groups){
    if($g.Count -ne 609){throw "Incomplete group $($g.Name)"}
    foreach($band in ($g.Group|Group-Object hz)){
        if($band.Count -ne 21){throw "Incomplete frequency $($band.Name)"}
        $freq.Add((Measure-GridResponses $band.Group $true))
    }
    Measure-GridResponses $g.Group $false
}
$summary |Export-Csv "$dir\grid-summary.csv" -NoTypeInformation -Encoding UTF8
$freq |Export-Csv "$dir\grid-frequency.csv" -NoTypeInformation -Encoding UTF8
