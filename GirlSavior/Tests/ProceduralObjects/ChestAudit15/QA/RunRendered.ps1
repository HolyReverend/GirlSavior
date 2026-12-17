[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9-]+$')][string]$Label,
    [Parameter(Mandatory)][ValidateSet('Fixed','Departure','Continue','BlockedShared')][string]$Case,
    [Parameter(Mandatory)][ValidatePattern('^[A-Fa-f0-9]{64}$')][string]$ExpectedDllHash,
    [ValidatePattern('^[a-zA-Z0-9-]+$')][string]$Prior,
    [Nullable[int]]$PinnedSeed,
    [int]$TimeoutSeconds = 600,
    [switch]$FreshProfile,
    [switch]$ProtectWalk,
    [switch]$InstalledCache,
    [switch]$ValidateOnly
)
$ErrorActionPreference = 'Stop'
$game = (Resolve-Path -LiteralPath "$PSScriptRoot/../../..").Path
$project = Join-Path $game 'GirlSavior.uproject'
$editor = 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor.exe'
$dll = Join-Path $game 'Binaries/Win64/UnrealEditor-GirlSavior.dll'
if ((Get-FileHash -LiteralPath $dll).Hash -cne $ExpectedDllHash.ToUpperInvariant()) { throw "Assigned editor DLL does not match $dll" }
if (($Case -eq 'Continue') -ne [bool]$Prior) { throw 'Continue requires exactly one prior Departure run.' }
if ($FreshProfile -and $Prior) { throw 'Continue copies the successful Departure banks.' }
if ($null -ne $PinnedSeed -and $Case -in @('Fixed','Continue')) { throw 'Seed pin applies to generated departures only.' }
if (!$ValidateOnly -and (Get-Process -Name 'UnrealEditor' -ErrorAction SilentlyContinue)) {
    throw 'A different interactive Unreal Editor is already running.'
}

$output = Join-Path $PSScriptRoot $Label
if (Test-Path -LiteralPath $output) { throw "Evidence directory already exists: $output" }
$profile = '235e645c58c14144bc983089929c5574'
$fixture = Join-Path $game 'Saved/RegionsAndReconnaissance/20D/QAReconnaissance/Campaign01/Main/BuyTable/Banks'
$expected = @('3D0DFB7F7E7400924AE7011E78BF79D5A2103237E31D5720A5C03A6D3768D3F0',
    '5722130A11F838C56D96EEF718FE64CADF06ED2CD8FA4127DD12BFE0D72BC097')
$priorResult = $null
if ($FreshProfile) {
    $profile = [Guid]::NewGuid().ToString('N')
    $fixture = $null
    $expected = @()
}
if ($Prior) {
    $priorResult = (Resolve-Path -LiteralPath "$PSScriptRoot/$Prior/Result.json").Path
    $priorEvidence = Get-Content -LiteralPath $priorResult -Raw | ConvertFrom-Json
    if (!$priorEvidence.verified -or $priorEvidence.case -ne 'Departure') { throw 'Prior run must be a verified Departure.' }
    $priorLaunch = Get-Content -LiteralPath "$PSScriptRoot/$Prior/Launch.json" -Raw | ConvertFrom-Json
    if ($priorLaunch.dllHash -cne $ExpectedDllHash.ToUpperInvariant()) { throw 'Continue DLL differs from successful Departure DLL.' }
    $fixture = Join-Path (Split-Path -Parent $priorResult) 'User/Saved/SaveGames'
    $profile = $priorEvidence.profile
    $expected = @($priorEvidence.samples.ActiveSnapshot.banks.PSObject.Properties.Value.sha256)
}
$banks = @(if ($fixture) { Get-ChildItem -LiteralPath $fixture -Filter "CampaignTest_${profile}_?.sav" -File | Sort-Object Name })
$sourceHashes = @($banks | Get-FileHash)
if ($banks.Count -ne $expected.Count -or @($sourceHashes | Where-Object Hash -notin $expected).Count) {
    throw "Unexpected source fixture: $fixture"
}

$scripts = @{
    GS46_REUSE = Join-Path $game 'Saved/RuntimeExpeditionGeneration/42/PIECurrent/RenderedRoomFormation.py'
    GS36_STEP33 = Join-Path $game 'Saved/ExpeditionRouteVariety/33/QA/RenderedRouteVariety.py'
    GS33_INHERITED = Join-Path $game 'Saved/GeneratedReconnaissance/32/QA/RenderedReconnaissance.py'
}
$script = Join-Path $PSScriptRoot 'ChestRendered.py'
$witnesses = @($script, (Join-Path $game 'Saved/ResourceGathering/18D/PIE/RunGatheringPIE.py')) + @($scripts.Values)
$paths = @($project,$dll,
    (Join-Path $game 'Content/Maps/TestMaps/CampPrototype.umap'),
    (Join-Path $game 'Content/Maps/TestMaps/ResourceGathering.umap'),
    (Join-Path $game 'Content/Maps/TestMaps/ResourceGatheringGenerated.umap'),
    (Join-Path $game 'Content/Data/DataAssets/Expeditions/DA_Expedition_ResourceGathering.uasset'),
    (Join-Path $game 'Content/Art/Materials/Expeditions/Loot/MI_AbyssChest.uasset'),
    (Join-Path $game 'Content/Art/Materials/Expeditions/Loot/M_AbyssChest.uasset'))
$paths += @(Get-ChildItem -LiteralPath "$game/Content/Data/DataAssets/Expeditions/Loot" -Filter 'DA_LootCache_ResourceGathering*.uasset' -File | ForEach-Object FullName)
$hashes = @(Get-FileHash -LiteralPath $paths)
$witnessHashes = @(Get-FileHash -LiteralPath $witnesses)
if ($ValidateOnly) {
    [ordered]@{ checked = $true; case = $Case; fixture = $fixture; sourceHashes = $sourceHashes; assets = $hashes; witnesses = $witnessHashes } | ConvertTo-Json -Depth 4
    return
}

$userDir = Join-Path $output 'User'
$tempDir = Join-Path $output 'Temp'
$config = Join-Path $userDir 'Saved/Config/WindowsEditor'
$saves = Join-Path $userDir 'Saved/SaveGames'
New-Item -ItemType Directory -Path $config,$tempDir,$saves | Out-Null
foreach ($bank in $banks) { Copy-Item -LiteralPath $bank.FullName -Destination $saves }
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
$log = Join-Path $output 'Editor.log'
$arguments = @($project,'/Game/Maps/TestMaps/CampPrototype','-unattended','-nop4','-NoSound','-NoSplash','-ForceLogFlush','-NoCrashDialog',
    '-NoLiveCoding','-DisablePlugins=ModelContextProtocol,UnrealCanvas','-SkipZenStore',
    '-ini:Engine:[/Script/PythonScriptPlugin.PythonScriptPluginSettings]:bRunPipInstallOnStartup=False',
    '-culture=ru','-d3d11','-windowed','-ResX=1280','-ResY=720','-GirlSaviorChestWitness',
    "-GirlSaviorWeaponTestProfile=$profile","-UserDir=$userDir","-ExecutePythonScript=$script","-abslog=$log")
if (!$InstalledCache) {
    $localDdc = Join-Path $game 'Saved/SurfaceAudit15/PIE/DDC'
    New-Item -ItemType Directory -Force -Path $localDdc | Out-Null
    $arguments += '-NoZenAutoLaunch','-DDC=(EnginePak=InstalledEnginePak,Local)',"-LocalDataCachePath=$localDdc"
}
if ($null -ne $PinnedSeed) { $arguments += "-GirlSaviorCompactSeed=$PinnedSeed" }
$start = [Diagnostics.ProcessStartInfo]::new($editor)
$start.WindowStyle = [Diagnostics.ProcessWindowStyle]::Hidden
$start.UseShellExecute = $false
foreach ($setting in $scripts.GetEnumerator()) { $start.Environment[$setting.Key] = $setting.Value }
$start.Environment['TMP'] = $tempDir
$start.Environment['TEMP'] = $tempDir
$start.Environment['GS18D_OUTPUT'] = $output
$start.Environment['GS18D_MODE'] = $Case
$start.Environment['GS32_PROJECT'] = $project
$start.Environment['GS33_CARD'] = 'StartingGathering'
$start.Environment['GS33_BRANCH'] = 'Quiet'
$start.Environment['GS46_CASE'] = $Case
$start.Environment['GS46_PROTECT_WALK'] = [string][int]$ProtectWalk.IsPresent
if ($priorResult) { $start.Environment['GS46_PRIOR'] = $priorResult }
foreach ($argument in $arguments) { $start.ArgumentList.Add($argument) }
@{ revision = (& git -C $game rev-parse HEAD); editor = $editor; args = $arguments; case = $Case; profile = $profile
   dllHash = $ExpectedDllHash.ToUpperInvariant(); assets = $hashes; witnesses = $witnessHashes; fixture = $fixture; protectWalk = $ProtectWalk.IsPresent
   sourceBanks = $sourceHashes; prior = $priorResult; startingBanks = @(Get-ChildItem -LiteralPath $saves -Filter '*.sav' | Get-FileHash) } |
    ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $output 'Launch.json')
$process = [Diagnostics.Process]::Start($start)
$process.Id | Set-Content -LiteralPath (Join-Path $output 'ProcessId.txt')
try {
    if (!$process.WaitForExit($TimeoutSeconds * 1000)) {
        $process.Kill($true)
        $process.WaitForExit()
        $code = 124
    } else { $code = $process.ExitCode }
} finally { $process.Dispose() }
$code | Set-Content -LiteralPath (Join-Path $output 'ExitCode.txt')
foreach ($file in $hashes + $sourceHashes + $witnessHashes) {
    if ($file.Hash -cne (Get-FileHash -LiteralPath $file.Path).Hash) { throw "Unexpected change while editor ran: $($file.Path)" }
}
$result = Join-Path $output 'Result.json'
$signals = @(Select-String -LiteralPath $log -Pattern 'Chest46 |Runtime Table departure |Authored departure |Checkpoint verified|Checkpoint restored and paused|Failed to load|Error:' -ErrorAction SilentlyContinue | ForEach-Object Line)
$signals | Set-Content -LiteralPath (Join-Path $output 'Timeline.txt')
if ($code -ne 0 -or !(Test-Path -LiteralPath $result) -or !(Get-Content -Raw -LiteralPath $result | ConvertFrom-Json).verified) {
    throw "Witness incomplete at editor exit $code. Result: $result"
}
Get-ChildItem -LiteralPath $output -Filter '*.png' -File | Get-FileHash | ConvertTo-Json | Set-Content -LiteralPath "$output/CaptureHashes.json"
Write-Output "Verified $Case. Evidence: $result"

