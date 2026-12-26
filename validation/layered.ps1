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
# Preserve grid.exe's relative input paths ../conforming and ../../TEM-14-20261218.
$test=(New-Item -ItemType Directory -Path "$PSScriptRoot\..\out\tests\layered_$(Get-Date -Format yyyyMMdd_HHmmss_fff)").FullName
$job=(New-Item -ItemType Directory -Path "$test\layered\run").FullName
New-Item -ItemType Directory -Path "$test\layered\conforming","$test\TEM-14-20261218\input" | Out-Null
foreach($mesh in 'layers','medium','fine'){
    foreach($ext in 'node','ele'){
        Copy-Item -LiteralPath "$root\conforming\$mesh.1.$ext" -Destination "$test\layered\conforming"
    }
}
Copy-Item -LiteralPath "$PSScriptRoot\TEM-14-20261218\input\frequency.txt" -Destination "$test\TEM-14-20261218\input"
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
