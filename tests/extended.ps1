# External materials are kept outside the release. Run after verify.ps1.
param([Parameter(Mandatory)][string]$FixtureRoot,[Parameter(Mandatory)][string]$Destination)
$ErrorActionPreference='Stop'
$exe=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..\build\StudioTest.exe')).Path
$root=(New-Item -ItemType Directory -Path $Destination).FullName
foreach($role in @('formats','Canon','Nikon')){
    $run=(New-Item -ItemType Directory -Path (Join-Path $root $role)).FullName
    if($role -eq 'formats') {
        $from=$FixtureRoot
        $files=@('precise.tif','hdr.tif','ink.tif','wide.tif','psd16.psd','psd32.psd','psdink.psd',
                 'psdrle.psd','synthetic.dng','bad.tif','wide.jpg','ink.jpg')
    } else {
        $from=Join-Path $FixtureRoot $role
        $files=@('camera.raw')
        if($role -eq 'Canon') { $files+='expect-damaged' }
    }
    foreach($name in $files){
        $inputPath=Join-Path $from $name
        Copy-Item -LiteralPath $inputPath -Destination $run
        '{0}  {1}/{2}' -f (Get-FileHash -LiteralPath $inputPath).Hash,$role,$name |
            Add-Content -LiteralPath (Join-Path $root 'extended-input-sha256.txt')
    }
    $result=Start-Process -FilePath $exe -WorkingDirectory $run -WindowStyle Hidden -PassThru -Wait
    if($result.ExitCode -or (Get-Content -LiteralPath (Join-Path $run studio.txt) -Tail 1) -ne 'PASS'){
        throw "Extended $role failed"
    }
    "$role PASS"
}
