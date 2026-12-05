param(
    [ValidateRange(10, 600)][int]$TimeoutSeconds = 120,
    # Show the emulator window instead of running it hidden.
    [switch]$Visible
)

$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$testRoot = Join-Path $projectRoot 'local-data/vita3k'
$runnerPath = Join-Path $testRoot 'runner/Vita3K.exe'
$pidPath = Join-Path $testRoot 'run-pid.txt'
if (-not (Test-Path -LiteralPath $runnerPath -PathType Leaf)) {
    throw 'Prepare the isolated runner with tools/prepare_vita3k.py first.'
}
$runnerPath = (Resolve-Path -LiteralPath $runnerPath).Path
if (Test-Path -LiteralPath $pidPath) {
    $previousPid = [int](Get-Content -LiteralPath $pidPath -Raw)
    $previousRun = Get-Process -Id $previousPid -ErrorAction SilentlyContinue
    if ($previousRun -and $previousRun.Path -eq $runnerPath) {
        throw 'The isolated Vita3K test is already running.'
    }
}
$testProcess = Start-Process -FilePath $runnerPath `
    -ArgumentList @('--frontend', 'sdl', '--keep-config', '--installed-path', 'VITANUM01') `
    -WorkingDirectory (Split-Path -Parent $runnerPath) -WindowStyle $(if ($Visible) { 'Normal' } else { 'Hidden' }) `
    -RedirectStandardOutput (Join-Path $testRoot 'emu-stdout.txt') `
    -RedirectStandardError (Join-Path $testRoot 'emu-stderr.txt') -PassThru
$testProcess.Id | Set-Content -LiteralPath $pidPath
$testProcess.PriorityClass = 'BelowNormal'
Write-Output ('Isolated Vita3K test PID: ' + $testProcess.Id)
$deadline = (Get-Date).AddSeconds($TimeoutSeconds)
while (-not $testProcess.WaitForExit(1000)) {
    if ((Get-Date) -gt $deadline) {
        # This handle belongs only to the process started above.
        $testProcess.Kill()
        Write-Output 'Stopped the isolated test at its time limit.'
        break
    }
}
$testProcess.WaitForExit()
Write-Output ('Vita3K process exit code: ' + $testProcess.ExitCode)
Write-Output ('Guest log: ' + (Join-Path $testRoot 'pref/ux0/data/VITAnum/boot.log'))
