[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Label,
    [string]$PackagedExe,
    [switch]$PIE,
    [Parameter(Mandatory)][ValidateSet('Success','Final','SeedSpur','SeedOffer','Offer','SeedPortal','SeedStory','Story','QuitMenu','Death','Abandon','Cancel','Camp','Race','Write','Lost','Repeat','CancelNew','Replace','SeedActive','Active','Report','Acknowledge')][string]$Mode,
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Source58Label,
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$SourceTerminalLabel,
    [switch]$Roster,
    [switch]$Step62,
    [switch]$VerifyGallery,
    [ValidateSet('Outbound','Admitted','BeforeTerminal','AfterTerminal','Inbound','BeforeAck','AfterAck')][string]$StopAt,
    [switch]$NullRHI
)
$ErrorActionPreference = 'Stop'
if ($Source58Label -and $SourceTerminalLabel) { throw 'Select only one source fixture.' }
if ($Step62 -and (!$PackagedExe -or $PIE -or $Roster)) { throw 'Step62 requires a packaged executable.' }
if ($Mode -in 'Active','Report','Acknowledge' -and !$SourceTerminalLabel) {
    throw 'Cold checks require SourceTerminalLabel.'
}
$root = Split-Path -Parent $PSScriptRoot
$exe = if ($PackagedExe) { (Resolve-Path -LiteralPath $PackagedExe).Path }
    else { 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' }
$step = if ($Step62) { '62' } elseif ($Roster) { '60' } else { '59' }
$user = "$root/Saved/Seamless$step/$Label"
$evidence = "$root/Saved/Step${step}Evidence/$Label"
if ((Test-Path -LiteralPath $user) -or (Test-Path -LiteralPath $evidence)) { throw 'Use a fresh label.' }

$sourceRecord = $null
$sourceUser = $null
if ($Source58Label) {
    $depositStep = if ($Step62) { '62' } else { '58' }
    $sourceRecord = "$root/Saved/Step${depositStep}Evidence/$Source58Label/Launch.json"
    $sourceUser = "$root/Saved/Seamless$depositStep/$Source58Label"
} elseif ($SourceTerminalLabel) {
    $sourceRecord = "$root/Saved/Step${step}Evidence/$SourceTerminalLabel/Launch.json"
    $sourceUser = "$root/Saved/Seamless$step/$SourceTerminalLabel"
}
$profileArg = "-GirlSaviorWeaponTestProfile=$([guid]::NewGuid().ToString('N'))"
$sourceFiles = @()
if ($sourceRecord) {
    $record = Get-Content -LiteralPath $sourceRecord -Raw | ConvertFrom-Json
    $argsFromSource = @($record.Arguments | Where-Object { $_ -match '^-GirlSaviorWeaponTestProfile=[a-fA-F0-9]{32}$' })
    if ($argsFromSource.Count -ne 1 -or ($record.Arguments -notcontains "-UserDir=$sourceUser" -and $record.Arguments -notcontains "-UserDir=$sourceUser/")) {
        throw 'Source fixture has no matching isolated profile.'
    }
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
$arguments = @('/Game/Maps/MainMenu', '-Passage59Walk', "-Passage59Mode=$Mode", '-GirlSaviorCompactSeed=0',
    '-unattended', '-nosplash', '-nosound', '-NoCrashDialog', '-ForceLogFlush', '-windowed',
    '-RenderOffscreen', '-ForceRes', '-ResX=1280', '-ResY=720', '-d3d11', '-ExecCmds=t.MaxFPS 120',
    "-UserDir=$user/", "-abslog=$evidence/Walk.log", $profileArg)
if ($Mode -eq 'SeedPortal') {
    $arguments = @($arguments | Where-Object { $_ -notlike '-GirlSaviorCompactSeed=*' })
    $arguments += @('-GirlSaviorCompactSeed=693317394', '-Passage57Rescue')
}
if ($Step62) {
    $arguments = @($arguments | Where-Object { $_ -ne '/Game/Maps/MainMenu' })
}
if ($VerifyGallery) {
    if (!$Step62 -or $Mode -ne 'Active') { throw 'Cold gallery verification needs Step62 Active.' }
    $arguments += '-Passage62Claimed'
}
if ($Source58Label) { $arguments += '-Passage59Suspended' }
if ($StopAt) { $arguments += "-Passage59Stop=$StopAt" }
if ($NullRHI) { $arguments += '-NullRHI' }
$module = $exe
if (!$PackagedExe) {
    $module = "$root/Binaries/Win64/UnrealEditor-GirlSavior.dll"
    $arguments = @("$root/GirlSavior.uproject") + $arguments + @('-nop4','-NoLiveCoding','-NoTurnkey',
        '-NoAssetRegistryCache','-DisablePlugins=ModelContextProtocol,UnrealCanvas',
        '-ini:Engine:[/Script/PythonScriptPlugin.PythonScriptPluginSettings]:bRunPipInstallOnStartup=False')
    if ($PIE) {
        $arguments += "-ExecutePythonScript=$PSScriptRoot/StartTerminalPIE.py"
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
$interrupted = $false
try {
    if ($StopAt) {
        $deadline = [DateTime]::UtcNow.AddSeconds(130)
        while (!$process.WaitForExit(100) -and [DateTime]::UtcNow -lt $deadline) {
            if ((Test-Path -LiteralPath "$evidence/Walk.log") -and
                (Select-String -Quiet -LiteralPath "$evidence/Walk.log" -SimpleMatch "STOP59 boundary=$StopAt ")) {
                $process.Kill()
                $interrupted = $true
                break
            }
        }
    }
    if (!$process.WaitForExit(220000)) {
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
}
if (Test-Path "$user/Saved/Passage59") { Copy-Item -LiteralPath "$user/Saved/Passage59" -Destination "$evidence/Captures" -Recurse }
$log = "$evidence/Walk.log"
Select-String -LiteralPath $log -Pattern 'LogPassage59:' | Select-Object -Last 20
if ($StopAt) {
    if (!$interrupted -or $code -eq 0) { throw 'Expected an interrupted process.' }
    return
}
if ($code -ne 0 -or !(Select-String -Quiet -LiteralPath $log -Pattern 'PASSAGE59 RESULT PASS')) {
    throw "Passage proof failed, process exit $code."
}
if ($Mode -in 'Active','Report','Cancel','Camp','CancelNew','Story','Offer','QuitMenu' -and (Compare-Object @($before | ConvertTo-Json -Depth 3) @($after | ConvertTo-Json -Depth 3))) {
    throw 'Cold read rewrote campaign files.'
}
