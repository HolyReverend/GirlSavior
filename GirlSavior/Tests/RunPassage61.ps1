[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Label,
    [Parameter(Mandatory)][ValidateSet('Gathering','Liora','Ida','Saira','Hunt','Recon','Borderland','Vault','Guardroom','VaultReplay','GuardroomReplay')][string]$Case,
    [string]$PackagedExe,
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$SourceLabel,
    [switch]$PIE,
    [switch]$NullRHI,
    [switch]$Death,
    [switch]$Partial,
    [switch]$StopDefense,
    [switch]$TakeOne,
    [switch]$Equip,
    [switch]$Prepare,
    [switch]$Taught,
    [switch]$Locked,
    [switch]$Complete,
    [switch]$Final,
    [switch]$Step62,
    [switch]$DX12,
    [switch]$Spur,
    [switch]$Claim,
    [switch]$Edge,
    [switch]$FromMenu,
    [switch]$Gallery,
    [switch]$Floor64,
    [switch]$Duck67,
    [ValidateSet('Ready','Closed','Opened','Preview','Active','Plain','Timing')][string]$DuckState = 'Opened',
    [switch]$Slip66,
    [ValidateSet('Ready','Closed','Opened','Preview','Dash','Detail','Motion')][string]$SlipState = 'Opened',
    [switch]$Slime65,
    [ValidateSet('Ready','Closed','Opened','Preview','Dash','Motion')][string]$SlimeState = 'Opened',
    [int]$FloorLevel = 0,
    [switch]$Maximum,
    [switch]$FixedStep,
    [ValidateRange(0,25)][int]$SoakGroups = 0,
    [switch]$Measure,
    [switch]$MeasureCheckpoint,
    [switch]$Capture,
    [switch]$Fast,
    [switch]$Control,
    [switch]$Reject,
    [switch]$Delay,
    [switch]$Reverse,
    [switch]$Reduced,
    [switch]$Low,
    [switch]$Muted,
    [switch]$Trace,
    [ValidatePattern('^[1-9][0-9]{2,4}x[1-9][0-9]{2,4}$')][string]$Resolution,
    [int]$Seed,
    [switch]$Bright,
    [ValidateRange(1,4)][int]$Cycles = 1,
    [switch]$LongRescue
)
$ErrorActionPreference = 'Stop'
if ($Measure -and ($Capture -or $PIE -or $NullRHI)) {
    throw 'Measure requires a rendered game world without captures. Use -PIE for visual evidence.'
}
if ($LongRescue) {
    if ($Case -ne 'Liora') { throw 'LongRescue requires the Liora case.' }
    if (!$PSBoundParameters.ContainsKey('Seed')) { $Seed = 693317394 }
}
if (!$Resolution) { $Resolution = if ($Measure) { '2560x1440' } else { '1280x720' } }
$width, $height = $Resolution -split 'x'
if ($PIE -and $PackagedExe) { throw 'PIE requires the Editor executable.' }
if ($Complete -and ($Locked -or $Death)) { throw 'Complete requires an admitted living run.' }
if ($Final -and !$Complete) { throw 'Final requires Complete.' }
if ($Case -in 'Ida','Saira' -and (!$SourceLabel -or !$Step62 -or !$FromMenu)) {
    throw 'Later rescues use a preceding campaign through Main Menu. Pass -Step62 -FromMenu -SourceLabel.'
}
if ($Locked -and $Death) { throw 'Choose either the locked-door or defeat scenario.' }
$root = Split-Path -Parent $PSScriptRoot
$exe = if ($PackagedExe) { (Resolve-Path -LiteralPath $PackagedExe).Path }
    else { 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' }
if (($FromMenu -or $SoakGroups -or $Gallery -or $Maximum -or $FixedStep) -and !$Step62) { throw 'Use -Step62 for integrated checks.' }
if ($FromMenu -and (!$PackagedExe -or $PIE -or $SoakGroups)) { throw 'Menu checks require a packaged player path.' }
if ($FixedStep -and ($Measure -or $PIE)) { throw 'Fixed-step state runs cannot supply real-time measurements.' }
if ($SoakGroups -and ($Case -ne 'VaultReplay' -or $SourceLabel -or $Fast -or $Measure -or $Capture)) { throw 'Use a fresh VaultReplay profile for the soak.' }
$step = if ($Duck67) { '67' } elseif ($Slip66) { '66' } elseif ($Slime65) { '65' } elseif ($Floor64) { '64' } elseif ($Step62) { '62' } else { '61' }
$user = "$root/Saved/Seamless$step/$Label"
$evidence = "$root/Saved/Step${step}Evidence/$Label"
if ((Test-Path -LiteralPath $user) -or (Test-Path -LiteralPath $evidence)) { throw 'Use a fresh label.' }


$sourceRecord = $null
$sourceUser = $null
if ($SourceLabel) {
    $sourceRecord = "$root/Saved/Step${step}Evidence/$SourceLabel/Launch.json"
    $sourceUser = "$root/Saved/Seamless$step/$SourceLabel"
    if (!$Step62 -and !(Test-Path -LiteralPath $sourceRecord)) {
        $sourceRecord = "$root/Saved/Step60Evidence/$SourceLabel/Launch.json"
        $sourceUser = "$root/Saved/Seamless60/$SourceLabel"
    }
}
$profileArg = "-GirlSaviorWeaponTestProfile=$([guid]::NewGuid().ToString('N'))"
$sourceFiles = @()
if ($sourceRecord) {
    $record = Get-Content -LiteralPath $sourceRecord -Raw | ConvertFrom-Json
    $argsFromSource = @($record.Arguments | Where-Object { $_ -match '^-GirlSaviorWeaponTestProfile=[a-fA-F0-9]{32}$' })
    $sourceDirectoryArgs = @($record.Arguments | Where-Object { $_ -like '-UserDir=*' })
    if ($argsFromSource.Count -ne 1 -or $sourceDirectoryArgs.Count -ne 1) {
        throw 'Source fixture has no unique isolated profile and UserDir.'
    }
    $sourceDirectory = $sourceDirectoryArgs[0].Substring('-UserDir='.Length)
    if (![IO.Path]::IsPathFullyQualified($sourceDirectory)) { throw 'Source fixture UserDir must be absolute.' }
    $recordedUser = [IO.Path]::TrimEndingDirectorySeparator([IO.Path]::GetFullPath($sourceDirectory))
    $expectedUser = [IO.Path]::GetFullPath($sourceUser)
    $knownBaselineUser = [IO.Path]::GetFullPath("$root/Saved/Seamless60/S61Baseline")
    if ($recordedUser -ne $expectedUser -and ($SourceLabel -ne 'Baseline' -or $recordedUser -ne $knownBaselineUser)) {
        throw 'Source fixture has no matching isolated UserDir.'
    }
    # The retained Step 61 Baseline profile was relocated with its original launch record.
    if (!(Test-Path -LiteralPath "$sourceUser/Saved/SaveGames")) { $sourceUser = $recordedUser }
    $profileArg = $argsFromSource[0]
    $sourceFiles = @(Get-ChildItem -LiteralPath "$sourceUser/Saved/SaveGames" -Filter '*.sav' -File -Recurse)
    if (!$sourceFiles.Count -or @($sourceFiles | Where-Object Attributes -Match 'ReparsePoint').Count) {
        throw 'Source fixture has missing or linked saves.'
    }
}
New-Item -ItemType Directory -Path $user, $evidence | Out-Null
if ($sourceFiles.Count) {
    $sourceRoot = (Resolve-Path -LiteralPath $sourceUser).Path
    foreach ($file in $sourceFiles) {
        $relative = [IO.Path]::GetRelativePath($sourceRoot, $file.FullName)
        if ([IO.Path]::IsPathRooted($relative) -or $relative -match '(^|[\\/])\.\.($|[\\/])') {
            throw 'Source save escaped the fixture folder.'
        }
        $target = Join-Path $user $relative
        New-Item -ItemType Directory -Path (Split-Path -Parent $target) -Force | Out-Null
        Copy-Item -LiteralPath $file.FullName -Destination $target
    }
}
function Get-BankEvidence {
    if (!(Test-Path -LiteralPath "$user/Saved/SaveGames")) { return }
    Get-ChildItem -LiteralPath "$user/Saved/SaveGames" -Filter '*.sav' -File -Recurse |
        Sort-Object FullName | ForEach-Object {
            [ordered]@{
                Path = [IO.Path]::GetRelativePath($user, $_.FullName)
                Bytes = $_.Length
                SHA256 = (Get-FileHash -LiteralPath $_.FullName).Hash
                LastWriteUtc = $_.LastWriteTimeUtc.ToString('O')
            }
        }
}
$before = @(Get-BankEvidence)
ConvertTo-Json -InputObject $before | Set-Content -LiteralPath "$evidence/BanksBefore.json"

$commands = if ($FixedStep) { @('t.MaxFPS 0', 'r.VSync 0') } elseif ($Measure) {
    @('t.MaxFPS 0', 'r.VSync 0', 'r.DynamicRes.OperationMode 0', 'r.ScreenPercentage 100')
} elseif ($PackagedExe) { @('t.MaxFPS 120') } else { @('t.MaxFPS 60') }
if ($Low) {
    $commands += @('sg.ViewDistanceQuality 0', 'sg.AntiAliasingQuality 0', 'sg.ShadowQuality 0',
        'sg.GlobalIlluminationQuality 0', 'sg.ReflectionQuality 0', 'sg.PostProcessQuality 0',
        'sg.TextureQuality 0', 'sg.EffectsQuality 0', 'sg.FoliageQuality 0', 'sg.ShadingQuality 0')
}
$arguments = @('/Game/Maps/SeamlessWorld', '-Passage60Walk', "-Passage60Case=$Case",
    "-GirlSaviorCompactSeed=$Seed", '-unattended', '-nosplash', '-NoCrashDialog', '-ForceLogFlush',
    '-windowed', '-RenderOffscreen', '-ForceRes', "-ResX=$width", "-ResY=$height",
    "-ExecCmds=$($commands -join ',')", "-UserDir=$user/", "-abslog=$evidence/Walk.log", $profileArg)
if ($Measure) {
    $arguments += @('-d3d12', '-NoVSync', '-Passage61Measure',
        '-ini:Engine:[/Script/Engine.Engine]:bSmoothFrameRate=False',
        '-ini:GameUserSettings:[/Script/GirlSavior.GirlSaviorGameUserSettings]:bUseDynamicResolution=False',
        '-ini:GameUserSettings:[/Script/GirlSavior.GirlSaviorGameUserSettings]:FrameRateLimit=0.0')
} elseif ($DX12) { $arguments += '-d3d12' } else { $arguments += '-d3d11' }
foreach ($flag in @('Capture', 'Fast', 'Control', 'Reject', 'Delay', 'Reverse', 'Reduced', 'Bright')) {
    if ($PSBoundParameters[$flag]) { $arguments += "-Passage61$flag" }
}
if ($Cycles -gt 1) {
    if (!$Measure -or $Complete -or $Death -or $Control) { throw 'Cycles require a measured suspension.' }
    $arguments += "-Passage61Cycles=$Cycles"
}
if ($Step62) { $arguments += '-Passage62Check' }
if ($Spur) { $arguments += '-Passage62Spur' }
if ($Claim) { $arguments += '-Passage62Claim' }
if ($Edge) { $arguments += '-Passage62Edge' }
if ($Step62 -and $LongRescue) { $arguments += '-Passage62Long' }
if ($FromMenu) { $arguments = @($arguments | Select-Object -Skip 1) + @('-Passage62Menu') }
if ($Gallery) { $arguments += '-Passage62Gallery' }
if ($Duck67) {
    $arguments += @('-Passage67Duck', "-DuckState=$DuckState")
    if ($FloorLevel) { $arguments += "-Passage64Level=$FloorLevel" }
}
if ($Slip66) {
    $arguments += @('-Passage66Slip', "-Slip66State=$SlipState")
    # Prepare a level only in the isolated Development campaign.
    if ($FloorLevel) { $arguments += @("-Passage64Level=$FloorLevel") }
}
if ($Slime65) {
    $arguments += @('-Passage65Slime', "-Slime65State=$SlimeState", "-Passage64Level=$FloorLevel")
}
if ($Floor64) {
    $arguments += '-Passage64Floor'
    if ($FloorLevel) { $arguments += "-Passage64Level=$FloorLevel" }
}
if ($Maximum) { $arguments += '-Passage57Max' }
if ($SoakGroups) { $arguments += "-Passage62Groups=$SoakGroups" }
if ($FixedStep) { $arguments += @('-benchmark', '-fps=30', '-NoVSync', '-ini:Engine:[/Script/Engine.Engine]:bSmoothFrameRate=False') }
if ($LongRescue) { $arguments += '-Passage57Rescue' }
if ($Muted) { $arguments += '-nosound' }
if ($Trace) {
    $arguments += @('-trace=default,frame,cpu,gpu,loadtime,bookmark', "-tracefile=$evidence/Passage61.utrace")
}

if ($MeasureCheckpoint) { $arguments += '-GirlSaviorMeasureCheckpoint' }
if ($SourceLabel) { $arguments += '-Passage60Source' }
if ($Locked) { $arguments += '-Passage60Locked' }
if ($TakeOne) { $arguments += '-Passage60TakeOne' }
if ($Equip) { $arguments += '-Passage60Equip' }
if ($Prepare) { $arguments += '-Passage60Prepare' }
if ($Partial) { $arguments += '-Passage60Partial' }
if ($StopDefense) { $arguments += '-Passage60StopDefense' }
if ($Taught) { $arguments += '-Passage60Taught' }
if ($Death) { $arguments += '-Passage60Death' }
if ($Complete) { $arguments += '-Passage60Complete' }
if ($Final) { $arguments += '-Passage60Final' }
if ($NullRHI) { $arguments += '-NullRHI' }
$module = $exe
if (!$PackagedExe) {
    $module = "$root/Binaries/Win64/UnrealEditor-GirlSavior.dll"
    $arguments = @("$root/GirlSavior.uproject") + $arguments + @('-nop4','-NoLiveCoding','-NoTurnkey',
        '-NoAssetRegistryCache','-DisablePlugins=ModelContextProtocol,UnrealCanvas',
        '-ini:Engine:[/Script/PythonScriptPlugin.PythonScriptPluginSettings]:bRunPipInstallOnStartup=False')
    if ($PIE) {
        $arguments += "-ExecutePythonScript=$PSScriptRoot/StartRosterPIE.py"
    } else { $arguments += '-game' }
}

$launch = [Diagnostics.ProcessStartInfo]::new($exe)
$launch.UseShellExecute = $false
$launch.CreateNoWindow = $true
$launch.RedirectStandardOutput = $true
$launch.RedirectStandardError = $true
$launch.WorkingDirectory = Split-Path -Parent $exe
foreach ($argument in $arguments) { $launch.ArgumentList.Add($argument) }
@{Binary=$exe; ModuleHash=(Get-FileHash -LiteralPath $module).Hash; Arguments=$arguments; Source=$sourceRecord} |
    ConvertTo-Json | Set-Content -LiteralPath "$evidence/Launch.json"
$process = [Diagnostics.Process]::Start($launch)
$stdout = $process.StandardOutput.ReadToEndAsync()
$stderr = $process.StandardError.ReadToEndAsync()

try {
    if (!$process.WaitForExit(220000 + ($Cycles - 1) * 75000 + $SoakGroups * 250000)) {
        $process.Kill()
        $process.WaitForExit()
        throw 'Timed out before normal exit.'
    }
    $code = $process.ExitCode
} finally {
    $process.Dispose()
    $stdout.GetAwaiter().GetResult() | Set-Content -LiteralPath "$evidence/Stdout.txt"
    $stderr.GetAwaiter().GetResult() | Set-Content -LiteralPath "$evidence/Stderr.txt"
    $after = @(Get-BankEvidence)
    ConvertTo-Json -InputObject $after | Set-Content -LiteralPath "$evidence/BanksAfter.json"
    if (Test-Path -LiteralPath "$user/Saved/Passage61/Frames.csv") {
        Copy-Item -LiteralPath "$user/Saved/Passage61/Frames.csv" -Destination "$evidence/Frames.csv"
    }
    if (Test-Path -LiteralPath "$user/Saved/Passage60") {
        Copy-Item -LiteralPath "$user/Saved/Passage60" -Destination "$evidence/Captures" -Recurse
    }
}
$log = "$evidence/Walk.log"
Select-String -LiteralPath $log -Pattern 'LogPassage60:' | Select-Object -Last 25
if ($code -ne 0 -or !(Select-String -Quiet -LiteralPath $log -SimpleMatch 'PASSAGE60 RESULT PASS')) {
    throw "Passage proof failed, process exit $code."
}
if ($SoakGroups -and !(Select-String -Quiet -LiteralPath $log -SimpleMatch "PASSAGE62 SOAK PASS cycles=$($SoakGroups*4) returns=$($SoakGroups*5+2)")) {
    throw 'Soak did not report all physical returns.'
}
if (!$NullRHI -and !$Measure -and !$Control -and !$Reject -and !$SoakGroups) {
    $expectedViews = if ($Duck67 -or $Slip66) { 1 } elseif (($Slime65 -or $Floor64) -and $SourceLabel) { 2 } elseif ($Locked -or $Spur) { 3 } elseif ($StopDefense -or $Prepare -or $Claim) { 4 } else { 6 }
    if (@(Get-ChildItem -LiteralPath "$evidence/Captures" -Filter '*.png' -File).Count -lt $expectedViews) {
        throw 'Rendered proof is missing captures.'
    }
    if ($Slip66) {
        $slipViews = if ($SlipState -eq 'Preview') { @('66Preview') }
            elseif ($SlipState -eq 'Motion') { @('66Approach','Water0000','Water0224') }
            elseif ($SlipState -eq 'Detail') { @('66DetailA','66DetailB') }
            elseif ($SourceLabel) { @('66Restored') }
            elseif ($SlipState -eq 'Dash') { @('66Dash41','66Denied','66Dash44','66Dash50','66Dash53') }
            elseif ($SlipState -eq 'Ready') { @('66Entry','66Contact') }
            else { @('66Entry','66Motion','66Exit') }
        if (!$SourceLabel -and (Test-Path -LiteralPath "$evidence/Captures/66Stopped.png")) {
            $slipViews += @('66Mark','66DryExit')
        }
        foreach ($view in $slipViews) {
            if (!(Test-Path -LiteralPath "$evidence/Captures/$view.png" -PathType Leaf)) {
                throw "Slippery floor proof is missing $view."
            }
        }
    }
    if ($Duck67) {
        $duckViews = if ($SourceLabel -and $DuckState -eq 'Active') { @('67Paused','67Restored') }
            elseif ($SourceLabel -and $DuckState -ne 'Preview') { @('67Restored') }
            elseif ($DuckState -eq 'Timing') { @('67Landing','67Dash') }
            elseif ($DuckState -eq 'Preview') { @('67Approach') }
            elseif ($DuckState -eq 'Ready') { @('67Approach','67DryExit') }
            elseif ($DuckState -eq 'Plain') { @('67Approach','67DryExit','67Transformed','67Blocked','67Recovery') }
            elseif ($DuckState -in 'Closed','Active') { @('67Approach','67DryExit','67Transformed','67Blocked','67Recovery','67Closed') }
            else { @('67Approach','67DryExit','67Transformed','67Blocked','67Recovery','67Closed','67Claim') }
        if ($duckViews -contains '67Transformed') {
            $duckViews += @('67DuckPoof','67DuckDrift','67HeroPoof','67HeroDrift')
        }
        foreach ($view in $duckViews) {
            if (!(Test-Path -LiteralPath "$evidence/Captures/$view.png" -PathType Leaf)) {
                throw "Duck Curse proof is missing $view."
            }
        }
    }
}


if ($Measure) {
    $framePath = "$evidence/Frames.csv"
    if (!(Test-Path -LiteralPath $framePath -PathType Leaf)) { throw 'Frame CSV is missing.' }
    $header = Get-Content -LiteralPath $framePath -TotalCount 1
    $expectedHeader = 'frame,elapsed_ms,interval_ms,transition_id,phase,station_cm,game_ms,render_ms,rhi_ms,gpu_ms,private_bytes,vram_used_bytes,vram_budget_bytes,streaming_handles,loaded_streaming_levels,actor_count,gc_count,gc_wall_ms,active_pso_precompiles'
    if ($header -cne $expectedHeader) { throw 'Frame CSV schema differs from the passage metrics writer.' }
    $rows = @(Import-Csv -LiteralPath $framePath)
    if ($rows.Count -lt 2) { throw 'Frame CSV has fewer than two samples.' }
    $previousFrame = -1
    $previousElapsed = -1.0
    $culture = [Globalization.CultureInfo]::InvariantCulture
    foreach ($row in $rows) {
        $frame = [long]::Parse($row.frame, $culture)
        $elapsed = [double]::Parse($row.elapsed_ms, $culture)
        $interval = [double]::Parse($row.interval_ms, $culture)
        $validInterval = $interval -gt 0 -or ($previousFrame -eq -1 -and $interval -eq -1.0)
        if ($frame -le $previousFrame -or ![double]::IsFinite($elapsed) -or $elapsed -lt $previousElapsed -or
            ![double]::IsFinite($interval) -or !$validInterval -or $row.transition_id -notmatch '^[a-fA-F0-9]{32}$') {
            throw "Frame CSV has an invalid sample at frame $frame."
        }
        $previousFrame = $frame
        $previousElapsed = $elapsed
    }
    Write-Output "Validated $($rows.Count) frame samples in $framePath"
}
