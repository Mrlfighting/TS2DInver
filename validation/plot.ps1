# Render the uniform archive and optionally the original 15-round Bostick run.
[CmdletBinding()]
param([string]$Plot, [string]$BostickRun)
$ErrorActionPreference = 'Stop'
if (!$Plot) { $Plot = "$PSScriptRoot\..\examples\plot.exe" }
$exe = (Resolve-Path -LiteralPath $Plot).Path
$root = (New-Item -ItemType Directory -Path "$PSScriptRoot\..\build-plot\check_$(Get-Date -Format yyyyMMdd_HHmmss_fff)").FullName

function Test-PlotArchive($Case, $Count, $Best, $source) {
    $out = Join-Path $root $Case
    & $exe $source $out
    if ($LASTEXITCODE) { throw "Plot failed: $Case" }
    $html = [IO.File]::ReadAllText("$out\index.html")
    $files = @(Get-ChildItem "$out\svg" -File -Filter '*.svg')
    $steps = @('initial') + (($Count-4)..$Count)
    if ($Best -notin $steps) { $steps += $Best }
    if ($files.Count -ne 2*$steps.Count) { throw "Unexpected number of SVGs for $Case" }
    if (!$html.Contains('"stations":21,"boundary":true') -or $html.Contains('/*PLOT_DATA*/')) {
        throw 'Missing viewer data'
    }
    $scores = [regex]::Matches($html,'"step":(\d+),"mesh":\d+,"rms":([0-9.eE+-]+)')
    $minimum = $scores | Where-Object { $_.Groups[1].Value -ne '0' } |
        Sort-Object { [double]$_.Groups[2].Value } | Select-Object -First 1
    if ($scores.Count -ne $Count+1 -or [int]$minimum.Groups[1].Value -ne $Best) {
        throw "Wrong RMS series for $Case"
    }
    foreach ($step in $steps) {
        $paper = [IO.File]::ReadAllText("$out\svg\paper-$step.svg")
        $matlab = [IO.File]::ReadAllText("$out\svg\matlab-$step.svg")
        foreach ($svg in $paper, $matlab) {
            if ([regex]::Matches($svg,'<polygon ').Count -ne 7810 -or $svg -match '@(fill|edge|paper)@') {
                throw "Bad SVG cells for $Case / $step"
            }
        }
        if ([regex]::Matches($paper,'M0,-35').Count -ne 21 -or !$paper.Contains('stroke-dasharray') -or
            $matlab.Contains('stroke-dasharray') -or $matlab.Contains('M0,-35')) {
            throw "Incorrect paper or MATLAB annotations at $step"
        }
        $cells = '<polygon [^>]+/>'
        if (([regex]::Matches($paper,$cells).Value -join '') -cne ([regex]::Matches($matlab,$cells).Value -join '')) {
            throw "Cell geometry or colour mismatch at $step"
        }
    }
}
if ($BostickRun) {
    Test-PlotArchive 'Bostick-TEM-15' 15 13 (Resolve-Path -LiteralPath $BostickRun).Path
}
Test-PlotArchive 'TEM-14-20261218' 14 14 "$PSScriptRoot\TEM-14-20261218"

# A minimal measured-data example with no true boundary, two different
# output masks, and a third in-progress iteration absent from the RMS log.
$fixture = (New-Item -ItemType Directory -Path "$root\measured case").FullName
foreach ($dir in 'input','1','2','3') {
    New-Item -ItemType Directory -Path "$fixture\$dir" | Out-Null
}
function Write-Fixture($Name,$Text) {
    [IO.File]::WriteAllText("$fixture\$Name",$Text,[Text.Encoding]::ASCII)
}
Write-Fixture 'input\inversion_settings.txt' "MT`nTE`n1`n1`n"
Write-Fixture 'input\forward.node' "2 2 0 1`n1 0 0 99`n2 10 0 99`n"
Write-Fixture 'RMS.txt' " The initial RMS is 2`nIterations RMS`n1 0.09`n2 0.05`n"
Write-Fixture '1\x_INV_model.dat' '0 10 0'
Write-Fixture '1\y_INV_model.dat' '0 0 -10'
Write-Fixture '1\color_INV_res.dat' '1'
Write-Fixture '2\x_INV_model.dat' "0 10 0`n0 10 10"
Write-Fixture '2\y_INV_model.dat' "0 0 -10`n-10 0 -10"
Write-Fixture '2\color_INV_res.dat' "100`n2000"
& $exe $fixture
if ($LASTEXITCODE) { throw 'Measured case failed' }
$paper = [IO.File]::ReadAllText("$fixture\plots\svg\paper-2.svg")
if ($paper.Contains('stroke-dasharray') -or !$paper.Contains('fill="#80ff80"') -or
    !$paper.Contains('fill="#000083"') -or (Test-Path "$fixture\plots\svg\paper-3.svg")) {
    throw 'Incorrect measured case, iteration or colour limits'
}
if (@(Get-ChildItem "$fixture\plots\svg" -Filter '*.svg').Count -ne 4) {
    throw 'Expected both styles for both completed rounds, without an initial model'
}

# A tied minimum outside the last five, gaps in the iteration numbers, and
# an initial model with a lower logged score. Only the first minimum wins.
foreach ($step in 3,6,7,9,10,12) {
    $dir = "$fixture\$step"
    if (!(Test-Path $dir)) { New-Item -ItemType Directory -Path $dir | Out-Null }
    Copy-Item "$fixture\1\*.dat" -Destination $dir
}
Write-Fixture 'input\initial_model.dat' '100'
Write-Fixture 'RMS.txt' "The initial RMS is 0.001`nIterations RMS`n1 0.09`n2 0.01`n3 0.01`n6 0.02`n7 0.03`n9 0.04`n10 0.05`n12 0.06`n"
$selected = "$root\selection"
& $exe $fixture $selected
if ($LASTEXITCODE) { throw 'Selective SVG export failed' }
$names = @(Get-ChildItem "$selected\svg" -File -Filter '*.svg' | Select-Object -ExpandProperty Name)
if ($names.Count -ne 14) { throw 'Expected seven pairs of SVGs' }
foreach ($step in 'initial',2,6,7,9,10,12) {
    if ("paper-$step.svg" -notin $names -or "matlab-$step.svg" -notin $names) {
        throw "Missing selected SVG pair for $step"
    }
}
$html = [IO.File]::ReadAllText("$selected\index.html")
if (!$html.Contains('"initial":"Bostick"')) { throw 'Missing Bostick initial model' }
foreach ($step in 0,1,2,3,6,7,9,10,12) {
    if (!$html.Contains('"step":'+$step+',"mesh":')) { throw "Missing HTML step $step" }
}
$before = (Get-FileHash "$fixture\plots\index.html").Hash
Write-Fixture '2\color_INV_res.dat' '100'
& $exe $fixture
if ($LASTEXITCODE -eq 0 -or $before -ne (Get-FileHash "$fixture\plots\index.html").Hash) {
    throw 'Invalid row count accepted or previous preview damaged'
}
"Passed. The final cell-count error was expected. Test directory: $root"
exit 0
