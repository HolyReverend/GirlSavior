[CmdletBinding()]
param(
    [string]$BuildRoot = "$PSScriptRoot/../Saved/Step77/Playtest",
    [string]$EvidenceRoot = "$PSScriptRoot/../Saved/Step77Evidence/QA",
    [ValidateSet('Solo', 'Mixed', 'Occupy', 'Room', 'Blocked', 'Cadence')]
    [string[]]$Scenario = @('Solo', 'Mixed', 'Occupy', 'Room', 'Blocked', 'Cadence')
)

$ErrorActionPreference = 'Stop'
$build = (Resolve-Path -LiteralPath $BuildRoot).Path
$binary = (Resolve-Path -LiteralPath "$build/Win64Development/Archive/GirlSavior/Binaries/Win64/GirlSavior.exe").Path
$fingerprint = (Get-FileHash -LiteralPath $binary -Algorithm SHA256).Hash
$profiles = (New-Item -ItemType Directory -Force -Path "$build/QAProfiles").FullName
$evidence = (New-Item -ItemType Directory -Force -Path $EvidenceRoot).FullName
$runs = foreach ($case in $Scenario) {
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss-fff'
    $report = (New-Item -ItemType Directory -Path "$evidence/$case-$stamp").FullName
    $user = (New-Item -ItemType Directory -Path "$profiles/$case-$stamp").FullName
    $log = Join-Path $report 'Game.log'
    $profile = [guid]::NewGuid().ToString('N')
    $map = if ($case -eq 'Mixed') { 'BurrowerBranch' } else { 'BurrowerSolo' }
    $launch = @(
        "/Game/Maps/TestMaps/$map"
        '-windowed', '-ResX=1280', '-ResY=720', '-ForceRes', '-RenderOffscreen'
        '-nosplash', '-unattended', '-NoCrashDialog', '-NoSound', '-d3d11', '-culture=ru'
        '-GirlSaviorWeaponCombatTest', "-GirlSaviorWeaponTestProfile=$profile"
        ('"-UserDir={0}/"' -f $user), ('"-abslog={0}"' -f $log)
        ('"-ExecCmds=t.MaxFPS 120,GirlSavior.TestBurrower {0}"' -f $case)
    )
    $process = Start-Process -FilePath $binary -ArgumentList $launch -WorkingDirectory (Split-Path -Parent $binary) -WindowStyle Hidden -PassThru
    $null = $process.Handle
    $completed = $process.WaitForExit(65000)
    if (!$completed) {
        $process.Kill()
        $process.WaitForExit()
    }
    $frames = @(Get-ChildItem -LiteralPath $user -Recurse -Filter '*.png' -File)
    foreach ($frame in $frames) {
        Copy-Item -LiteralPath $frame.FullName -Destination $report
    }
    $markers = if (Test-Path -LiteralPath $log) {
        @(Select-String -LiteralPath $log -Pattern 'Burrower77 (RESULT|active|mark |arrival |cancelled |room-change|swipe-start|killed rising|next )|Expedition Torch:' |
            ForEach-Object Line)
    } else { @() }
    $result = [PSCustomObject]@{
        Scenario = $case
        Map = $map
        Passed = $completed -and $process.ExitCode -eq 0 -and [bool]($markers -match 'Burrower77 RESULT PASS')
        Exited = $completed
        ExitCode = $process.ExitCode
        Frames = $frames.Count
        Markers = $markers
        Log = $log
        ExecutableSHA256 = $fingerprint
    }
    $result | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath "$report/Result.json" -Encoding UTF8
    $result
}
$runs | Format-Table Scenario, Map, Passed, Exited, ExitCode, Frames, Log -AutoSize
if ($runs.Passed -contains $false) { throw 'At least one packaged Burrower scenario failed.' }
