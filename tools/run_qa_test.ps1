param(
    [ValidateRange(10,1800)][int]$TimeoutSeconds=60,
    [string]$Profile='local-data/vita3k-qa',
    [ValidateRange(0,6)][int]$EmulatorLogLevel=6
)
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$qa=[IO.Path]::GetFullPath((Join-Path $root $Profile))
$privateRoot=[IO.Path]::GetFullPath((Join-Path $root 'local-data'))+[IO.Path]::DirectorySeparatorChar
if (-not $qa.StartsWith($privateRoot,[StringComparison]::OrdinalIgnoreCase)) { throw 'QA profile must stay inside project local-data' }
$manifest=Get-Content -LiteralPath (Join-Path $qa 'profile.json') -Raw | ConvertFrom-Json
if ($manifest.mutable_data_shared -ne $false) { throw 'Independent QA data isolation has not been verified' }
$runner=(Resolve-Path -LiteralPath (Join-Path $qa 'runner/Vita3K.exe')).Path
$pidFile=Join-Path $qa 'run-pid.txt'
if (Test-Path -LiteralPath $pidFile) {
    $previousId=[int](Get-Content -LiteralPath $pidFile -Raw)
    $previous=Get-Process -Id $previousId -ErrorAction SilentlyContinue
    if ($previous -and $previous.Path -eq $runner) { throw 'The independent QA test is already running' }
}
# Discard requests/receipts from an ended process, never game/profile data.
# In-flight ownership is meaningful only within the current native QA session.
$qaData=Join-Path $qa 'pref/ux0/data/VITAnum'
foreach ($marker in @('qa-input.request','qa-input.accepted','qa-input.completed','qa-capture.request','qa-state.request','qa-battle.request','qa-bag.request','qa-menu.request','qa-encounter.request')) {
    $markerPath=Join-Path $qaData $marker
    if (Test-Path -LiteralPath $markerPath -PathType Leaf) { Remove-Item -LiteralPath $markerPath -ErrorAction Stop }
}
$process=Start-Process -FilePath $runner -ArgumentList @('--frontend','sdl','--keep-config','--log-level',"$EmulatorLogLevel",'--installed-path','VITANUM01') -WorkingDirectory (Split-Path -Parent $runner) -WindowStyle Hidden -RedirectStandardOutput (Join-Path $qa 'stdout.txt') -RedirectStandardError (Join-Path $qa 'stderr.txt') -PassThru
$process.PriorityClass='BelowNormal'
$process.Id | Set-Content -LiteralPath $pidFile
Write-Output ('Independent QA PID: '+$process.Id)
$deadline=(Get-Date).AddSeconds($TimeoutSeconds)
while (-not $process.WaitForExit(1000)) {
    if ((Get-Date) -gt $deadline) { $process.Kill(); $process.WaitForExit(); Write-Output 'Stopped the bounded QA run';break }
}
Write-Output ('QA exit code: '+$process.ExitCode)
