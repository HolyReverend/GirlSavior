# Verify the Camp door flow and prepare isolated saves for a cold Continue.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Label,
    [Parameter(Mandatory)][ValidateSet('PIE','Game','Win64')][string]$Mode,
    [string]$PackagedExe,
    [ValidateSet('Gathering','Liora','Hunt','Recon','Borderland','Vault','Guardroom','VaultReplay','GuardroomReplay')]
    [string[]]$Case,
    [ValidateRange(1,10)][int]$Level = 10,
    [int]$Seed = 0,
    [string]$ExpectedModuleHash,
    [ValidateSet('Start','Gate','Plates','Side')][string]$Focus,
    [switch]$Thirty,
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$ColdSource,
    [switch]$Pair,
    [switch]$PlatesFirst,
    [switch]$Claim,
    [ValidateSet('ShortHunt','ShortGathering','LongRescue')][string]$LegacySave
)

$ErrorActionPreference = 'Stop'
if (($Mode -eq 'Win64') -ne [bool]$PackagedExe) { throw 'Win64 requires the packaged game executable.' }
if ($LegacySave -and ($Mode -ne 'Win64' -or $Case -or $ColdSource -or $Focus -or $Thirty)) {
    throw 'Legacy save checks select their own Win64 case and fixture.'
}
if ($ColdSource -and ($Mode -ne 'Win64' -or $Focus -or $Thirty)) {
    throw 'Cold Continue copies a previously prepared campaign into the packaged build.'
}
if (($Pair -and !$ColdSource) -or (($PlatesFirst -or $Claim) -and !$Pair)) {
    throw 'Pair verification requires a cold source. Use Pair to choose solve order or claim rewards.'
}
if ($Thirty -and $Case -and @($Case | Where-Object { $_ -ne 'Hunt' }).Count) {
    throw 'The synthetic 30-room fixture uses the Hunt card.'
}

$projectRoot = Split-Path -Parent $PSScriptRoot
$saved = Join-Path $projectRoot 'Saved'
$batch = Join-Path $saved "Step69Evidence/QA/$Label"
$editor = $Mode -ne 'Win64'
$exe = if ($editor) { 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' }
    else { (Resolve-Path -LiteralPath $PackagedExe).Path }
$module = if ($editor) { Join-Path $projectRoot 'Binaries/Win64/UnrealEditor-GirlSavior.dll' } else { $exe }
$moduleHash = (Get-FileHash -LiteralPath $module).Hash
if ($ExpectedModuleHash -and $moduleHash -ne $ExpectedModuleHash) { throw 'The supplied hash does not match the test executable.' }
if (Test-Path -LiteralPath $batch) { throw 'Choose a fresh QA label.' }
if ($editor -and (Get-Process UnrealEditor, UnrealEditor-Cmd -ErrorAction SilentlyContinue)) {
    throw 'Close the live Editor before running a separate Editor process.'
}

$maxRooms = [ordered]@{
    Gathering = 33; Liora = 50; Hunt = 46; Recon = 38; Borderland = 33
    Vault = 42; Guardroom = 42; VaultReplay = 33; GuardroomReplay = 33
}
$caseNames = if ($Case) { @($Case | Select-Object -Unique) } else { @($maxRooms.Keys) }
if ($Thirty) { $caseNames = @('Hunt') }
if ($ColdSource -and !$Case) {
    $sources = Get-Content -Raw -LiteralPath "$saved/Step69Evidence/QA/$ColdSource/Results.json" | ConvertFrom-Json
    $caseNames = @($sources | Where-Object Status -EQ 'Pass' | ForEach-Object Case)
    if (!$caseNames.Count -or @($caseNames | Where-Object { !$maxRooms.Contains($_) }).Count) {
        throw 'Cold Continue requires at least one passing source case.'
    }
}
$historical = $null
$sourceBanks = @()
if ($LegacySave) {
    switch ($LegacySave) {
        'ShortHunt' { $historical = 'RefactorAll-Minimum-Hunt'; $caseNames = @('Hunt') }
        'ShortGathering' { $historical = 'RefactorAll-Minimum-Gathering'; $caseNames = @('Gathering') }
        'LongRescue' { $historical = 'RefactorAll-Maximum-Taught'; $caseNames = @('Liora') }
    }
    $review = Join-Path $saved "Step62Evidence/$historical"
    $fixture = Join-Path $saved "Seamless62/$historical/Saved/SaveGames"
    $original = Get-Content -Raw -LiteralPath "$review/Launch.json" | ConvertFrom-Json
    $profileMatch = @($original.Arguments | Where-Object { $_ -match '^-GirlSaviorWeaponTestProfile=[a-fA-F0-9]{32}$' })
    if ($profileMatch.Count -ne 1 -or !(Select-String -Quiet -LiteralPath "$review/Walk.log" -SimpleMatch 'PASSAGE60 RESULT PASS Camp return with suspension')) {
        throw 'Pre-change fixture evidence does not establish a suspended campaign.'
    }
    $sourceProfile = $profileMatch[0].Split('=')[1]
    $sourceBanks = @(Get-ChildItem -LiteralPath $fixture -File -Filter "E1_CampaignTest_${sourceProfile}_*.sav")
    if (!$sourceBanks.Count -or @($sourceBanks | Where-Object Attributes -Match 'ReparsePoint').Count) {
        throw 'Pre-change isolated save files are missing or linked.'
    }
    $originalTopology = @(Select-String -LiteralPath "$review/Walk.log" -SimpleMatch 'PASSAGE62 topology' | ForEach-Object Line)
    if ($originalTopology.Count -ne 1 -or $originalTopology[0] -notmatch 'run=(\w+) route=(\w+) seed=(-?\d+) rooms=(\d+)') {
        throw 'Pre-change fixture has no unique route fingerprint.'
    }
    $originalRun, $originalRoute, $Seed, $legacyRooms = $Matches[1], $Matches[2], [int]$Matches[3], [int]$Matches[4]
}

New-Item -ItemType Directory -Path $batch -Force | Out-Null
$results = [Collections.Generic.List[object]]::new()
foreach ($caseName in $caseNames) {
    $run = Join-Path $batch $caseName
    New-Item -ItemType Directory -Path $run | Out-Null
    $log = "$run/Walk.log"
    $times = [Diagnostics.Stopwatch]::StartNew()
    $result = [ordered]@{ Case = $caseName; Status = 'Failed'; Log = $log }

    $caseSeed = $Seed
    $caseLevel = $Level
    $caseBanks = $sourceBanks
    $sourceLabel = $historical
    $sourceTopology = if ($LegacySave) { $originalTopology[0] } else { $null }
    $profile = if ($LegacySave) { $sourceProfile } else { [guid]::NewGuid().ToString('N') }
    if ($ColdSource) {
        $source = "$saved/Step69Evidence/QA/$ColdSource/$caseName"
        $original = Get-Content -Raw -LiteralPath "$source/Launch.json" | ConvertFrom-Json
        $sourceLog = "$source/Walk.log"
        if ($original.Case -ne $caseName -or $original.Profile -notmatch '^[a-fA-F0-9]{32}$' -or
            !(Select-String -Quiet -LiteralPath $sourceLog -Pattern 'PASSAGE60 RESULT PASS (New route ready for Continue|Puzzle69 seeded room checkpoint)$')) {
            throw 'Cold Continue requires a passing prepared save for this mission.'
        }
        $originalTopology = @(Select-String -LiteralPath $sourceLog -SimpleMatch 'PASSAGE62 topology' | ForEach-Object Line)
        if ($originalTopology.Count -eq 1) { $sourceTopology = $originalTopology[0] }
        elseif ($originalTopology.Count -eq 0 -and $original.Pair) { $sourceTopology = $original.SourceTopology }
        if ($sourceTopology -notmatch 'run=(\w+) route=(\w+) seed=(-?\d+) rooms=(\d+)') {
            throw 'Cold Continue source has no unique route fingerprint.'
        }
        $originalRun, $originalRoute, $caseSeed, $legacyRooms = $Matches[1], $Matches[2], [int]$Matches[3], [int]$Matches[4]
        $caseLevel = $original.Level
        $profile = $original.Profile
        $sourceLabel = $ColdSource
        $caseBanks = @(Get-ChildItem -LiteralPath "$source/Saved/SaveGames" -File -Filter "E1_CampaignTest_${profile}_*.sav")
        if (!$caseBanks.Count -or @($caseBanks | Where-Object Attributes -Match 'ReparsePoint').Count) {
            throw 'Cold Continue isolated save files are missing or linked.'
        }
        $sourceRoom = $null
        if ($original.Pair -or ($original.Focus -and $original.Focus -ne 'Start')) {
            $published = (Select-String -LiteralPath $sourceLog -SimpleMatch 'PASSAGE62 spur=' | Select-Object -Last 1).Line
            if ($published -notmatch 'spur=(.+)\.Entry\.[^ ]+ result=') { throw 'Missing seeded entry marker.' }
            $sourceRoom = $Matches[1]
        }
    }

    $arguments = @('-Passage60Walk', "-Passage60Case=$caseName", '-Passage62Check',
        "-GirlSaviorCompactSeed=$caseSeed", '-unattended', '-nosplash', '-NoCrashDialog', '-ForceLogFlush',
        '-windowed', '-RenderOffscreen', '-ForceRes', '-ResX=1280', '-ResY=720', '-d3d11', '-culture=ru',
        '-ExecCmds=t.MaxFPS 120,t.MaxFPS', "-UserDir=$run/", "-abslog=$log", "-GirlSaviorWeaponTestProfile=$profile")
    if ($LegacySave -or $ColdSource) {
        New-Item -ItemType Directory -Path "$run/Saved/SaveGames" -Force | Out-Null
        foreach ($file in $caseBanks) { Copy-Item -LiteralPath $file.FullName -Destination "$run/Saved/SaveGames" }
        $arguments += '-Passage60Source'
        if ($ColdSource) { $arguments += '-Passage69Puzzles' }
        if ($Pair) {
            $arguments += '-Puzzle69Pair'
            if ($PlatesFirst) { $arguments += '-PlatesFirst' }
            if ($Claim) { $arguments += '-Puzzle69Claim' }
        }
    } else {
        $arguments += @('-Passage69Puzzles', "-Passage64Level=$caseLevel")
        if ($Focus -eq 'Start') { $arguments += '-Puzzle69SaveStart' }
        elseif ($Focus) { $arguments += "-Puzzle69Focus=$Focus" }
        if ($Thirty) { $arguments += '-Puzzle69Thirty' }
        if ($caseName -eq 'Liora') { $arguments += '-Passage60Taught' }
    }
    if ($Mode -eq 'PIE') {
        $config = "$run/Saved/Config/WindowsEditor"
        New-Item -ItemType Directory -Force -Path $config | Out-Null
        @('[/Script/UnrealEd.EditorLoadingSavingSettings]', 'bAutoSaveEnable=False',
            '[/Script/UnrealEd.LevelEditorPlaySettings]', 'LastExecutedPlayModeType=PlayMode_InEditorFloating',
            'NewWindowWidth=1280', 'NewWindowHeight=720', 'GameGetsMouseControl=True') |
            Set-Content -LiteralPath "$config/EditorPerProjectUserSettings.ini"
        $arguments += "-ExecutePythonScript=$PSScriptRoot/StartRosterPIE.py"
    } elseif ($Mode -eq 'Game') {
        $arguments += @('-game', '-NullRHI', '-nosound')
    }
    if ($editor) {
        $arguments = @("$projectRoot/GirlSavior.uproject", '/Game/Maps/SeamlessWorld') + $arguments + @(
            '-nop4', '-NoLiveCoding', '-NoTurnkey', '-NoAssetRegistryCache',
            '-DisablePlugins=ModelContextProtocol,UnrealCanvas',
            '-ini:Engine:[/Script/PythonScriptPlugin.PythonScriptPluginSettings]:bRunPipInstallOnStartup=False')
    } else {
        $arguments += '-Passage62Menu'
    }

    $launch = [Diagnostics.ProcessStartInfo]::new($exe)
    $launch.UseShellExecute = $false
    $launch.CreateNoWindow = $true
    $launch.RedirectStandardOutput = $true
    $launch.RedirectStandardError = $true
    $launch.WorkingDirectory = Split-Path -Parent $exe
    foreach ($argument in $arguments) { $launch.ArgumentList.Add($argument) }
    [ordered]@{ Mode = $Mode; Binary = $exe; ModuleHash = $moduleHash; Profile = $profile; Case = $caseName
        Level = $caseLevel; Seed = $caseSeed; Source = $sourceLabel; SourceTopology = $sourceTopology; Arguments = $arguments
        Focus = $Focus; Thirty = [bool]$Thirty; Pair = [bool]$Pair; PlatesFirst = [bool]$PlatesFirst; Claim = [bool]$Claim
        SourceBankHashes = @($caseBanks | ForEach-Object { (Get-FileHash -LiteralPath $_.FullName).Hash })
    } | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath "$run/Launch.json"

    try {
        $process = [Diagnostics.Process]::Start($launch)
        $stdout = $process.StandardOutput.ReadToEndAsync()
        $stderr = $process.StandardError.ReadToEndAsync()
        try {
            if (!$process.WaitForExit(220000)) {
                $process.Kill()
                $process.WaitForExit()
                throw 'Timed out before normal exit.'
            }
            $result.ExitCode = $process.ExitCode
        } finally {
            $process.Dispose()
            $stdout.GetAwaiter().GetResult() | Set-Content -LiteralPath "$run/Stdout.txt"
            $stderr.GetAwaiter().GetResult() | Set-Content -LiteralPath "$run/Stderr.txt"
        }
        $result.Topology = @(Select-String -LiteralPath $log -SimpleMatch 'PASSAGE62 topology' | ForEach-Object Line)
        $result.Puzzles = @(Select-String -LiteralPath $log -SimpleMatch 'Puzzle69 rooms=' | ForEach-Object Line)
        $result.ProbeResult = (Select-String -LiteralPath $log -SimpleMatch 'PASSAGE60 RESULT' | Select-Object -Last 1).Line
        $goal = if ($Pair) { 'Puzzle69 seeded room checkpoint' }
            elseif ($ColdSource) { 'Puzzle69 cold Continue' }
            elseif ($Focus -eq 'Start') { 'New route ready for Continue' }
            elseif ($Focus) { 'Puzzle69 seeded room checkpoint' }
            else { 'Camp return with suspension' }
        if ($result.ExitCode -ne 0 -or $result.ProbeResult -notlike "*PASSAGE60 RESULT PASS $goal") {
            throw "Expected $goal. Probe result is '$($result.ProbeResult)'."
        }
        if ($Pair) {
            $result.PublishedCheckpoint = (Select-String -LiteralPath $log -SimpleMatch 'PASSAGE62 spur=' | Select-Object -Last 1).Line
            if ($result.PublishedCheckpoint -notmatch 'spur=(.+)\.Entry\.[^ ]+ result=') {
                throw 'Missing checkpoint marker after solving the two puzzles.'
            }
            $result.SourceTopology = $sourceTopology
        }
        if (!$Pair -or $result.Topology.Count) {
            if ($result.Topology.Count -ne 1 -or $result.Topology[0] -notmatch 'run=(\w+) route=(\w+) seed=(-?\d+) rooms=(\d+)') {
                throw 'The route topology is missing or ambiguous.'
            }
            $actualRun, $actualRoute, $actualSeed, $rooms = $Matches[1], $Matches[2], [int]$Matches[3], [int]$Matches[4]
            if ($actualSeed -ne $caseSeed) { throw "Expected seed $caseSeed and observed $actualSeed." }
            if (($LegacySave -or $ColdSource) -and ($actualRun -ne $originalRun -or $actualRoute -ne $originalRoute -or $rooms -ne $legacyRooms)) {
                throw 'Continue changed the run ID or frozen layout.'
            }
        }
        if ($LegacySave -or $ColdSource) {
            if (!(Select-String -Quiet -LiteralPath $log -Pattern 't.MaxFPS = "120"')) { throw 'Missing effective cap query.' }
            if ($ColdSource -and !$Pair) {
                $result.Restored = (Select-String -LiteralPath $log -SimpleMatch 'Puzzle69 restored run=' | Select-Object -Last 1).Line
                if ($result.Restored -notmatch "Puzzle69 restored run=$actualRun rooms=$rooms marker=(\S+) puzzles=[1-9]\d*\s+capFPS=120(?:\s|$)") {
                    throw 'Missing restored marker, puzzle count or effective 120 FPS cap.'
                }
                if ($sourceRoom -and $Matches[1] -ne $sourceRoom) { throw 'Continue restored a different room.' }
            }
        } else {
            if ($Thirty -and $rooms -ne 30) { throw "Expected the synthetic 30-room route, got $rooms rooms." }
            if (!$Thirty -and $caseLevel -eq 10 -and $rooms -ne $maxRooms[$caseName]) { throw "Unexpected maximum-level size $rooms." }
            $gateCount = [int]($rooms -ge 30)
            if ($result.Puzzles.Count -ne 1 -or
                $result.Puzzles[0] -notmatch "Puzzle69 rooms=$rooms gates=$gateCount terminals=[1-9]\d*\s+capFPS=120(?:\s|$)") {
                throw 'Missing verified puzzle counts or effective 120 FPS cap.'
            }
        }
        if ($Mode -ne 'Game') {
            $result.Captures = @(Get-ChildItem -LiteralPath "$run/Saved/Passage60" -Filter '*.png' -File).Name
            if ($Pair -and $result.Captures -notcontains '69Solved.png') { throw 'The pair run is missing its solved capture.' }
            if ($ColdSource -and !$Pair -and $result.Captures -notcontains '69Preview.png') { throw 'Cold Continue is missing the preview capture.' }
            if (!$ColdSource -and $result.Captures.Count -lt 3) { throw 'Rendering evidence is incomplete.' }
        }
        $result.Status = 'Pass'
    } catch {
        $result.Error = $_.Exception.Message
    } finally {
        $result.Seconds = [Math]::Round($times.Elapsed.TotalSeconds, 2)
        $results.Add($result)
        ConvertTo-Json -InputObject @($results.ToArray()) -Depth 5 | Set-Content -LiteralPath "$batch/Results.json"
        Write-Host "$Label $caseName $($result.Status) $($result.Error)"
    }
}
if ($moduleHash -ne (Get-FileHash -LiteralPath $module).Hash) { throw 'The tested binary changed during the roster run.' }
if ($results.Status -contains 'Failed') { throw "Roster cases failed. See $batch/Results.json" }
