param(
    [Parameter(Mandatory)][string]$Label,
    [ValidateSet('Generated', 'Fallback', 'Reject', 'Recovery', 'Timeout', 'Authored')][string]$Scenario = 'Generated',
    [int]$Seed = 2,
    [int]$PathLength = 0,
    [string]$ReplayFrom,
    [switch]$WeaponPlaytest,
    [switch]$Rendered,
    [string]$EngineRoot = 'C:/Program Files/Epic Games/UE_5.9'
)

$ErrorActionPreference = 'Stop'
if ($Label -notmatch '^[a-zA-Z0-9][a-zA-Z0-9-]*$') { throw 'Use an alphanumeric run label.' }
if ($ReplayFrom -and $Scenario -notin @('Generated', 'Fallback', 'Reject')) { throw 'Invalid replay scenario.' }
$gameRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$editor = Join-Path $EngineRoot 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
$project = Join-Path $gameRoot 'GirlSavior.uproject'
$script = Join-Path $PSScriptRoot 'RunGeneratedRescue14CPIE.py'
$output = Join-Path $gameRoot "Saved/ExpeditionRoomSelection/14C/QA/$Label"
$userDir = Join-Path $output 'User'
$editorLog = Join-Path $output 'Editor.log'
$profile = [guid]::NewGuid().ToString('N')
if (Test-Path -LiteralPath $output) { throw "Evidence directory already exists: $output" }
$configDir = Join-Path $userDir 'Saved/Config/WindowsEditor'
New-Item -ItemType Directory -Path $configDir | Out-Null
@('[/Script/UnrealEd.EditorLoadingSavingSettings]', 'bAutoSaveEnable=False') |
    Set-Content -LiteralPath (Join-Path $configDir 'EditorPerProjectUserSettings.ini')

$editorArgs = @(
    $project, '/Game/Maps/Demo', '-unattended', '-nop4', '-NoSound', '-nosplash', '-forcelogflush',
    "-GirlSaviorWeaponTestProfile=$profile", "-GirlSavior14CScenario=$Scenario", "-GirlSavior14CPathLength=$PathLength",
    "-GirlSavior14COutput=$output", "-UserDir=$userDir", "-ExecutePythonScript=$script", "-abslog=$editorLog"
)
if (-not $Rendered) { $editorArgs += @('-NullRHI', '-NoZenAutoLaunch', '-DDC=(EnginePak=InstalledEnginePak)', '-DDC-ForceMemoryCache') }
if ($WeaponPlaytest) { $editorArgs += '-GirlSaviorWeaponPlaytest' }
if ($Scenario -ne 'Authored') { $editorArgs += '-GirlSaviorGeneratedRescue' }
if ($ReplayFrom) {
    $replay = Get-Content -Raw -LiteralPath $ReplayFrom | ConvertFrom-Json
    if ($replay.runId -notmatch '^[a-fA-F0-9]{32}$') { throw 'Invalid source RunId.' }
    Copy-Item -LiteralPath $ReplayFrom -Destination (Join-Path $output 'ReplayInput.json')
    $editorArgs += "-GirlSaviorExpeditionReplay=$($replay.runId)"
} elseif ($Scenario -ne 'Authored') {
    $editorArgs += "-GirlSaviorExpeditionSeed=$Seed"
    if ($Scenario -ne 'Generated') {
        $fault = if ($Scenario -eq 'Recovery') { 'Readiness' } else { $Scenario }
        $editorArgs += "-GirlSaviorExpeditionFault=$fault"
    }
}
$assetPaths = @('Content/Maps/TestMaps/CampPrototype.umap', 'Content/Maps/TestMaps/RescueLioraGenerated.umap',
    'Content/Maps/TestMaps/RescueLiora.umap', 'Content/Data/DataAssets/Expeditions/DA_ExpeditionAssembly_RescueLiora.uasset')
$assetHashes = @{}
foreach ($assetPath in $assetPaths) { $assetHashes[$assetPath] = (Get-FileHash -LiteralPath (Join-Path $gameRoot $assetPath)).Hash }
@{
    revision = (& git -C $gameRoot rev-parse HEAD)
    editor = $editor
    module = (Get-FileHash -LiteralPath (Join-Path $gameRoot 'Binaries/Win64/UnrealEditor-GirlSavior.dll')).Hash
    arguments = $editorArgs
    assets = $assetHashes
} | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $output 'Launch.json')

Write-Output "Launching Unreal Editor. Evidence: $output"
$previousSDKSetup = $env:UE_SKIP_UBT_SDK_SETUP
$env:UE_SKIP_UBT_SDK_SETUP = '1'
try {
    & $editor @editorArgs *> (Join-Path $output 'Console.log')
    $editorExit = $LASTEXITCODE
} finally {
    $env:UE_SKIP_UBT_SDK_SETUP = $previousSDKSetup
}
$editorExit | Set-Content -LiteralPath (Join-Path $output 'ExitCode.txt')
$resultPath = Join-Path $output 'Result.json'
if ($editorExit -ne 0 -or -not (Test-Path -LiteralPath $resultPath)) {
    throw "Editor exited with $editorExit without a verified result. Inspect $editorLog"
}
$resultText = Get-Content -Raw -LiteralPath $resultPath
if (-not ($resultText | ConvertFrom-Json).verified) { throw "Probe failed. Inspect $resultPath and $editorLog" }
Write-Output $resultText
