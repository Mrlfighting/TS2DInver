param([ValidateSet('block','high2','complex')][string]$Case,[string]$JobName=$Case)
$ErrorActionPreference='Stop'
$proj=(Resolve-Path "$PSScriptRoot\..\..").Path
$r='E:\RMT_res\2DMTRMT_inversion-6\examples'
$lookup=@{block='something\block\block2';high2='high2';complex='complex2-z'}
$base=Join-Path $r $lookup[$Case]
$exe=Join-Path $proj 'examples\iag.exe'
$dest=(New-Item -Path (Join-Path $PSScriptRoot $JobName) -ItemType Directory).FullName
$files=foreach($name in @('inversion.ele','inversion.node','inversion.neigh','forward.node','forward.ele','frequency.txt','inversion_settings.txt')+@(Get-ChildItem "$base\input" -Filter '*.poly' -File | ForEach-Object Name)){
    $src=Join-Path "$base\input" $name
    Copy-Item -LiteralPath $src -Destination $dest
    if((Get-FileHash $src).Hash -ne (Get-FileHash (Join-Path $dest $name)).Hash){throw $name}
    $src
}
Get-FileHash -LiteralPath ($files+@($exe)) |Export-Csv "$dest\hashes.csv" -NoTypeInformation -Encoding UTF8
$cfg=@(Get-Content "$dest\inversion_settings.txt" |Where-Object {$_ -match '^[^#\s]'}|ForEach-Object {$_.Trim()})
$freq=@(Get-Content "$dest\frequency.txt" |Where-Object {$_ -match '^[^#\s]'}|ForEach-Object {$_.Trim()})
if(($cfg[0..4] -join ',') -ne 'RMT,TEM,1,0,0' -or $freq[-1] -ne '1'){throw 'Check input'}
$proc=Start-Process -FilePath $exe -WorkingDirectory $dest -WindowStyle Hidden -RedirectStandardOutput "$dest\iag.log" -RedirectStandardError "$dest\iag.err" -PassThru
"$($proc.Id),$($proc.StartTime.ToString('o'))" | Set-Content "$dest\started.csv" -Encoding ascii
$handle=$proc.Handle
$proc.WaitForExit()
$code=$proc.ExitCode
if($null -eq $code){$code='unknown'}
"$code,$([DateTime]::Now.ToString('o'))" | Set-Content "$dest\finished.csv" -Encoding ascii
if($code -notin @('unknown',0) -or !(Test-Path "$dest\output\RMS.txt") -or !(Test-Path "$dest\30\time-iter.txt")){throw "Check $dest"}
Get-Content "$dest\output\RMS.txt" -Tail 2
