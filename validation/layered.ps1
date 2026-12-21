# Run only the existing MT grid / layered forward checks. Never overwrite the archive.
[CmdletBinding()]
param()
$ErrorActionPreference='Stop'
$root=Join-Path $PSScriptRoot 'layered'
$bin=Join-Path (Split-Path $PSScriptRoot -Parent) 'examples'
$exe=Join-Path $root 'grid.exe'
if(!(Test-Path -LiteralPath $exe)){throw 'Missing layered\grid.exe. Run build.cmd first.'}
foreach($mesh in 'layers','medium','fine'){
    foreach($ext in 'node','ele'){
        if(!(Test-Path -LiteralPath "$root\conforming\$mesh.1.$ext")){throw "Missing $mesh.1.$ext"}
    }
}
if(!(Test-Path -LiteralPath "$PSScriptRoot\TEM-14-20261218\input\frequency.txt")){throw 'Missing archived frequencies'}
$job=(New-Item -ItemType Directory -Path "$root\run_$(Get-Date -Format yyyyMMdd_HHmmss_fff)").FullName
$savedPath=$env:PATH
Push-Location -LiteralPath $job
try {
    $env:PATH="$bin;$savedPath"
    & $exe
    if($LASTEXITCODE -ne 0){throw "grid.exe failed with exit code $LASTEXITCODE"}
    & "$root\stats.ps1" -RunDirectory $job
    Write-Output "Saved layered and mesh results to $job"
} finally {
    $env:PATH=$savedPath
    Pop-Location
}
