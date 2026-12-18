# Run one isolated Step 68 witness through the mission door or Continue.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Label,
    [Parameter(Mandatory)][ValidateSet('I','I.Trial','II','III')][string]$Variant,
    [ValidateSet('Ready','Bypass','SideDash','Roll','Hit','Dash','ReverseDash','EarlyDash','ApproachDash','PlateDashTrial','Enemy','Miss','Kill','Closed','Opened','Preview','Active','Detail')][string]$State = 'Ready',
    [string]$PackagedExe,
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$SourceLabel,
    [switch]$VerifyEarlierBank,
    [string]$Case,
    [int]$Level,
    [int]$Seed,
    [switch]$PIE,
    [switch]$Muted,
    [switch]$NullRHI,
    [switch]$ManualHandoff
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
. "$PSScriptRoot/Boulder68Fixtures.ps1"
$fixture = $Boulder68Fixtures[$Variant]
if (!$PSBoundParameters.ContainsKey('Case')) { $Case = $fixture.Case }
if (!$PSBoundParameters.ContainsKey('Level')) { $Level = $fixture.Level }
if (!$PSBoundParameters.ContainsKey('Seed')) { $Seed = $fixture.Seed }
if ($PIE -and ($PackagedExe -or $NullRHI)) { throw 'PIE requires a rendered Editor session.' }
if ($ManualHandoff -and (!$PackagedExe -or !$SourceLabel -or $State -ne 'Preview' -or $NullRHI)) {
    throw 'Manual handoff requires a packaged rendered Preview restored from an isolated profile.'
}
$exe = if ($PackagedExe) { (Resolve-Path -LiteralPath $PackagedExe).Path }
    else { 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' }
$module = if ($PackagedExe) { $exe } else { "$root/Binaries/Win64/UnrealEditor-GirlSavior.dll" }
$hash = (Get-FileHash -LiteralPath $module).Hash
$runRoot = "$root/Saved/Boulder68"
$run = "$runRoot/$Label"
$source = if ($SourceLabel) { "$runRoot/$SourceLabel" }
$profile = [guid]::NewGuid().ToString('N')
$banks = @()
if ($source) {
    $record = Get-Content -LiteralPath "$source/Launch.json" -Raw | ConvertFrom-Json
    if ((!$VerifyEarlierBank -and $record.ModuleHash -ne $hash) -or $record.Variant -ne $Variant -or $record.Case -ne $Case -or
        $record.Profile -notmatch '^[a-f0-9]{32}$' -or
        !(Select-String -Quiet -LiteralPath "$source/Walk.log" -SimpleMatch 'PASSAGE60 RESULT PASS')) {
        throw 'Source fixture does not match the binary and variant or did not pass.'
    }
    $profile = $record.Profile
    $banks = @(Get-ChildItem -LiteralPath "$source/Saved/SaveGames" -Filter "E1_CampaignTest_${profile}_?.sav" -File |
        Sort-Object Name)
    if (!$banks.Count -or @($banks | Where-Object Attributes -Match 'ReparsePoint').Count) {
        throw 'Source profile must have isolated campaign banks.'
    }
}
if ($VerifyEarlierBank -and !$source) { throw 'Earlier bank verification requires -SourceLabel.' }
New-Item -ItemType Directory -Force -Path $runRoot | Out-Null
New-Item -ItemType Directory -Path $run | Out-Null
if ($banks.Count) {
    New-Item -ItemType Directory -Force -Path "$run/Saved/SaveGames" | Out-Null
    foreach ($bank in $banks) { Copy-Item -LiteralPath $bank.FullName -Destination "$run/Saved/SaveGames" }
}
$arguments = @('-Passage60Walk', "-Passage60Case=$Case", '-Passage62Check', '-Passage68Boulder',
    "-BoulderState=$State", "-Passage64Level=$Level", "-GirlSaviorCompactSeed=$Seed", '-unattended',
    '-nosplash', '-NoCrashDialog', '-ForceLogFlush', '-windowed', '-ForceRes', '-ResX=1280', '-ResY=720',
    '-d3d11', '-culture=ru', '-ExecCmds=t.MaxFPS 120', "-UserDir=$run/", "-abslog=$run/Walk.log",
    "-GirlSaviorWeaponTestProfile=$profile")
if ($PackagedExe) { $arguments += @('-Passage62Menu', '-RenderOffscreen') }
else {
    $startupMap = if ($source -and !$PIE) { '/Game/Maps/MainMenu' } else { '/Game/Maps/SeamlessWorld' }
    $arguments = @("$root/GirlSavior.uproject", $startupMap) + $arguments + @(
        '-nop4', '-NoLiveCoding', '-NoTurnkey', '-NoAssetRegistryCache',
        '-DisablePlugins=ModelContextProtocol,UnrealCanvas',
        '-ini:Engine:[/Script/PythonScriptPlugin.PythonScriptPluginSettings]:bRunPipInstallOnStartup=False')
    if ($PIE) {
        $config = "$run/Saved/Config/WindowsEditor"
        New-Item -ItemType Directory -Force -Path $config | Out-Null
        @('[/Script/UnrealEd.EditorLoadingSavingSettings]', 'bAutoSaveEnable=False',
            '[/Script/UnrealEd.LevelEditorPlaySettings]', 'LastExecutedPlayModeType=PlayMode_InEditorFloating',
            'NewWindowWidth=1280', 'NewWindowHeight=720', 'GameGetsMouseControl=True') |
            Set-Content -LiteralPath "$config/EditorPerProjectUserSettings.ini"
        $arguments += @('-RenderOffscreen', "-ExecutePythonScript=$PSScriptRoot/StartRosterPIE.py")
    } else {
        $arguments += @('-game', '-RenderOffscreen')
        if ($source) { $arguments += '-Passage62Menu' }
    }
}
if ($source) { $arguments += '-Passage60Source' }
elseif ($Case -eq 'Liora') { $arguments += '-Passage60Taught' }
if ($Muted) { $arguments += '-nosound' }
if ($NullRHI) { $arguments += '-NullRHI' }
if ($ManualHandoff) { $arguments += '-Boulder68Manual' }
@{ Binary=$exe; ModuleHash=$hash; Arguments=$arguments; Profile=$profile; Case=$Case; Level=$Level;
    Seed=$Seed; Variant=$Variant; State=$State; Source=$SourceLabel;
    SourceBankHashes=@($banks | ForEach-Object { (Get-FileHash -LiteralPath $_.FullName).Hash }) } |
    ConvertTo-Json | Set-Content -LiteralPath "$run/Launch.json"

$launch = [Diagnostics.ProcessStartInfo]::new($exe)
$launch.UseShellExecute = $false
$launch.CreateNoWindow = $true
$launch.RedirectStandardOutput = $true
$launch.RedirectStandardError = $true
$launch.WorkingDirectory = Split-Path -Parent $exe
foreach ($argument in $arguments) { $launch.ArgumentList.Add($argument) }
$process = [Diagnostics.Process]::Start($launch)
$stdout = $process.StandardOutput.ReadToEndAsync()
$stderr = $process.StandardError.ReadToEndAsync()
$log = "$run/Walk.log"
try {
    if ($ManualHandoff) {
        $deadline = (Get-Date).AddSeconds(45)
        $handedOff = $false
        while ((Get-Date) -lt $deadline -and !$process.HasExited) {
            if ((Test-Path -LiteralPath $log) -and
                (Select-String -Quiet -LiteralPath $log -SimpleMatch 'Boulder68 manual control')) {
                $handedOff = $true
                break
            }
            Start-Sleep -Milliseconds 250
        }
        # Close only this isolated witness once it has returned control to the player.
        if (!$process.HasExited) {
            $process.Kill()
            $process.WaitForExit()
        }
        if (!$handedOff) { throw "No manual handoff observed. See $log" }
    } else {
        if (!$process.WaitForExit(220000)) {
            $process.Kill()
            $process.WaitForExit()
            throw "Run timed out. See $log"
        }
        $code = $process.ExitCode
    }
} finally {
    $process.Dispose()
    $stdout.GetAwaiter().GetResult() | Set-Content -LiteralPath "$run/Stdout.txt"
    $stderr.GetAwaiter().GetResult() | Set-Content -LiteralPath "$run/Stderr.txt"
}
Select-String -LiteralPath $log -Pattern 'LogPassage60:.*(Boulder68|RESULT)' | Select-Object -Last 25
if (!$ManualHandoff -and ($code -ne 0 -or !(Select-String -Quiet -LiteralPath $log -SimpleMatch 'PASSAGE60 RESULT PASS'))) {
    throw "Passage proof failed with exit $code. See $log"
}
if (!(Select-String -Quiet -LiteralPath $log -Pattern "Boulder68 .*variant=Runtime\.RollingBoulder\.$([regex]::Escape($Variant))\s") -or
    !(Select-String -Quiet -LiteralPath $log -Pattern 'Boulder68 .*capFPS=120(?:\s|$)')) {
    throw "Missing variant or effective FPS cap evidence. See $log"
}
if ($ManualHandoff) { return }
if (!$NullRHI -and !(Get-ChildItem -LiteralPath "$run/Saved/Passage60" -Filter '68*.png' -File | Select-Object -First 1)) {
    throw "Missing rendered boulder evidence. See $run"
}
