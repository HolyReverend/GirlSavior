param(
    [Parameter(Mandatory)][string]$Executable,
    [Parameter(Mandatory)][ValidateSet('Saved', 'Direct', 'LumenLite', 'LocalFill')][string]$Profile,
    [Parameter(Mandatory)][ValidateSet('Door', 'OpaqueDoor', 'LightingRoom', 'Campfire', 'Camp', 'Combat')][string]$Scenario,
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9][a-zA-Z0-9-]*$')][string]$Label,
    [ValidateSet('Maximum', 'Low')][string]$Preset = 'Maximum',
    [ValidateSet('Base', 'Extended')][string]$Torch = 'Base',
    [switch]$EditorGame,
    [switch]$Manual,
    [switch]$LiveExposure,
    [switch]$CampPreview,
    [switch]$ClearLight,
    [switch]$DiagnosticTiming,
    [switch]$SkipDoorCaptures,
    [switch]$CombatCapture,
    [switch]$Capture720p,
    [switch]$SettledHearthCaptures,
    [ValidateRange(0, 15)][int]$CampfireChoiceDelaySeconds = 0,
    [switch]$PlanOnly,
    [ValidateRange(1, 1800)][int]$TimeoutSeconds = 300
)

$ErrorActionPreference = 'Stop'
if ($PSVersionTable.PSVersion.Major -lt 7) { throw 'Invoke this launcher with PowerShell 7 or later.' }
if (!$Manual -and $Scenario -in @('OpaqueDoor', 'Camp', 'Combat')) { throw "$Scenario requires -Manual." }
if ($EditorGame -and ($Scenario -eq 'LightingRoom' -or (!$Manual -and $Scenario -eq 'Door'))) {
    throw 'The requested room requires Win64 Development.'
}
if (($ClearLight -or $CampfireChoiceDelaySeconds -or $SettledHearthCaptures) -and ($Manual -or $Scenario -ne 'Campfire')) {
    throw 'Campfire offer controls require the automatic Campfire scenario.'
}
if ($DiagnosticTiming -and ($Manual -or $Scenario -ne 'Door')) {
    throw 'Diagnostic timing requires the automatic Door scenario.'
}
if ($SkipDoorCaptures -and ($Manual -or $Scenario -ne 'Door' -or $DiagnosticTiming)) {
    throw 'Skipping door captures requires the automatic Door regression.'
}
if ($CombatCapture -and ($Manual -or $Scenario -ne 'Campfire' -or $Torch -ne 'Base' -or $ClearLight -or $SettledHearthCaptures)) {
    throw 'Combat capture uses the automatic Campfire scenario, Base Torch and its own phase captures.'
}

$exePath = (Resolve-Path -LiteralPath $Executable).Path
$projectRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$output = Join-Path $projectRoot "Saved/LightingComparison/$Label"
if (Test-Path -LiteralPath $output) { throw "Evidence directory already exists: $output" }
$userDir = Join-Path $output 'User'
$logPath = Join-Path $output 'Run.log'
$settingsPath = Join-Path $userDir 'GameUserSettings.ini'
$isolatedProfile = [guid]::NewGuid().ToString('N')
$width, $height, $quality = if ($Preset -eq 'Maximum') { 2560, 1440, 3 } else { 1920, 1080, 0 }
if ($Capture720p) { $width, $height = 1280, 720 }

$map = switch ($Scenario) {
    'Door' { '/Game/Maps/TestMaps/ExpeditionRoomConnections' }
    'LightingRoom' { '/Game/Maps/TestMaps/ExpeditionRoomConnections' }
    'OpaqueDoor' { '/Game/Maps/TestMaps/CombatPrototypeRoute' }
    'Campfire' { '/Game/Maps/TestMaps/CampPrototype' }
    default { '/Game/Maps/MainMenu' }
}
$gameArgs = @($map, '-dx12', '-windowed', '-ForceRes', "-ResX=$width", "-ResY=$height", '-NoSplash',
    '-NoCrashDialog', '-ForceLogFlush', "-UserDir=$userDir", "-GAMEUSERSETTINGSINI=$settingsPath",
    "-abslog=$logPath", "-GirlSaviorWeaponTestProfile=$isolatedProfile")
if ($EditorGame) {
    $gameArgs = @((Join-Path $projectRoot 'GirlSavior.uproject'), '-game', '-NoZenAutoLaunch',
        '-DDC=(EnginePak=InstalledEnginePak,Local)', '-DDC-ForceMemoryCache') + $gameArgs
}
if ($Torch -eq 'Extended') { $gameArgs += '-GirlSaviorExtendedTorch' }
if ($CampPreview) { $gameArgs += '-GirlSaviorLightingCampPreview' }
if ($Scenario -eq 'LightingRoom') { $gameArgs += '-GirlSaviorLightingRoom' }

$expectedMarker = $null
$expectedCaptures = @()
if (!$Manual) {
    $gameArgs += @('-unattended', '-RenderOffscreen', '-NoSound')
    if ($Scenario -eq 'LightingRoom') {
        $gameArgs += @("-GirlSaviorLightingRoomCaptureDir=$output", '-benchmark', '-fps=30')
        $expectedMarker = 'STEP 25 LIGHTING ROOM RESULT PASS'
        $expectedCaptures = @('OpaqueClosed.png', 'OpaqueOpen.png', 'DashFrame000000.png', 'DashFrame000049.png')
    } elseif ($Scenario -eq 'Door') {
        $gameArgs += '-GirlSaviorRoomConnectionProbe'
        if (!$SkipDoorCaptures) { $gameArgs += "-GirlSaviorRoomConnectionCaptureDir=$output" }
        $expectedMarker = '12D ROOMS RESULT PASS'
        if ($DiagnosticTiming) {
            $gameArgs += @('-GirlSaviorLightingTiming', '-csvGpuStats')
            $expectedCaptures = @('DoorFrameTimes.csv')
        } elseif (!$SkipDoorCaptures) {
            $expectedCaptures = @('ClosedGateA2.png', 'OpenGateA2.png')
        }
    } else {
        $gameArgs += @('-GirlSaviorRescueProbe=Campfire', "-GirlSaviorRescueCaptureDir=$output")
        if ($ClearLight) { $gameArgs += '-GirlSaviorLightingClearLight' }
        if ($CampfireChoiceDelaySeconds) { $gameArgs += "-GirlSaviorLightingChoiceDelay=$CampfireChoiceDelaySeconds" }
        $expectedMarker = 'LIORA RESCUE RESULT PASS'
        $expectedCaptures = @('CampfireBurning.png', 'CampfireFading.png', 'CampfireSpent.png')
        if ($CombatCapture) {
            $gameArgs += @('-GirlSaviorLightingCombatCapture', '-benchmark', '-fps=30')
            $expectedMarker = 'Step 25 overlap captured the Shooter warning and shot beside the active hearth ward'
            $expectedCaptures = @('OverlapWarning.png', 'OverlapFrame000000.png', 'OverlapFrame000074.png')
        }
        if ($ClearLight) { $expectedCaptures += 'CampfireClearLight.png' }
        if ($SettledHearthCaptures) {
            $gameArgs += '-GirlSaviorLightingHearthCaptures'
            $expectedCaptures += @('CampfireMidFade.png', 'CampfireSettledSpent.png')
        }
    }
}

$scalability = [ordered]@{
    'sg.ResolutionQuality' = 100
    'sg.ViewDistanceQuality' = $quality
    'sg.AntiAliasingQuality' = $quality
    'sg.ShadowQuality' = $quality
    'sg.GlobalIlluminationQuality' = $quality
    'sg.ReflectionQuality' = $quality
    'sg.PostProcessQuality' = $quality
    'sg.TextureQuality' = $quality
    'sg.EffectsQuality' = $quality
    'sg.FoliageQuality' = $quality
    'sg.ShadingQuality' = $quality
    'sg.LandscapeQuality' = $quality
}
$cvars = [ordered]@{
    'r.ScreenPercentage' = 100
    'r.DynamicRes.OperationMode' = 0
    'r.VSync' = 0
    't.MaxFPS' = 0
}
if ($Profile -ne 'Saved') {
    $scalability['sg.ShadowQuality'] = [Math]::Max(1, $quality)
    $scalability['sg.GlobalIlluminationQuality'] = 1
    $scalability['sg.ReflectionQuality'] = 1
    $cvars['r.DynamicGlobalIlluminationMethod'] = 0
    $cvars['r.Lumen.DiffuseIndirect.Allow'] = 0
    $cvars['r.Lumen.FinalGatherMethod'] = 0
    $cvars['r.Lumen.HardwareRayTracing'] = 0
    $cvars['r.Lumen.Reflections.Allow'] = 0
    $cvars['r.ReflectionMethod'] = 2
    $cvars['r.RayTracing.Shadows'] = 0
    if (!$LiveExposure) { $cvars['r.EyeAdaptationQuality'] = 0 }
    if ($Profile -eq 'LumenLite') {
        $cvars['r.DynamicGlobalIlluminationMethod'] = 1
        $cvars['r.Lumen.DiffuseIndirect.Allow'] = 1
    }
    if ($Profile -eq 'LocalFill') { $gameArgs += '-GirlSaviorLightingLocalFill' }
}
$cvarOverrides = ($cvars.GetEnumerator() | ForEach-Object { "$($_.Key)=$($_.Value)" }) -join ','
$gameArgs += "-ForceDPCVars=$cvarOverrides"
$gameArgs += '-ExecCmds=r.ScreenPercentage,r.DynamicRes.OperationMode,r.VSync,t.MaxFPS,sg.ShadowQuality,r.ShadowQuality,r.LightFunctionQuality,sg.GlobalIlluminationQuality,sg.ReflectionQuality,r.DynamicGlobalIlluminationMethod,r.Lumen.DiffuseIndirect.Allow,r.Lumen.FinalGatherMethod,r.Lumen.HardwareRayTracing,r.Lumen.Reflections.Allow,r.ReflectionMethod,r.RayTracing.Shadows,r.EyeAdaptationQuality'

New-Item -ItemType Directory -Path $userDir | Out-Null
$settings = @('[ScalabilityGroups]') + @($scalability.GetEnumerator() | ForEach-Object { "$($_.Key)=$($_.Value)" })
$settings += @('', '[/Script/GirlSavior.GirlSaviorGameUserSettings]', 'Version=5', 'bUseVSync=False',
    'bUseDynamicResolution=False', 'FrameRateLimit=0.0', 'FullscreenMode=2', 'LastConfirmedFullscreenMode=2',
    "ResolutionSizeX=$width", "ResolutionSizeY=$height", "LastUserConfirmedResolutionSizeX=$width",
    "LastUserConfirmedResolutionSizeY=$height")
$settings | Set-Content -LiteralPath $settingsPath

[ordered]@{
    Revision = (& git -C $projectRoot rev-parse HEAD)
    Executable = $exePath
    ExecutableSHA256 = (Get-FileHash -LiteralPath $exePath).Hash
    RendererProfile = $Profile
    Scenario = $Scenario
    Torch = $Torch
    Preset = $Preset
    LiveExposure = ($LiveExposure.IsPresent -or $Profile -eq 'Saved')
    CampPreview = $CampPreview.IsPresent
    ClearLight = $ClearLight.IsPresent
    DiagnosticTiming = $DiagnosticTiming.IsPresent
    SkipDoorCaptures = $SkipDoorCaptures.IsPresent
    CombatCapture = $CombatCapture.IsPresent
    CampfireChoiceDelaySeconds = $CampfireChoiceDelaySeconds
    Resolution = @($width, $height)
    ProfileId = $isolatedProfile
    Arguments = $gameArgs
    Scalability = $scalability
    RequestedCvars = $cvars
    ExpectedMarker = $expectedMarker
    ExpectedCaptures = $expectedCaptures
    PlanOnly = $PlanOnly.IsPresent
} | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $output 'Launch.json')
if ($PlanOnly) { Write-Output $output; return }

$launch = [Diagnostics.ProcessStartInfo]::new($exePath)
$launch.WorkingDirectory = Split-Path -Parent $exePath
$launch.UseShellExecute = $false
$launch.RedirectStandardOutput = $true
$launch.RedirectStandardError = $true
if ($EditorGame) { $launch.Environment['UE_SKIP_UBT_SDK_SETUP'] = '1' }
foreach ($argument in $gameArgs) { $launch.ArgumentList.Add($argument) }
$process = [Diagnostics.Process]::Start($launch)
try {
    $standardOutput = $process.StandardOutput.ReadToEndAsync()
    $standardError = $process.StandardError.ReadToEndAsync()
    $finished = $process.WaitForExit($TimeoutSeconds * 1000)
    if (!$finished) { $process.Kill(); $process.WaitForExit() }
    $exitCode = $process.ExitCode
    if ($standardOutput.Wait(1000)) {
        $standardOutput.GetAwaiter().GetResult() | Set-Content -LiteralPath (Join-Path $output 'Console.log')
    }
    if ($standardError.Wait(1000)) {
        $standardError.GetAwaiter().GetResult() | Set-Content -LiteralPath (Join-Path $output 'ConsoleError.log')
    }
} finally {
    $process.Dispose()
}

[string]$logText = if (Test-Path -LiteralPath $logPath) { Get-Content -LiteralPath $logPath -Raw } else { '' }
$markerSeen = [bool]($expectedMarker -and $logText -and $logText.Contains($expectedMarker))
$observed = [ordered]@{}
foreach ($readback in [regex]::Matches($logText, '(?<Name>(?:r|sg|t)\.[\w.]+)\s+=\s+"(?<Value>[\d.]+)"\s+LastSetBy:')) {
    $observed[$readback.Groups['Name'].Value] = [double]$readback.Groups['Value'].Value
}
$mismatched = @($cvars.Keys | Where-Object { !$observed.Contains($_) -or $observed[$_] -ne $cvars[$_] })
$mismatched += @('sg.ShadowQuality', 'sg.GlobalIlluminationQuality', 'sg.ReflectionQuality' | Where-Object {
    !$observed.Contains($_) -or $observed[$_] -ne $scalability[$_]
})
$missingCaptures = @($expectedCaptures | Where-Object {
    $capture = Get-Item -LiteralPath (Join-Path $output $_) -ErrorAction SilentlyContinue
    !$capture -or $capture.Length -eq 0
})
[ordered]@{
    ExitCode = $exitCode
    TimedOut = !$finished
    MarkerSeen = $markerSeen
    ObservedCvars = $observed
    MismatchedCvars = $mismatched
    MissingCaptures = $missingCaptures
    Log = $logPath
} | ConvertTo-Json -Depth 3 | Set-Content -LiteralPath (Join-Path $output 'Result.json')
if (!$finished -or $exitCode -ne 0 -or ($expectedMarker -and !$markerSeen) -or $mismatched.Count -or $missingCaptures.Count) {
    throw "Run $Label did not complete as expected. Check $output"
}
Write-Output $output
