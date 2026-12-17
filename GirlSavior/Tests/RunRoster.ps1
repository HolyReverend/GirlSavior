[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Label,
    [Parameter(Mandatory)][ValidateSet('Gathering','Liora','Hunt','Recon','Borderland','Vault','Guardroom','VaultReplay','GuardroomReplay')][string]$Case,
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
    [switch]$Final
)
$ErrorActionPreference = 'Stop'
if ($PIE -and $PackagedExe) { throw 'PIE requires the Editor executable.' }
if ($Complete -and ($Locked -or $Death)) { throw 'Complete requires an admitted living run.' }
if ($Final -and !$Complete) { throw 'Final requires Complete.' }
if ($Locked -and $Death) { throw 'Choose either the locked-door or defeat scenario.' }
$root = Split-Path -Parent $PSScriptRoot
$exe = if ($PackagedExe) { (Resolve-Path -LiteralPath $PackagedExe).Path }
    else { 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' }
$user = "$root/Saved/Seamless60/$Label"
$evidence = "$root/Saved/Step60Evidence/$Label"
if ((Test-Path -LiteralPath $user) -or (Test-Path -LiteralPath $evidence)) { throw 'Use a fresh label.' }


$sourceRecord = $null
$sourceUser = $null
if ($SourceLabel) {
    $sourceRecord = "$root/Saved/Step60Evidence/$SourceLabel/Launch.json"
    $sourceUser = "$root/Saved/Seamless60/$SourceLabel"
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

$arguments = @('/Game/Maps/SeamlessWorld', '-Passage60Walk', "-Passage60Case=$Case", '-GirlSaviorCompactSeed=0',
    '-unattended', '-nosplash', '-nosound', '-NoCrashDialog', '-ForceLogFlush', '-windowed',
    '-RenderOffscreen', '-ForceRes', '-ResX=1280', '-ResY=720', '-d3d11', '-ExecCmds=t.MaxFPS 60',
    "-UserDir=$user/", "-abslog=$evidence/Walk.log", $profileArg)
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
    if (Test-Path -LiteralPath "$user/Saved/Passage60") {
        Copy-Item -LiteralPath "$user/Saved/Passage60" -Destination "$evidence/Captures" -Recurse
    }
}
$log = "$evidence/Walk.log"
Select-String -LiteralPath $log -Pattern 'LogPassage60:' | Select-Object -Last 25
if ($code -ne 0 -or !(Select-String -Quiet -LiteralPath $log -SimpleMatch 'PASSAGE60 RESULT PASS')) {
    throw "Passage proof failed, process exit $code."
}
if (!$NullRHI) {
    $expectedViews = if ($Locked) { 3 } elseif ($StopDefense -or $Prepare) { 4 } else { 6 }
    if (@(Get-ChildItem -LiteralPath "$evidence/Captures" -Filter '*.png' -File).Count -lt $expectedViews) {
        throw 'Rendered proof is missing captures.'
    }
}
