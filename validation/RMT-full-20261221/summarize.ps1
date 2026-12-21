$ErrorActionPreference='Stop'
Set-Location -LiteralPath $PSScriptRoot
foreach($name in 'analyse','audit','dashboard','sections','report','appendix','html'){
    & node "$name.js" --final
    if($LASTEXITCODE -ne 0){throw "Check $name"}
    if($name -eq 'sections'){
        & 'D:\SoftwareInstallation\Inkscape\bin\inkscape.com' results/sections.svg --export-type=png --export-filename=results/sections.png
        if($LASTEXITCODE -ne 0 -or !(Test-Path 'results/sections.png')){throw 'PNG export'}
    }
}
Get-ChildItem -Path results -Recurse -File | Where-Object {$_.Name -ne 'delivery.csv'} | Get-FileHash | Export-Csv 'results/delivery.csv' -Encoding UTF8 -NoTypeInformation

