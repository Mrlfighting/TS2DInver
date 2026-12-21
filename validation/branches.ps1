# Isolated branch checks, using the same production EXEs. No Fortran invocation.
param([string]$Destination = (Join-Path $PSScriptRoot ("branches-"+(Get-Date -Format yyyyMMdd-HHmmss))))
$ErrorActionPreference='Stop'
$bin=Join-Path (Split-Path $PSScriptRoot -Parent) 'examples'
$exe=Join-Path $bin 'iag.exe'
$mesh=Join-Path $bin 'mesh.exe'
$root=(New-Item -ItemType Directory -Path $Destination).FullName
$previousPath=$env:PATH
$previousThreads=$env:MKL_NUM_THREADS
try {
    $env:PATH="$env:SystemRoot\System32;$env:SystemRoot"
    $env:MKL_NUM_THREADS='1'
    $summary=foreach($method in 'MT','RMT'){
        foreach($mode in 'TE','TM','TEM'){
            foreach($phase in 0,1){
                foreach($displacement in 0,1){
                    $case="$method-$mode-$phase-$displacement"
                    $dir=(New-Item -ItemType Directory -Path (Join-Path $root $case)).FullName
                    Copy-Item "$PSScriptRoot\fixture\*.poly" $dir
                    Push-Location $dir
                    try {
                        @('# frequencies','# number','2','# Hz','100 1000','# displacement',"$displacement")|Set-Content frequency.txt -Encoding ascii
                        $observed=[int]($method -eq 'RMT')
                        $noise=0
                        if($observed){
                            $n=if($mode -eq 'TEM'){8}else{4}
                            $data=@("$n")
                            for($i=1;$i -le $n;$i++){
                                $row=([string](60+$i*7))
                                if($phase){ $row+=' '+(32+$i) }
                                $data+=$row
                            }
                            $data|Set-Content observed_data.txt -Encoding ascii
                        }
                        @('# test','# method',$method,'# mode',$mode,'# phase',"$phase",'# observed',"$observed",'# noise',"$noise")|Set-Content inversion_settings.txt -Encoding ascii
                        'small' | & $mesh > mesh.log
                        if($LASTEXITCODE){throw "$case mesh failed $LASTEXITCODE"}
                        & $exe > iag.log
                        if($LASTEXITCODE){throw "$case iag failed $LASTEXITCODE"}
                        $rms=Get-Content output/RMS.txt
                        if($rms.Count -ne 32 -or ($rms -match 'NaN|Inf')){throw "$case invalid RMS"}
                        $count=if($mode -eq 'TEM'){8}else{4}
                        for($k=1;$k -le 30;$k++){
                            $response=Get-Content "$k/r0_fwd.txt"
                            if($response.Count -ne 1+$count -or ($response -match 'NaN|Inf')){throw "$case invalid response at $k"}
                            if(!(Test-Path "$k/output_resistivity.vtk") -or (Select-String -Path "$k/output_resistivity.vtk" -Pattern '\b(nan|inf)\b' -Quiet)){throw "$case invalid model at $k"}
                        }
                        [pscustomobject]@{caseName=$case; observed=$observed; cycles=30; finalRMS=($rms[-1].Trim() -split '\s+')[-1]}
                    } finally { Pop-Location }
                }
            }
        }
    }
    $summary|Export-Csv (Join-Path $root 'results.csv') -NoTypeInformation -Encoding utf8
    $summary|Format-Table
} finally {
    $env:PATH=$previousPath
    $env:MKL_NUM_THREADS=$previousThreads
}
