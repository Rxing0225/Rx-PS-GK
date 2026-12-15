$ErrorActionPreference = 'Stop'
$destination = Join-Path $PSScriptRoot ('build\verification_' + (Get-Date -Format 'yyyyMMdd_HHmmss_fff'))
New-Item -ItemType Directory -Path $destination | Out-Null
foreach ($task in @(
    @('test','CoreTest','results.txt'),
    @('ui','UiTest','ui-test.txt'),
    @('review','Review','review.txt'),
    @('studio','StudioTest','studio.txt'),
    @('perf','PerfTest','timings.csv'),
    @('guide','Guide','standard.png'),
    @('commercial','CommercialTest','commercial.txt')
)) {
    $mode,$name,$result = $task
    & (Join-Path $PSScriptRoot 'build.cmd') $mode
    if ($LASTEXITCODE) { throw "Build failed: $mode" }
    $run = Join-Path $destination $mode
    New-Item -ItemType Directory -Path $run | Out-Null
    if ($mode -eq 'ui') {
        Copy-Item -LiteralPath (Join-Path $destination 'test\4k.png') -Destination $run
    }
    if ($mode -eq 'commercial') {
        python -B (Join-Path $PSScriptRoot 'tests\psd_fixtures.py') $run
        if ($LASTEXITCODE) { throw 'Failed to generate independent PSD samples' }
    }
    $exe = Join-Path $PSScriptRoot ('build\' + $name + '.exe')
    $proc = Start-Process -FilePath $exe -WorkingDirectory $run -WindowStyle Hidden -PassThru -Wait
    $path = Join-Path $run $result
    if ($proc.ExitCode -ne 0 -or !(Test-Path -LiteralPath $path)) { throw "$name failed in $run" }
    if ($result.EndsWith('.txt') -and (Get-Content -LiteralPath $path -Tail 1) -ne 'PASS') {
        throw "Missing PASS in $path"
    }
    Write-Output "$mode passed in $run"
}
