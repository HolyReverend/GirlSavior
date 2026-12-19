[CmdletBinding()]
param(
    [string]$BuildRoot = "$PSScriptRoot/../Saved/Step78/Acceptance",
    [string]$EvidenceRoot = "$PSScriptRoot/../Saved/Step78Evidence/AcceptanceQA",
    [string]$BranchProfileResult,
    [ValidateSet('Walk', 'Contact', 'FreeStep', 'OccupyStep', 'Mixed', 'BranchPrepare', 'Branch')]
    [string[]]$Scenario = @('Walk', 'Contact', 'FreeStep', 'OccupyStep', 'Mixed', 'BranchPrepare', 'Branch')
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $BuildRoot).Path
$binary = (Resolve-Path -LiteralPath "$root/Win64Development/Archive/GirlSavior/Binaries/Win64/GirlSavior.exe").Path
$fingerprint = (Get-FileHash -LiteralPath $binary -Algorithm SHA256).Hash
$profiles = (New-Item -ItemType Directory -Force -Path "$root/QAProfiles").FullName
$evidence = (New-Item -ItemType Directory -Force -Path $EvidenceRoot).FullName

function Invoke-RiftWeaverScenario(
    [string]$Name, [string]$Map, [string]$UserDirectory, [string]$ProfileId,
    [string[]]$Extra, [string]$Marker, [int]$TimeoutMs = 65000
) {
    $timestamp = Get-Date -Format 'yyyyMMdd-HHmmss-fff'
    $report = (New-Item -ItemType Directory -Path "$evidence/$Name-$timestamp").FullName
    $log = Join-Path $report 'Game.log'
    $launch = @(
        $Map
        '-windowed', '-ResX=1280', '-ResY=720', '-ForceRes', '-RenderOffscreen'
        '-nosplash', '-unattended', '-NoCrashDialog', '-NoSound', '-d3d11', '-culture=ru'
        '-GirlSaviorWeaponCombatTest', "-GirlSaviorWeaponTestProfile=$ProfileId"
        ('"-UserDir={0}/"' -f $UserDirectory), ('"-abslog={0}"' -f $log)
    ) + $Extra
    $process = Start-Process -FilePath $binary -ArgumentList $launch -WorkingDirectory (Split-Path -Parent $binary) -WindowStyle Hidden -PassThru
    $null = $process.Handle
    $startedAt = [datetime]::UtcNow
    $completed = $process.WaitForExit($TimeoutMs)
    if (!$completed) {
        $process.Kill()
        $process.WaitForExit()
    }
    $frames = @(Get-ChildItem -LiteralPath $UserDirectory -Recurse -Filter '*.png' -File |
        Where-Object { $_.LastWriteTimeUtc -ge $startedAt })
    foreach ($frame in $frames) {
        Copy-Item -LiteralPath $frame.FullName -Destination $report
    }
    $markers = if (Test-Path -LiteralPath $log) {
        @(Select-String -LiteralPath $log -Pattern 'RiftWeaver78 |Expedition Torch:|PASSAGE62 (topology|spur=)|PASSAGE60 RESULT' | ForEach-Object Line)
    } else { @() }
    $result = [PSCustomObject]@{
        Scenario = $Name
        Map = $Map
        Passed = $completed -and $process.ExitCode -eq 0 -and [bool]($markers -match $Marker)
        Exited = $completed
        ExitCode = $process.ExitCode
        Frames = $frames.Count
        Markers = $markers
        Log = $log
        UserDirectory = $UserDirectory
        ProfileId = $ProfileId
        ExecutableSHA256 = $fingerprint
    }
    $result | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath "$report/Result.json" -Encoding UTF8
    $result
}

$runs = foreach ($case in $Scenario) {
    $stamp = Get-Date -Format 'yyyyMMdd-HHmmss-fff'
    $user = (New-Item -ItemType Directory -Path "$profiles/$case-$stamp").FullName
    $profile = [guid]::NewGuid().ToString('N')
    if ($case.StartsWith('Branch')) {
        $menu = '/Game/Maps/MainMenu'
        $seedArgs = @(
            '-Passage60Walk', '-Passage60Case=Liora', '-Passage62Check', '-Passage62Menu', '-Passage69Puzzles'
            '-Passage64Level=5', '-Passage60Taught', '-GirlSaviorCompactSeed=0'
            '-RiftWeaver78', '"-ExecCmds=t.MaxFPS 120"'
        )
        if ($BranchProfileResult) {
            $source = Get-Content -LiteralPath $BranchProfileResult -Raw | ConvertFrom-Json
            $matchingSource = if ($case -eq 'BranchPrepare') {
                $source.Scenario -like '*-Seed'
            } else {
                $source.Scenario -eq 'BranchPrepare'
            }
            if (!$source.Passed -or !$matchingSource) { throw 'Expected a successful branch profile source.' }
            $profile = ([guid]$source.ProfileId).ToString('N')
            New-Item -ItemType Directory -Path "$user/Saved" | Out-Null
            Copy-Item -LiteralPath "$($source.UserDirectory)/Saved/SaveGames" -Destination "$user/Saved" -Recurse
        } else {
            $seeded = Invoke-RiftWeaverScenario "$case-Seed" $menu $user $profile ($seedArgs + '-Puzzle69SaveStart') 'PASSAGE60 RESULT PASS .*New route ready for Continue' 110000
            $seeded
            if (!$seeded.Passed) { continue }
        }
        $branch = Invoke-RiftWeaverScenario $case $menu $user $profile @(
            '-RiftWeaver78', ('"-ExecCmds=t.MaxFPS 120,GirlSavior.TestRiftWeaver78 {0}"' -f $case)
        ) 'RiftWeaver78 RESULT PASS'
        $branch
        if ($case -eq 'Branch' -and $branch.Passed) {
            Invoke-RiftWeaverScenario 'BranchContinue' $menu $user $profile @(
                '-RiftWeaver78', '"-ExecCmds=t.MaxFPS 120,GirlSavior.TestRiftWeaver78 BranchContinue"'
            ) 'RiftWeaver78 RESULT PASS'
        }
        continue
    }
    $map = if ($case -eq 'Mixed') { 'RiftWeaverMixed' } else { 'RiftWeaverSolo' }
    Invoke-RiftWeaverScenario $case "/Game/Maps/TestMaps/$map" $user $profile @(
        ('"-ExecCmds=t.MaxFPS 120,GirlSavior.TestRiftWeaver78 {0}"' -f $case)
    ) 'RiftWeaver78 RESULT PASS'
}
$runs | Format-Table Scenario, Passed, Exited, ExitCode, Frames, Log -AutoSize
if ($runs.Passed -contains $false) { throw 'At least one packaged Rift Weaver scenario failed.' }
