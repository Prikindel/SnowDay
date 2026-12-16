# Run inside an isolated folder on the disposable Windows runner. No startup shortcuts.
$ErrorActionPreference = 'Stop'
$root = Join-Path $env:RUNNER_TEMP 'SnowDay test'
New-Item -ItemType Directory -Path $root -Force | Out-Null
$exe = Join-Path $root 'SnowDay.exe'
Copy-Item 'dist/SnowDay.exe' $exe
$version = (Get-Item -LiteralPath $exe).VersionInfo
if ($version.ProductName -cne 'SnowDay' -or $version.OriginalFilename -cne 'SnowDay.exe' -or
    $version.ProductVersion -notmatch '^\d+\.\d+\.\d+$' -or $version.FileVersion -ne $version.ProductVersion) {
    throw 'Unexpected SnowDay executable metadata'
}
if ($env:GITHUB_REF_TYPE -eq 'tag' -and $env:GITHUB_REF_NAME -cne "v$($version.ProductVersion)") {
    throw 'The release tag must match the executable product version'
}
Write-Output "Verified $($version.OriginalFilename) version $($version.ProductVersion)"

$ini = Join-Path $root 'SnowDay.ini'
$today = Get-Date -Format 'yyyyMMdd'
@"
[SnowDay]
Configured=1
Snow=1
Music=1
Voice=1
Seconds=15
LastGreeting=$today
"@ | Set-Content -Encoding ascii -Path $ini

$duplicate = Start-Process -FilePath $exe -ArgumentList '--startup' -PassThru
if (-not $duplicate.WaitForExit(5000) -or $duplicate.ExitCode -ne 0) {
    throw 'The daily startup guard did not exit cleanly'
}
if ([version]$version.ProductVersion -ge [version]'1.1.0') {
    $panel = Start-Process -FilePath $exe -PassThru
    try {
        $limit = (Get-Date).AddSeconds(12)
        do {
            Start-Sleep -Milliseconds 200
            $panel.Refresh()
        } while (!$panel.HasExited -and !$panel.MainWindowHandle -and (Get-Date) -lt $limit)
        if ($panel.HasExited -or $panel.MainWindowTitle -ne 'SnowDay') { throw 'Player did not open on manual launch' }
        if (!$panel.CloseMainWindow() -or !$panel.WaitForExit(5000) -or $panel.ExitCode -ne 0) { throw 'Player close failed' }
        Write-Output 'Manual player launch and close OK'
    } finally {
        if (!$panel.HasExited) { $panel.Kill() }
    }
}
$watch = [Diagnostics.Stopwatch]::StartNew()
$app = Start-Process -FilePath $exe -ArgumentList '--show' -PassThru
$memory = @()
$cpu = 0
while (-not $app.WaitForExit(500)) {
    if ($watch.Elapsed.TotalSeconds -gt 25) {
        $app.Kill()
        throw 'Automatic exit timed out'
    }
    $app.Refresh()
    if (!$app.HasExited) {
        $memory += [math]::Round($app.WorkingSet64 / 1MB, 2)
        $cpu = $app.TotalProcessorTime.TotalSeconds
    }
}
$duration = [math]::Round($watch.Elapsed.TotalSeconds, 2)
if ($app.ExitCode -ne 0 -or $duration -lt 14 -or $memory.Count -lt 20) {
    throw "Unexpected exit code $($app.ExitCode) after $duration seconds"
}
$peak = ($memory | Measure-Object -Maximum).Maximum
$mean = [math]::Round(($memory | Measure-Object -Average).Average,2)
$summary = "Timed exit after $duration s. Working set sampled every 500 ms, mean $mean MiB, max $peak MiB. CPU time $cpu s."
Write-Output $summary
$summary >> $env:GITHUB_STEP_SUMMARY
'Tested on the hosted Windows runner. The desktop, speakers and tray were not verified interactively.' >> $env:GITHUB_STEP_SUMMARY
