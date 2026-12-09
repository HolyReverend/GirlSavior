param(
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9][a-zA-Z0-9-]*$')][string]$Label,
    [string]$EngineRoot = 'C:/Program Files/Epic Games/UE_5.9',
    [string]$LocalDdc,
    [ValidatePattern('^[a-zA-Z0-9][a-zA-Z0-9-]*$')][string]$CookedFrom
)

$ErrorActionPreference = 'Stop'
$gameRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$project = Join-Path $gameRoot 'GirlSavior.uproject'
$engine = (Resolve-Path -LiteralPath (Join-Path $EngineRoot 'Engine')).Path
$dotnet = Join-Path $engine 'Binaries/ThirdParty/DotNet/10.0/win-x64/dotnet.exe'
$output = Join-Path $gameRoot "Saved/LightingComparison/$Label"
if (Test-Path -LiteralPath $output) { throw "Evidence directory already exists: $output" }
$materialDir = Join-Path $gameRoot 'Content/Art/Materials/Expeditions/LightingComparison'
if (!(Test-Path -LiteralPath (Join-Path $materialDir 'M_LocalLightFill.uasset') -PathType Leaf)) {
    throw 'Create M_LocalLightFill in Unreal before building the comparison package.'
}

$mapPaths = @(Select-String -LiteralPath (Join-Path $gameRoot 'Config/DefaultGame.ini') `
    -Pattern '^\+MapsToCook=\(FilePath="([^"]+)"\)$' | ForEach-Object { $_.Matches[0].Groups[1].Value })
if (!$mapPaths.Count) { throw 'No saved project cook maps were found.' }
$mapPaths += '/Game/Maps/TestMaps/ExpeditionRoomConnections'

$cookDirectory = Join-Path $output 'Cooked/Windows'
$cookMode = '-cook'
if ($CookedFrom) {
    $cookDirectory = Join-Path $gameRoot "Saved/LightingComparison/$CookedFrom/Cooked/Windows"
    $cookedContent = Join-Path $cookDirectory 'GirlSavior/Content'
    if (!(Test-Path -LiteralPath (Join-Path $cookedContent 'Maps/TestMaps/ExpeditionRoomConnections.umap')) -or
        !(Test-Path -LiteralPath (Join-Path $cookedContent 'Art/Materials/Expeditions/LightingComparison/M_LocalLightFill.uasset'))) {
        throw "The named cook lacks the required comparison assets: $CookedFrom"
    }
    $cookMode = '-skipcook'
}

if (!$LocalDdc) { $LocalDdc = Join-Path $gameRoot 'Saved/LightingComparison/LocalDdc' }
New-Item -ItemType Directory -Force -Path $LocalDdc, $output, "$output/EngineSaved", "$output/ToolLogs",
    "$output/ToolFinalLogs", "$output/User", "$output/Temp" | Out-Null
$ddcPath = (Resolve-Path -LiteralPath $LocalDdc).Path

$buildArgs = @('GirlSavior', 'Win64', 'Development', "-Project=$project", '-NoHotReloadFromIDE',
    '-NoUBA', "-Log=$output/Build.log")
$cookArgs = @('BuildCookRun', "-project=$project", '-installed', '-nocompileuat', '-nop4', '-unattended',
    '-platform=Win64', '-clientconfig=Development', '-skipbuild', $cookMode, '-stage', '-pak', '-iostore',
    '-archive', '-nodebuginfo', "-CookOutputDir=$cookDirectory", "-stagingdirectory=$output/Staged",
    "-archivedirectory=$output/Package", "-map=$($mapPaths -join '+')", "-cookdir=$materialDir",
    "-AdditionalCookerOptions=-SkipZenStore -NoZenAutoLaunch -DDC=(EnginePak=InstalledEnginePak,Local) -LocalDataCachePath=`"$ddcPath`" -UserDir=`"$output/User`" -ForceLogFlush")
$toolEnvironment = @{
    UBA_ROOT = (Join-Path $output 'Uba')
    UE_SKIP_UBT_SDK_SETUP = '1'
    uebp_LogFolder = "$output/ToolLogs"
    uebp_FinalLogFolder = "$output/ToolFinalLogs"
    uebp_EngineSavedFolder = "$output/EngineSaved"
    UAT_LogDir = "$output/ToolLogs"
    TEMP = "$output/Temp"
    TMP = "$output/Temp"
    DOTNET_CLI_HOME = "$output/Temp"
}

[ordered]@{
    Revision = (& git -C $gameRoot rev-parse HEAD)
    CookedFrom = $CookedFrom
    Build = $buildArgs
    CookStageArchive = $cookArgs
    FillMaterialSHA256 = (Get-FileHash -LiteralPath (Join-Path $materialDir 'M_LocalLightFill.uasset')).Hash
} | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath "$output/BuildArguments.json"

$previousEnvironment = @{}
foreach ($name in $toolEnvironment.Keys) {
    $previousEnvironment[$name] = [Environment]::GetEnvironmentVariable($name)
    [Environment]::SetEnvironmentVariable($name, $toolEnvironment[$name])
}
try {
    & $dotnet (Join-Path $engine 'Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll') @buildArgs *> "$output/BuildConsole.log"
    $buildExit = $LASTEXITCODE
    $buildExit | Set-Content -LiteralPath "$output/BuildExit.txt"
    if ($buildExit -ne 0) { throw "Win64 Development build failed. Inspect $output/BuildConsole.log" }

    & $dotnet (Join-Path $engine 'Binaries/DotNET/AutomationTool/AutomationTool.dll') @cookArgs *> "$output/CookConsole.log"
    $cookExit = $LASTEXITCODE
    $cookExit | Set-Content -LiteralPath "$output/CookExit.txt"
} finally {
    foreach ($name in $previousEnvironment.Keys) {
        [Environment]::SetEnvironmentVariable($name, $previousEnvironment[$name])
    }
}
$exePath = Join-Path $output 'Package/Windows/GirlSavior/Binaries/Win64/GirlSavior.exe'
if ($cookExit -ne 0 -or !(Test-Path -LiteralPath $exePath -PathType Leaf)) {
    throw "Windows package unavailable. Inspect $output/CookConsole.log"
}
(Get-FileHash -LiteralPath $exePath).Hash | Set-Content -LiteralPath "$output/ExecutableSHA256.txt"
Write-Output $exePath
