# Locate the checkout via this script, regardless of the caller's working directory.
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$release = Join-Path $root 'out\release'
$extra = 'generate.bat','run.bat','plot.bat','lowblock.poly','model_attribute.poly',
         'model_refinement.poly','frequency.txt','inversion_settings.txt'
foreach ($file in $extra) {
    if (!(Test-Path -LiteralPath "$root\examples\$file" -PathType Leaf)) { throw "Missing input: $file" }
}
Push-Location -LiteralPath $root
try {
    & "$root\build.cmd" -DTS2D_MODEL_ONLY=OFF
    if ($LASTEXITCODE -ne 0) { throw 'Calculation build failed' }

    # The regular packager builds Qt, checks the portable GUI and prints the ZIP last.
    $zip = $null
    & "$root\package-desktop.ps1" | ForEach-Object {
        if ("$_" -match 'TS2DInver-\d{8}-\d{6}-\d{3}\.zip$') { $zip = "$_" }
        else { Write-Host $_ }
    }
    if (!$zip -or !(Test-Path -LiteralPath $zip -PathType Leaf)) { throw 'No portable ZIP produced' }
    $base = [IO.Path]::GetFileNameWithoutExtension($zip)
    if ((Split-Path -Parent $zip) -ne $release) { throw 'Unexpected package path' }
    $dir = Join-Path $release $base

    # Only add the three CLI launchers and the five hand-written inputs. Never copy run_*.
    Add-Type -AssemblyName System.IO.Compression
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive = [IO.Compression.ZipFile]::Open($zip,[IO.Compression.ZipArchiveMode]::Update)
    try {
        $sep = if ($archive.Entries[0].FullName.Contains('\')) { '\' } else { '/' }
        foreach ($file in $extra) {
            $path = "$dir\examples\$file"
            Copy-Item -LiteralPath "$root\examples\$file" -Destination $path
            $entry = "$base/examples/$file".Replace('/',$sep)
            if (!$archive.GetEntry($entry)) {
                [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($archive,$path,$entry)
            }
        }
    } finally { $archive.Dispose() }

    $archive = [IO.Compression.ZipFile]::OpenRead($zip)
    try {
        $names = @($archive.Entries | ForEach-Object { $_.FullName.Replace('\','/') })
        foreach ($item in @('TS2DInver.exe','platforms/qwindows.dll','examples/mkl_rt.2.dll',
                'examples/models/lowblock/2D_model.txt','examples/models/lowblock/f.poly') +
                @('modelgen','mesh','triangle','forward','iag','plot' | ForEach-Object { "examples/$_.exe" }) +
                @($extra | ForEach-Object { "examples/$_" })) {
            if ("$base/$item" -notin $names) { throw "Missing file: $item" }
        }
        if ($names -match '/(out|validation|tests|memory|build[^/]*|run_[^/]*|plots|jobs|\.tools)/|\.(log|obj|vtk|dat|node|ele|neigh|csv|pdb)$|Check\.exe$|TaskStub\.exe$') {
            throw 'Unexpected test or build files in package'
        }
    } finally { $archive.Dispose() }
    $hasher = [Security.Cryptography.SHA256]::Create()
    $stream = [IO.File]::OpenRead($zip)
    try { $sha = [BitConverter]::ToString($hasher.ComputeHash($stream)).Replace('-','') }
    finally { $stream.Dispose(); $hasher.Dispose() }
    "$sha  $base.zip" | Set-Content -Encoding Ascii -LiteralPath "$zip.sha256"
    Write-Host "Ready: $zip"
    Write-Host "SHA256: $sha"
} finally { Pop-Location }
