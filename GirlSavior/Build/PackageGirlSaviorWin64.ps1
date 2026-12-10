<#
.SYNOPSIS
Builds and archives GirlSavior for Win64 using the cook profile for the requested configuration.
.DESCRIPTION
Full builds and cooks, then stages and archives. Cook stops after building and cooking.
Archive resumes a successful Cook with the same configuration, output root, engine and project inputs.
Use a fresh output root for a new build.
#>
[CmdletBinding()]
param(
    [ValidateSet('DebugGame', 'Development', 'Test', 'Shipping')]
    [string]$Configuration = 'Development',

    [ValidateSet('Full', 'Cook', 'Archive')]
    [string]$Phase = 'Full',

    [string]$OutputRoot,

    [string]$CookCacheRoot,

    [string]$EngineRoot = 'C:/Program Files/Epic Games/UE_5.9'
)

$ErrorActionPreference = 'Stop'
$projectDirectory = Split-Path -Parent $PSScriptRoot
$projectFile = Join-Path $projectDirectory 'GirlSavior.uproject'
$automationTool = Join-Path $EngineRoot 'Engine/Binaries/DotNET/AutomationTool/AutomationTool.dll'
$buildTool = Join-Path $EngineRoot 'Engine/Binaries/DotNET/UnrealBuildTool/UnrealBuildTool.dll'
$dotnet = Join-Path $EngineRoot 'Engine/Binaries/ThirdParty/DotNet/10.0/win-x64/dotnet.exe'
if (-not (Test-Path -LiteralPath $automationTool -PathType Leaf)) {
    throw "AutomationTool.dll was not found at '$automationTool'."
}
if (-not (Test-Path -LiteralPath $dotnet -PathType Leaf)) {
    throw "The UE 5.9 bundled .NET host was not found at '$dotnet'."
}
if (-not (Test-Path -LiteralPath $buildTool -PathType Leaf)) {
    throw "UnrealBuildTool.dll was not found at '$buildTool'."
}

if (-not $OutputRoot) {
    $OutputRoot = Join-Path $projectDirectory 'Saved/FixedTestExpedition/27'
}
$configurationRoot = Join-Path $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputRoot) "Win64$Configuration"
$cookDirectory = Join-Path $configurationRoot 'Cooked/Windows'
$cookMetadata = Join-Path $cookDirectory 'GirlSavior/Metadata'
$stageDirectory = Join-Path $configurationRoot 'Staged'
$archiveDirectory = Join-Path $configurationRoot 'Archive'
$completedCook = Join-Path $configurationRoot 'CookSucceeded.txt'
$buildCache = Join-Path $configurationRoot 'UBA'
$cookUser = Join-Path $configurationRoot 'CookUser'

$commonOptions = @(
    'BuildCookRun'
    "-project=$projectFile"
    '-target=GirlSavior'
    '-platform=Win64'
    '-installed'
    '-nocompileuat'
    '-WaitForUATMutex'
    "-clientconfig=$Configuration"
    "-cookoutputdir=$cookDirectory"
    '-unattended'
    '-nop4'
    '-skipdeploy'
    '-utf8output'
)

function Invoke-PackagingPhase {
    param([string]$PhaseName, [string[]]$PhaseOptions)

    $logDirectory = Join-Path $configurationRoot "$PhaseName/Logs"
    $argumentsFile = Join-Path $configurationRoot "$PhaseName/Arguments.txt"
    $engineSavedDirectory = Join-Path $configurationRoot "$PhaseName/EngineSaved"
    $toolTemp = Join-Path $configurationRoot "$PhaseName/Temp"
    New-Item -ItemType Directory -Force -Path $logDirectory, $engineSavedDirectory, $toolTemp | Out-Null
    $originalLogFolder = $env:uebp_LogFolder
    $originalFinalLogFolder = $env:uebp_FinalLogFolder
    $originalEngineSavedFolder = $env:uebp_EngineSavedFolder
    $originalTemp = $env:TEMP
    $originalTmp = $env:TMP
    try {
        $env:uebp_LogFolder = $logDirectory
        $env:uebp_FinalLogFolder = $logDirectory
        $env:uebp_EngineSavedFolder = $engineSavedDirectory
        $env:TEMP = $toolTemp
        $env:TMP = $toolTemp
        if ($PhaseName -eq 'Cook') {
            $buildLog = Join-Path $configurationRoot 'Build.log'
            $buildOptions = @('GirlSavior', 'Win64', $Configuration, "-Project=$projectFile",
                '-NoHotReloadFromIDE', '-NoMutex', '-NoUBA', '-MaxParallelActions=4',
                "-UBARootDir=$buildCache", "-Log=$buildLog")
            & $dotnet $buildTool @buildOptions
            if ($LASTEXITCODE -ne 0) {
                throw "UnrealBuildTool failed with exit code $LASTEXITCODE. See '$buildLog'."
            }
        }
        $automationOptions = $commonOptions + $PhaseOptions
        $automationOptions | Set-Content -LiteralPath $argumentsFile -Encoding UTF8
        & $dotnet $automationTool @automationOptions
        if ($LASTEXITCODE -ne 0) {
            throw "BuildCookRun $PhaseName failed with exit code $LASTEXITCODE. Logs are in '$logDirectory'."
        }
    }
    finally {
        $env:uebp_LogFolder = $originalLogFolder
        $env:uebp_FinalLogFolder = $originalFinalLogFolder
        $env:uebp_EngineSavedFolder = $originalEngineSavedFolder
        $env:TEMP = $originalTemp
        $env:TMP = $originalTmp
    }
}

if ($Phase -in @('Full', 'Cook')) {
    if (Test-Path -LiteralPath $configurationRoot) {
        throw "The output '$configurationRoot' already exists. Choose a fresh -OutputRoot for a new cook."
    }
    $cookerOptions = "-SkipZenStore -NoCrashDialog -UserDir=`"$cookUser`" -ForceLogFlush"
    if ($CookCacheRoot) {
        $cookCache = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($CookCacheRoot)
        $cookerOptions += ' -NoZenAutoLaunch -DDC=(EnginePak=InstalledEnginePak,Local)' +
            " -LocalDataCachePath=`"$cookCache`" -ForceLogFlush"
    }
    if ($Configuration -ne 'Shipping') {
        $cookerOptions += ' -CustomConfig=DevelopmentCook'
    }
    Invoke-PackagingPhase -PhaseName Cook -PhaseOptions @(
        '-skipbuild', '-cook'
        "-AdditionalCookerOptions=$cookerOptions"
    )
    if (-not (Test-Path -LiteralPath $cookMetadata -PathType Container)) {
        throw "Cooking finished without staging metadata at '$cookMetadata'."
    }
    Set-Content -LiteralPath $completedCook -Value $Configuration -Encoding UTF8
}

if ($Phase -in @('Full', 'Archive')) {
    if (-not (Test-Path -LiteralPath $completedCook -PathType Leaf) -or
        (Get-Content -LiteralPath $completedCook -Raw).Trim() -ne $Configuration -or
        -not (Test-Path -LiteralPath $cookMetadata -PathType Container)) {
        throw "Run the Cook phase successfully for $Configuration at '$configurationRoot' before archiving."
    }
    Invoke-PackagingPhase -PhaseName Archive -PhaseOptions @(
        '-skipbuild', '-skipcook', '-stage', '-pak', '-iostore', '-package', '-archive', '-nodebuginfo'
        "-stagingdirectory=$stageDirectory"
        "-archivedirectory=$archiveDirectory"
    )
}
