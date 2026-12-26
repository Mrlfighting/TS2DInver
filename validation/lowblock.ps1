# Offline comparison of a completed lowblock run with the archived C++ TEM steps 1-14.
# No solver is launched. Inputs and mesh IDs must agree for a cell-by-cell comparison.
[CmdletBinding()]
param([Parameter(Mandatory=$true)][string]$RunDirectory)
$ErrorActionPreference='Stop'
$culture=[Globalization.CultureInfo]::InvariantCulture
$ref=Join-Path $PSScriptRoot 'TEM-14-20261218'
$dir=(Resolve-Path -LiteralPath $RunDirectory).Path
function Read-TableLines([string]$File){
    [IO.File]::ReadAllLines($File) | Where-Object {$_.Trim() -and !$_.Trim().StartsWith('#')}
}
function Read-Resistivity([string]$File){
    $lines=[IO.File]::ReadAllLines($File)
    $start=0
    while($start -lt $lines.Length -and $lines[$start].Trim() -ne 'LOOKUP_TABLE default'){$start++}
    if($lines.Length-$start-1 -ne 17764){throw "Unexpected cell count in $File"}
    $rho=New-Object double[] 17764
    for($i=0;$i -lt 17764;$i++){
        $rho[$i]=[double]::Parse($lines[$i+$start+1],$culture)
        if(!($rho[$i] -gt 0 -and $rho[$i] -lt [double]::PositiveInfinity)){throw "Invalid model in $File"}
    }
    return ,$rho
}
foreach($f in 'lowblock.poly','frequency.txt','model_attribute.poly','model_refinement.poly','inversion_settings.txt'){
    if((Get-FileHash -LiteralPath "$dir\input\$f").Hash -ne (Get-FileHash -LiteralPath "$ref\input\$f").Hash){throw "Input differs: $f"}
}
foreach($f in 'inversion.ele','inversion.node','inversion.neigh','forward.ele','forward.node'){
    $left=@(Read-TableLines "$ref\input\$f")
    $right=@(Read-TableLines "$dir\input\$f")
    if($left.Count -ne $right.Count){throw "Grid size differs: $f"}
    for($i=0;$i -lt $left.Count;$i++){
        if(($left[$i].Trim() -replace '\s+',' ') -ne ($right[$i].Trim() -replace '\s+',' ')){throw "Grid differs: $f row $i"}
    }
}
$elements=@(Read-TableLines "$ref\input\inversion.ele")
$ground=@(for($i=1;$i -lt $elements.Count;$i++){
    $e=$elements[$i].Trim() -split '\s+'
    if([int]$e[0] -ne $i){throw 'Unexpected cell order'}
    if([int]$e[4] -ne 3){$i-1}
})
if($ground.Count -ne 14227){throw 'Unexpected ground mask'}
$log=if(Test-Path "$dir\output\RMS.txt"){"$dir\output\RMS.txt"}else{"$dir\RMS.txt"}
$rms=[IO.File]::ReadAllLines($log)
$old=Import-Csv -LiteralPath "$ref\iteration-comparison.csv"
$obs=[IO.File]::ReadAllLines("$dir\input\r0_obs.txt")
if($obs.Count -ne 1219 -or $old.Count -ne 14 -or $rms.Count -lt 16){throw 'Need 14 completed iterations and 1218 data pairs'}
$result=foreach($t in 1..14){
    $line=$rms[$t+1].Trim() -split '\s+'
    if([int]$line[0] -ne $t){throw 'RMS log step mismatch'}
    $value=[double]$line[1]
    $pred=[IO.File]::ReadAllLines("$dir\$t\r0_fwd.txt")
    if($pred.Count -ne 1219){throw "Missing response at step $t"}
    $sum=0.0
    for($j=1;$j -le 1218;$j++){
        $a=$obs[$j].Trim() -split '\s+';$b=$pred[$j].Trim() -split '\s+'
        if($a.Count -ne 2 -or $b.Count -ne 3 -or [int]$b[0] -ne $t){throw "Unexpected record $j at step $t"}
        $u=[Math]::Log10([double]$b[1])-[Math]::Log10([double]$a[0])
        $v=([double]$b[2]-[double]$a[1])/[double]$a[1]
        $sum+=$u*$u+$v*$v
    }
    $calc=[Math]::Sqrt($sum/2436)
    if(!($calc -ge 0 -and $calc -lt [double]::PositiveInfinity -and $value -ge 0 -and $value -lt [double]::PositiveInfinity)){throw 'Invalid RMS'}
    $current=Read-Resistivity "$dir\$t\output_resistivity.vtk"
    $base=Read-Resistivity "$ref\$t\output_resistivity.vtk"
    $ss=0.0;$norm=0.0
    foreach($i in $ground){
        $delta=$current[$i]-$base[$i]
        $ss+=$delta*$delta;$norm+=$base[$i]*$base[$i]
    }
    $stored=$old[$t-1]
    [pscustomobject]@{Iteration=$t;RunRMS=$value;RMSRecomputed=$calc;RecheckAbs=[Math]::Abs($value-$calc)
        ArchivedCppRMS=$stored.CppRMS;FortranRMS=$stored.FortranRMS
        RunVsCppRmsAbs=[Math]::Abs($value-[double]$stored.CppRMS)
        RunVsFortranRmsAbs=[Math]::Abs($value-[double]$stored.FortranRMS)
        RunVsCppGroundRelL2=[Math]::Sqrt($ss/$norm)}
}
$dest=(New-Item -ItemType Directory -Path "$PSScriptRoot\..\out\tests\lowblock_$(Get-Date -Format yyyyMMdd_HHmmss_fff)").FullName
$result |Export-Csv -LiteralPath "$dest\comparison.csv" -Encoding UTF8 -NoTypeInformation
Write-Output "Saved to $dest\comparison.csv"
