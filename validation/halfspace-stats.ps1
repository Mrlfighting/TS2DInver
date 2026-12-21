param([Parameter(Mandatory=$true)][string]$Root)
$ErrorActionPreference='Stop'
$Root=(Resolve-Path -LiteralPath $Root).Path
function Measure-ResponseErrors($rows,$label){
    $n=$rows.Count
    $r=@($rows.abs_rho_pct | Sort-Object)
    $p=@($rows.abs_phase_deg | Sort-Object)
    $idx=[int][Math]::Ceiling(0.95*$n)-1
    $wr=$rows|Sort-Object abs_rho_pct -Descending|Select-Object -First 1
    $wp=$rows|Sort-Object abs_phase_deg -Descending|Select-Object -First 1
    $sr=0.0
    $sp=0.0
    foreach($v in $rows){
        $sr+=$v.abs_rho_pct*$v.abs_rho_pct
        $sp+=$v.abs_phase_deg*$v.abs_phase_deg
    }
    [pscustomobject]@{
        rho=$wr.rho; mode=$wr.mode; Hz=$label; n=$n
        rho_min=($rows.rho_a | Measure-Object -Minimum).Minimum
        rho_max=($rows.rho_a | Measure-Object -Maximum).Maximum
        rho_mae_pct=($r|Measure-Object -Average).Average;rho_rmse_pct=[math]::Sqrt($sr/$n)
        rho_p95_pct=$r[$idx];rho_worst_pct=$r[-1];rho_worst_Hz=$wr.Hz;rho_worst_x=$wr.x
        phase_min=($rows.phase | Measure-Object -Minimum).Minimum
        phase_max=($rows.phase | Measure-Object -Maximum).Maximum
        phase_mae_deg=($p|Measure-Object -Average).Average;phase_rmse_deg=[math]::Sqrt($sp/$n)
        phase_p95_deg=$p[$idx];phase_worst_deg=$p[-1];phase_worst_Hz=$wp.Hz;phase_worst_x=$wp.x
    }
}
$data=foreach($rho in 100,10,1000){
    $d="$Root\rho-$rho\input"
    $cfg=[IO.File]::ReadAllLines("$d\inversion_settings.txt")
    $freq=[IO.File]::ReadAllLines("$d\frequency.txt")
    $hz=[double[]]($freq[4].Trim() -split '\s+')
    if(($cfg[2,4,6,8,10] -join ',') -cne 'MT,TEM,1,0,0' -or $freq[6].Trim() -ne '0' -or $hz.Count -ne 29){throw 'Check MT settings'}
    $model=[IO.File]::ReadAllLines("$d\model_attribute.poly")
    foreach($id in 1..4){
        $v=$model[3+$id].Trim() -split '\s+'
        $target=if($id -eq 3){1e16}else{$rho}
        if([int]$v[0] -ne $id -or [double]$v[1] -ne $target -or [double]$v[2] -ne 0 -or [double]$v[3] -ne 1){throw "Model $id"}
    }
    $x=foreach($line in [IO.File]::ReadLines("$d\forward.node")){
        if($line -match '\s99\s*$'){
            $cols=$line.Trim() -split '\s+'
            if([double]$cols[2] -ne 0){throw 'Non-surface node'}
            [double]$cols[1]
        }
    }
    if($x.Count -ne 21 -or ($x -join ',') -ne ((-10..10|ForEach-Object {$_*100}) -join ',')){throw 'Station ordering'}
    $obs=[IO.File]::ReadAllLines("$d\r0_obs.txt")
    $i=0
    foreach($mode in 'TE','TM'){
        foreach($f in $hz){
            foreach($pos in $x){
                $i++
                $v=[double[]]($obs[$i].Trim() -split '\s+')
                if($v.Count -ne 2 -or !($v[0] -gt 0 -and $v[0] -lt [double]::PositiveInfinity -and [math]::Abs($v[1]) -le 90)){throw "Invalid data $rho $i"}
                $dr=100.0*($v[0]-$rho)/$rho
                $dp=$v[1]-45.0
                [pscustomobject]@{
                    rho=$rho; mode=$mode; Hz=$f; x=$pos; row=$i; rho_a=$v[0]; phase=$v[1]
                    signed_rho_pct=$dr; abs_rho_pct=[math]::Abs($dr)
                    signed_phase_deg=$dp; abs_phase_deg=[math]::Abs($dp)
                }
            }
        }
    }
    if($i -ne 1218 -or $obs.Count -ne 1219 -or $obs[0].Trim() -ne 'number 1218'){throw 'Count mismatch'}
}
$data | Export-Csv "$Root\points.csv" -NoTypeInformation -Encoding UTF8
$groups=$data|Group-Object rho,mode
$summary=foreach($g in $groups){Measure-ResponseErrors $g.Group 'all'}
$summary | Export-Csv "$Root\summary.csv" -NoTypeInformation -Encoding UTF8
$bands=foreach($g in $groups){
    Measure-ResponseErrors @($g.Group | Where-Object Hz -le 100) '1-100'
    Measure-ResponseErrors @($g.Group | Where-Object {$_.Hz -gt 100 -and $_.Hz -le 1000}) '120-1000'
    Measure-ResponseErrors @($g.Group | Where-Object Hz -gt 1000) '5000-10000'
}
$bands | Export-Csv "$Root\bands.csv" -NoTypeInformation -Encoding UTF8
$byFreq=foreach($g in ($data|Group-Object rho,mode,Hz)){Measure-ResponseErrors $g.Group $g.Group[0].Hz}
$byFreq|Export-Csv "$Root\frequency.csv" -NoTypeInformation -Encoding UTF8
# Feed exact fields into the 1 m four-point derivative, independently of FEM.
Add-Type -AssemblyName System.Numerics
$pi=[math]::PI
$mu=4*$pi*[double][single]1e-7
$stencil=foreach($rho in 100,10,1000){
    foreach($f in $hz){
        $a=[math]::Sqrt($pi*$f*$mu/$rho)
        $k=[System.Numerics.Complex]::new($a,$a)
        $u=[System.Numerics.Complex]::Exp(-$k)
        $derivative=($u*18.0-$u*$u*9.0+$u*$u*$u*2.0-11.0)/6.0
        $q=$derivative/(-$k)
        $m2=$q.Magnitude*$q.Magnitude
        [pscustomobject]@{rho=$rho;Hz=$f;skin_depth_m=1/$a
            TE_abs_rho_pct=100*[math]::Abs(1/$m2-1);TM_abs_rho_pct=100*[math]::Abs($m2-1)
            abs_phase_deg=[math]::Abs($q.Phase*180/$pi)}
    }
}
$stencil|Export-Csv "$Root\stencil.csv" -NoTypeInformation -Encoding UTF8
$series=foreach($point in $data){
    ,@($point.rho,$point.mode,$point.Hz,$point.x,$point.rho_a,$point.phase)
}
$template=[IO.File]::ReadAllText("$PSScriptRoot\halfspace-view.html")
$json=ConvertTo-Json -InputObject $series -Compress -Depth 4
[IO.File]::WriteAllText("$Root\index.html",$template.Replace('__POINTS__',$json),[Text.Encoding]::UTF8)
$summary|Format-Table rho,mode,n,rho_mae_pct,rho_worst_pct,rho_worst_Hz,phase_mae_deg,phase_worst_deg,phase_worst_Hz
