param(
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9-]+$')][string]$Label,
    [Parameter(Mandatory)][ValidateSet('EditorGame','PIE','Win64')][string]$Mode,
    [Parameter(Mandatory)][ValidateSet('Lesson','Liora','Recon')][string]$Fixture,
    [Parameter(Mandatory)][ValidatePattern('^[a-fA-F0-9]{64}$')][string]$ExpectedSha256,
    [Parameter(Mandatory)][ValidateSet('Authored','Generated','Fallback','PuzzleFallback','ResumeMenu','ResumeTable','InitialWrite',
        'Recovery','Reject','WriteFirst','ResumeFirst','ResumeSecond','ResumeReport','Retreat',
        'RenderedArrival','RenderedLesson','RenderedLessonAssisted','RenderedBranches','RenderedFinish','RenderedFinishAssisted',
        'RenderedSurvey','RenderedRetreat','RenderedAbyssFloor','RenderedAbyssGate','RenderedFloorArrival',
        'RenderedMenu','RenderedTable','RenderedChargeAssist','RenderedGatePreview')][string]$Scenario,
    [string]$Executable,
    [ValidatePattern('^[a-fA-F0-9]{64}$')][string]$ExpectedMaterialSha256,
    [ValidatePattern('^[a-zA-Z0-9-]+$')][string]$Prior,
    [ValidatePattern('^[a-zA-Z0-9-]+/[a-zA-Z0-9-]+$')][string]$Captured,
    [ValidateSet('Authored34','Generated34','Puzzle35')][string]$Historical,
    [Nullable[int]]$Seed,
    [ValidateSet('Geometry','GeometryNoFallback','MissingGate','Readiness')][string]$Fault,
    [ValidateSet(0,14,15,17,18)][int]$ExpectedPath = 0,
    [ValidateSet('Quiet','Risk')][string]$Branch = 'Quiet',
    [ValidateSet('None','Side','Blocking')][string]$Puzzle,
    [ValidateSet('NestedArches','BentCourses','RisingBench','InvertedBay')][string]$Anomaly,
    [switch]$CameraWallOverlap,
    [switch]$CameraWallRegression,
    [switch]$WarnAfterResume,
    [switch]$NullRHI,
    [switch]$RenderOffscreen
)
$ErrorActionPreference = 'Stop'
$reconScenarios = @('WriteFirst','ResumeFirst','ResumeSecond','ResumeReport','Retreat')
$isReconScenario = $Scenario -in $reconScenarios
$isRendered = $Scenario.StartsWith('Rendered')
$isReadOnly = $Scenario -in @('ResumeMenu','ResumeTable','RenderedMenu','RenderedTable')
if (($Mode -eq 'PIE') -ne $isRendered -or ($isRendered -and ($NullRHI -or $RenderOffscreen)) -or
    ($isReconScenario -and $Fixture -ne 'Recon')) {
    throw 'The requested mode, scenario, and fixture do not match.'
}
if (($isReadOnly -or $Scenario -in @('ResumeFirst','ResumeSecond','ResumeReport')) -and !$Prior -and !$Historical -and !$Captured) {
    throw 'Cold cases require a prior isolated case with verified evidence.'
}
if ($Historical -and ($Prior -or $Captured -or !$isRendered -or !$isReadOnly)) {
    throw 'Only one historical rendered restore fixture may be selected.'
}
if ($Captured -and ($Prior -or $Historical -or (!$isReadOnly -and $Scenario -ne 'RenderedChargeAssist') -or $Fixture -eq 'Lesson')) {
    throw 'A captured checkpoint supports one native cold read with a matching pilot.'
}
$caseRoot = $PSScriptRoot
$projectRoot = (Resolve-Path -LiteralPath (Join-Path $caseRoot '../../..')).Path
$project = Join-Path $projectRoot 'GirlSavior.uproject'
$editor = 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe'
if ($Mode -eq 'Win64') {
    $runtime = (Resolve-Path -LiteralPath $Executable).Path
    if ($runtime.Replace('\','/') -notlike '*/GirlSavior/Binaries/Win64/GirlSavior.exe') {
        throw 'Use the Win64 Development executable inside the staged project.'
    }
    $fingerprintFile = $runtime
} else {
    $runtime = $editor
    $fingerprintFile = Join-Path $projectRoot 'Binaries/Win64/UnrealEditor-GirlSavior.dll'
}
$binary = (Get-FileHash -LiteralPath $fingerprintFile).Hash
if ($binary -cne $ExpectedSha256.ToUpperInvariant()) { throw "Assigned binary mismatch: $fingerprintFile" }
if ($ExpectedMaterialSha256) {
    $material = Join-Path $projectRoot 'Content/Art/Materials/Expeditions/M_AbyssDoor.uasset'
    if ((Get-FileHash -LiteralPath $material).Hash -cne $ExpectedMaterialSha256.ToUpperInvariant()) {
        throw "Assigned material mismatch: $material"
    }
}
$output = Join-Path $caseRoot $Label
if (Test-Path -LiteralPath $output) { throw "Use a fresh case label: $output" }

function Read-BankFingerprints([string]$SaveDirectory, [string]$ProfileId) {
    $pattern = 'CampaignTest_{0}_?.sav' -f $ProfileId
    foreach ($item in @(Get-ChildItem -LiteralPath $SaveDirectory -Filter $pattern -File | Sort-Object Name)) {
        $bytes = [IO.File]::ReadAllBytes($item.FullName)
        if ($bytes.Length -lt 40 -or [Text.Encoding]::ASCII.GetString($bytes, 0, 4) -cne 'GSAV' -or
            [BitConverter]::ToInt32($bytes, 32) -ne $bytes.Length - 40) {
            throw "Unexpected campaign bank header: $($item.FullName)"
        }
        [pscustomobject]@{
            File = $item.Name
            Schema = [BitConverter]::ToInt32($bytes, 4)
            Generation = [BitConverter]::ToInt64($bytes, 8)
            Campaign = (@(16, 20, 24, 28) | ForEach-Object { '{0:X8}' -f [BitConverter]::ToUInt32($bytes, $_) }) -join ''
            SHA256 = [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($bytes))
        }
    }
}

$source = $null
$sourceRows = @()
$profile = [Guid]::NewGuid().ToString('N')
$expected = @()
$priorEvidence = $null
if ($Prior) {
    $previous = Join-Path $caseRoot $Prior
    $state = Get-Content -Raw -LiteralPath "$previous/Case.json" | ConvertFrom-Json
    if ($state.Status -ne 'Pass' -or $state.Fixture -ne $Fixture) { throw 'Prior case did not verify the selected fixture.' }
    $profile = $state.Profile
    $source = Join-Path $previous 'User/Saved/SaveGames'
    $expected = @($state.BanksAfter.SHA256)
    $priorEvidence = Join-Path $previous 'Result.json'
} elseif ($Captured) {
    $previous = Join-Path $caseRoot $Captured
    $state = Get-Content -Raw -LiteralPath (Join-Path $previous 'Fixture.json') | ConvertFrom-Json
    $expectedMission = if ($Fixture -eq 'Recon') { 'Reconnaissance.Borderland' } else { 'Rescue.Liora' }
    if ($state.mission -cne $expectedMission) { throw 'Captured checkpoint does not match the selected pilot.' }
    $profile = $state.profile
    $source = Join-Path $previous 'Banks'
    $expected = @($state.banks.PSObject.Properties.Value.sha256)
    if ($isRendered) { $priorEvidence = Join-Path $previous 'Result.json' }
} elseif ($Historical) {
    $relative = @{
        'Authored34'='SmallExpeditionRooms/34/QA/PIE-Lesson01'
        'Generated34'='SmallExpeditionRooms/34/QA/PIE-Ordinary02'
        'Puzzle35'='MediumExpeditionRooms/35/QA/PIE-MenuPlates01'
    }[$Historical]
    $previous = Join-Path (Join-Path $projectRoot 'Saved') $relative
    $priorEvidence = Join-Path $previous 'Result.json'
    $state = Get-Content -Raw -LiteralPath $priorEvidence | ConvertFrom-Json
    $expectedCard = if ($Fixture -eq 'Lesson') { 'LioraLesson' } else { 'LioraGenerated' }
    if (!$state.verified -or $state.card -cne $expectedCard) { throw 'Historical evidence does not match the selected card.' }
    $profile = $state.profile
    $source = Join-Path $previous 'User/Saved/SaveGames'
    $expected = @($state.after.PSObject.Properties.Value.sha256)
} else {
    switch ($Fixture) {
        'Liora' {
            $profile = 'fd73211fca5a4b19af8b3509c3ff0a48'
            $source = Join-Path $projectRoot 'Saved/ExpeditionRoomFormation/36/PIE/Ordinary-Liora/User/Saved/SaveGames'
            $expected = @('AB2BFBD392EC5A95478EAB0117C0E69B9280DD31264D0FF6F5FB5943921237EB')
        }
        'Recon' {
            $profile = '235e645c58c14144bc983089929c5574'
            $source = Join-Path $projectRoot 'Saved/RegionsAndReconnaissance/20D/QAReconnaissance/Campaign01/Main/BuyTable/Banks'
            $expected = @('3D0DFB7F7E7400924AE7011E78BF79D5A2103237E31D5720A5C03A6D3768D3F0',
                '5722130A11F838C56D96EEF718FE64CADF06ED2CD8FA4127DD12BFE0D72BC097')
        }
    }
}
if ($source) {
    $sourceRows = @(Read-BankFingerprints $source $profile | Where-Object SHA256 -in $expected)
    if ($sourceRows.Count -ne $expected.Count) { throw "Source bank does not match the retained hashes: $source" }
}

$userRoot = Join-Path $output 'User'
$temp = Join-Path $output 'Temp'
$save = Join-Path $userRoot 'Saved/SaveGames'
$config = Join-Path $userRoot 'Saved/Config/WindowsEditor'
New-Item -ItemType Directory -Path $temp,$save,$config | Out-Null
foreach ($row in $sourceRows) { Copy-Item -LiteralPath (Join-Path $source $row.File) -Destination $save }
if ($isReconScenario -and $Prior) {
    $witness = Join-Path $userRoot 'ReconnaissanceProbe'
    New-Item -ItemType Directory -Path $witness | Out-Null
    foreach ($name in @('WriteFirst','ResumeFirst','ResumeSecond')) {
        $retained = Join-Path $previous "User/ReconnaissanceProbe/$name.txt"
        if (Test-Path -LiteralPath $retained) { Copy-Item -LiteralPath $retained -Destination $witness }
    }
}
@(
    '[/Script/UnrealEd.EditorLoadingSavingSettings]'
    'bAutoSaveEnable=False'
    'bRestoreOpenAssetTabsOnRestart=False'
    '[/Script/UnrealEd.EditorPerformanceSettings]'
    'bThrottleCPUWhenNotForeground=False'
    'bDisableRealtimeViewportsInRemoteSessions=False'
    '[/Script/UnrealEd.LevelEditorPlaySettings]'
    'GameGetsMouseControl=True'
    '[/Script/ModelContextProtocol.ModelContextProtocolSettings]'
    'bAutoStartServer=False'
) | Set-Content -LiteralPath (Join-Path $config 'EditorPerProjectUserSettings.ini')

$banksBefore = @(Read-BankFingerprints $save $profile)
$map = if ($Scenario -in @('ResumeMenu','RenderedMenu','RenderedChargeAssist')) { '/Game/Maps/MainMenu' } else { '/Game/Maps/TestMaps/CampPrototype' }
$log = if ($isRendered) { Join-Path $output 'Editor.log' } else { Join-Path $output 'Game.log' }
$arguments = @($map,'-unattended','-NoSplash','-NoSound','-NoCrashDialog','-windowed','-ForceRes','-ForceLogFlush',
    '-ResX=1280','-ResY=720','-culture=ru','-ExecCmds=t.MaxFPS 60',
    "-UserDir=$userRoot","-abslog=$log","-GirlSaviorWeaponTestProfile=$profile")
if ($Mode -ne 'Win64') {
    $arguments = @($project) + $arguments + @('-d3d11','-nop4','-NoLiveCoding','-DisablePlugins=ModelContextProtocol,UnrealCanvas',
        '-SkipZenStore','-NoZenAutoLaunch','-NoTurnkey','-DDC=(EnginePak=InstalledEnginePak,Local)',
        "-LocalDataCachePath=$(Join-Path $projectRoot 'Saved/SurfaceAudit15/PIE/DDC')",
        '-ini:Engine:[/Script/PythonScriptPlugin.PythonScriptPluginSettings]:bRunPipInstallOnStartup=False')
    if ($Mode -eq 'EditorGame') { $arguments += '-game' }
}
if ($NullRHI) { $arguments += '-NullRHI' }
if ($RenderOffscreen) { $arguments += '-RenderOffscreen' }
if ($null -ne $Seed) { $arguments += "-GirlSaviorCompactSeed=$Seed" }
if ($Fault) { $arguments += "-GirlSaviorCompactFault=$Fault" }
if ($isReconScenario) {
    $arguments += "-GirlSaviorReconnaissancePackageProbe=$Scenario"
    if ($Fault -eq 'Geometry') { $arguments += '-GirlSaviorReconnaissanceExpectAuthoredSurvey' }
} elseif (!$isRendered) {
    $arguments += "-GirlSaviorGeneratedTableProbe=$Scenario"
    if ($Scenario -in @('Fallback','PuzzleFallback')) { $arguments += '-GirlSaviorExportExpeditionLayout' }
    if ($Fixture -eq 'Recon') { $arguments += '-GirlSaviorGeneratedTableProbeMission=Reconnaissance.Borderland' }
    if ($ExpectedPath) { $arguments += "-GirlSaviorGeneratedTableProbePath=$ExpectedPath" }
    if ($Puzzle) { $arguments += "-GirlSaviorGeneratedTableProbePuzzle=$Puzzle" }
}
$start = [Diagnostics.ProcessStartInfo]::new($runtime)
$start.UseShellExecute = $false
$start.CreateNoWindow = $true
$start.WindowStyle = [Diagnostics.ProcessWindowStyle]::Hidden
$start.WorkingDirectory = Split-Path -Parent $runtime
$start.Environment['TEMP'] = $temp
$start.Environment['TMP'] = $temp
if ($isRendered) {
    $script = Join-Path $caseRoot 'RenderedCompact.py'
    $arguments += @("-ExecutePythonScript=$script",'-GirlSaviorExportExpeditionLayout')
    $start.Environment['GS18D_OUTPUT'] = $output
    $start.Environment['GS18D_MODE'] = 'Arrival'
    $start.Environment['GS32_PROJECT'] = $project
    $start.Environment['GS33_INHERITED'] = Join-Path $projectRoot 'Saved/GeneratedReconnaissance/32/QA/RenderedReconnaissance.py'
    $start.Environment['GS36_STEP33'] = Join-Path $projectRoot 'Saved/ExpeditionRouteVariety/33/QA/RenderedRouteVariety.py'
    $start.Environment['GS40_STEP36'] = Join-Path $projectRoot 'Saved/ExpeditionRoomFormation/36/PIE/RenderedRoomFormation.py'
    $start.Environment['GS43_PROBE'] = Join-Path $caseRoot 'FloorWitness.py'
    if ($WarnAfterResume) { $start.Environment['GS43_WARNING_AFTER_RESUME'] = '1' }
    if ($Anomaly) { $start.Environment['GS44_ANOMALY'] = $Anomaly }
    if ($CameraWallOverlap) { $start.Environment['GS44_CAMERA_WALL_OVERLAP'] = '1' }
    if ($CameraWallRegression) { $start.Environment['GS44_CAMERA_WALL_REGRESSION'] = '1' }
    $start.Environment['GS40_SCENARIO'] = $Scenario
    $start.Environment['GS40_LENGTH'] = "$ExpectedPath"
    $start.Environment['GS33_CARD'] = @{'Lesson'='LioraLesson'; 'Liora'='LioraGenerated'; 'Recon'='Reconnaissance'}[$Fixture]
    $start.Environment['GS33_BRANCH'] = $Branch
    if ($priorEvidence) { $start.Environment['GS33_PRIOR'] = $priorEvidence }
}
foreach ($argument in $arguments) { $start.ArgumentList.Add($argument) }
$assets = @('Content/Maps/MainMenu.umap','Content/Maps/TestMaps/CampPrototype.umap',
    'Content/Maps/TestMaps/RescueLiora.umap','Content/Maps/TestMaps/RescueLioraGenerated.umap',
    'Content/Maps/TestMaps/ReconnaissanceBorderland.umap','Content/Maps/TestMaps/ReconnaissanceBorderlandGenerated.umap',
    'Content/Data/DataAssets/Expeditions/DA_Expedition_RescueLiora.uasset',
    'Content/Data/DataAssets/Expeditions/DA_Expedition_ReconnaissanceBorderland.uasset')
if ($Mode -eq 'PIE') {
    $assets += @('Content/Art/Materials/Expeditions/M_AbyssFloor.uasset',
        'Content/Art/Materials/Expeditions/MI_AbyssFloor.uasset',
        'Content/Art/Materials/Expeditions/M_AbyssWall.uasset',
        'Content/Art/Materials/Expeditions/MI_AbyssWall.uasset',
        'Content/Art/Materials/Expeditions/MI_AbyssDoor.uasset',
        'Content/Art/Materials/Expeditions/M_AbyssDoor.uasset')
    $assets += @(Get-ChildItem -LiteralPath (Join-Path $projectRoot 'Content/Blueprints/Expeditions/Rooms') -Filter 'BP_RescueRoom*.uasset' |
        ForEach-Object { [IO.Path]::GetRelativePath($projectRoot, $_.FullName) })
}
$assetHashes = @($assets | ForEach-Object { Get-FileHash -LiteralPath (Join-Path $projectRoot $_) })
$result = [ordered]@{
    Status = 'Started'
    Revision = (& git -C $projectRoot rev-parse HEAD)
    Mode = $Mode
    Fixture = $Fixture
    Scenario = $Scenario
    Profile = $profile
    Seed = $Seed
    Fault = $Fault
    Prior = $Prior
    Captured = $Captured
    Historical = $Historical
    Binary = $fingerprintFile
    BinarySHA256 = $binary
    Map = $map
    Arguments = $arguments
    ExpectedPath = $ExpectedPath
    AssetHashes = $assetHashes
    FixtureDirectory = $source
    BanksBefore = $banksBefore
}
$result | ConvertTo-Json -Depth 7 | Set-Content -LiteralPath (Join-Path $output 'Case.json')
$process = [Diagnostics.Process]::Start($start)
$process.Id | Set-Content -LiteralPath (Join-Path $output 'ProcessId.txt')
Write-Output "Started $Mode $Scenario PID $($process.Id). Evidence: $output"
try {
    $timeout = if ($isRendered) { 600000 } elseif ($isReconScenario) { 240000 } else { 145000 }
    if (!$process.WaitForExit($timeout)) {
        $process.Kill($true)
        $process.WaitForExit()
        $result.ExitCode = 124
    } else { $result.ExitCode = $process.ExitCode }
} finally { $process.Dispose() }
$result.ExitCode | Set-Content -LiteralPath (Join-Path $output 'ExitCode.txt')
$result.BanksAfter = @(Read-BankFingerprints $save $profile)
$beforeHashes = ConvertTo-Json -Compress -InputObject @($banksBefore.SHA256)
$afterHashes = ConvertTo-Json -Compress -InputObject @($result.BanksAfter.SHA256)
$result.BanksUnchanged = $beforeHashes -ceq $afterHashes
$result.SourceUnchanged = !$source -or @(Read-BankFingerprints $source $profile | Where-Object SHA256 -in $expected).Count -eq $sourceRows.Count
$result.AssetsUnchanged = @($assetHashes | Where-Object { $_.Hash -cne (Get-FileHash -LiteralPath $_.Path).Hash }).Count -eq 0
$result.BinaryUnchanged = $binary -ceq (Get-FileHash -LiteralPath $fingerprintFile).Hash
$result.Markers = @()
if (Test-Path -LiteralPath $log) {
    $patterns = @('GIRLSAVIOR_14C_(PASS|FAIL)','GIRLSAVIOR_40_INITIAL_WRITE_HELD','Runtime (compact|Table) departure admitted',
        'Generated course run=','Authored departure mission=','Checkpoint verified Run=','Checkpoint restored and paused',
        '20C RECON (STEP|PASS|FAIL)','checkpoint.*readiness','Generated expedition setup failed','fallback=1')
    $result.Markers = @(Select-String -LiteralPath $log -Pattern $patterns | ForEach-Object { $_.Line })
}
$expectedPass = if ($isReconScenario) { "20C RECON PASS phase=$Scenario " } else { 'GIRLSAVIOR_14C_PASS ' }
$verdict = if ($isRendered) {
    (Test-Path -LiteralPath "$output/Result.json") -and (Get-Content -LiteralPath "$output/Result.json" -Raw | ConvertFrom-Json).verified
} else { @($result.Markers | Where-Object { $_.Contains($expectedPass) }).Count -eq 1 }
$unchangedExpected = ($isReadOnly -and !$WarnAfterResume) -or $Scenario -in @('Recovery','Reject')
$result.Status = if ($result.ExitCode -eq 0 -and $verdict -and $result.SourceUnchanged -and $result.AssetsUnchanged -and
    $result.BinaryUnchanged -and (!$unchangedExpected -or $result.BanksUnchanged)) {
    'Pass'
} elseif ($result.ExitCode -eq 124 -or !(Test-Path -LiteralPath $log)) {
    'Incomplete'
} else { 'Fail' }
$result | ConvertTo-Json -Depth 7 | Set-Content -LiteralPath (Join-Path $output 'Case.json')
Write-Output "$($result.Status) $Mode $Scenario exit=$($result.ExitCode) banksUnchanged=$($result.BanksUnchanged). Evidence: $output"


