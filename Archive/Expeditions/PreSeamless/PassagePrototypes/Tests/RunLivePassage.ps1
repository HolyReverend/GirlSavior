[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Label,
    [string]$PackagedExe,
    [switch]$NullRHI,
    [switch]$Cold,
    [switch]$Cache,
    [switch]$Objective,
    [switch]$Max,
    [switch]$Rescue,
    [switch]$Reverse,
    [switch]$Oscillate,
    [int]$Seed,
    [ValidateSet('Missing','Nav','Write','Lost')][string]$Fault
)
$ErrorActionPreference = 'Stop'
if ($Objective) {
    if ($Cold -or $PackagedExe) { throw 'Objective is a separate Editor-only follow-up after the 1/2 checkpoint.' }
    $Cache = $true
}
if ($Cache -and ($Cold -or $Rescue -or $Fault)) { throw 'Cache requires a fresh Gathering admission without fault injection.' }
if ($Oscillate -and ($Cold -or $Cache -or $Rescue -or $Reverse -or $Fault)) {
    throw 'Oscillate requires a fresh Gathering admission-only run without other reversals or fault injection.'
}
$root = Split-Path -Parent $PSScriptRoot
$original = "$root/Saved/Step57Evidence/$Label"
$user = "$root/Saved/Seamless57/$Label"
$evidence = if ($Cold) { "$original/Cold" } else { $original }
$captureDir = if ($Cold) { "$user/Saved/Passage57Cold" } else { "$user/Saved/Passage57" }
$map = '/Game/Maps/SeamlessWorld'
$exe = $PackagedExe
function Get-BankEvidence {
    Get-ChildItem -LiteralPath "$user/Saved/SaveGames" -Filter '*.sav' -File -Recurse |
        Sort-Object FullName | ForEach-Object {
            [ordered]@{
                Path = [IO.Path]::GetRelativePath($user, $_.FullName)
                SHA256 = (Get-FileHash -LiteralPath $_.FullName).Hash
                LastWriteUtc = $_.LastWriteTimeUtc.ToString('O')
            }
        }
}
if ($Cold) {
    $record = Get-Content -LiteralPath "$original/Launch.json" -Raw | ConvertFrom-Json
    if ($record.Arguments -contains '-Passage57Cache') { throw 'Use an admission-only run for cold reconstruction.' }
    if (!(Test-Path -LiteralPath "$user/Saved/Passage57/Checkpoint.txt")) { throw 'Cold reconstruction requires an admitted checkpoint.' }
    if ($Max -or $Rescue -or $Reverse -or $Fault -or $PSBoundParameters.ContainsKey('Seed')) {
        throw 'Cold reconstruction reuses the recorded case. Set only Label, PackagedExe or NullRHI.'
    }
    $profileArg = @($record.Arguments | Where-Object { $_ -like '-GirlSaviorWeaponTestProfile=*' })
    if ($profileArg.Count -ne 1) { throw 'Cold reconstruction requires the recorded isolated profile GUID.' }
    $scenario = @($record.Arguments | Where-Object { $_ -match '^-(Passage57(Max|Rescue)|GirlSaviorCompactSeed=)' })
    $scenario += '-Passage57Cold'
    if (!$PackagedExe -and $record.Binary -notlike '*UnrealEditor-Cmd.exe') { $exe = $record.Binary }
    if (Test-Path -LiteralPath $evidence) { throw 'Cold evidence already exists for this label.' }
    New-Item -ItemType Directory -Path $evidence | Out-Null
    $banksBefore = @(Get-BankEvidence)
    if (!$banksBefore.Count) { throw 'Cold reconstruction requires existing save bank files.' }
    ConvertTo-Json -InputObject $banksBefore | Set-Content -LiteralPath "$evidence/BanksBefore.json"
    $committedBanks = Get-Content -LiteralPath "$original/BanksAfter.json" -Raw
    if ((ConvertTo-Json -InputObject $banksBefore) -cne $committedBanks.TrimEnd()) {
        throw 'Cold reconstruction banks differ from the original run evidence.'
    }
} else {
    if ((Test-Path -LiteralPath $user) -or (Test-Path -LiteralPath $evidence)) { throw 'Use a fresh label.' }
    New-Item -ItemType Directory -Path $evidence,$user | Out-Null
    $profileArg = "-GirlSaviorWeaponTestProfile=$([guid]::NewGuid().ToString('N'))"
    if (!$PSBoundParameters.ContainsKey('Seed') -and $Rescue) { $Seed = 693317394 }
    $scenario = @("-GirlSaviorCompactSeed=$Seed")
    if ($Max) { $scenario += '-Passage57Max' }
    if ($Rescue) { $scenario += '-Passage57Rescue' }
    if ($Reverse) { $scenario += '-Passage57Reverse' }
    if ($Oscillate) { $scenario += '-Passage58Oscillate' }
    if ($Cache) { $scenario += '-Passage57Cache' }
    if ($Fault) { $scenario += "-Passage57Fault=$Fault" }
}
$arguments = @($map,'-Passage57Walk','-unattended','-nosplash','-nosound','-NoCrashDialog','-ForceLogFlush',
    '-windowed','-RenderOffscreen','-ForceRes','-ResX=1280','-ResY=720','-d3d11','-ExecCmds=t.MaxFPS 60',
    "-UserDir=$user","-abslog=$evidence/Walk.log") + $profileArg + $scenario
if (!$exe) {
    $exe = 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
    $config = "$user/Saved/Config/WindowsEditor"
    New-Item -ItemType Directory -Path $config -Force | Out-Null
    @('[/Script/UnrealEd.EditorLoadingSavingSettings]','bAutoSaveEnable=False',
        '[/Script/UnrealEd.LevelEditorPlaySettings]','LastExecutedPlayModeType=PlayMode_InEditorFloating',
        'NewWindowWidth=1280','NewWindowHeight=720','GameGetsMouseControl=True') |
        Set-Content -LiteralPath "$config/EditorPerProjectUserSettings.ini"
    $arguments = @("$root/GirlSavior.uproject") + $arguments + @('-nop4','-NoLiveCoding','-NoTurnkey',
        '-NoAssetRegistryCache','-DisablePlugins=ModelContextProtocol,UnrealCanvas',
        '-ini:Engine:[/Script/PythonScriptPlugin.PythonScriptPluginSettings]:bRunPipInstallOnStartup=False')
    if ($NullRHI) { $arguments += @('-game','-NullRHI') }
    else { $arguments += "-ExecutePythonScript=$PSScriptRoot/StartLivePassagePIE.py" }
} elseif ($NullRHI) {
    $arguments += '-NullRHI'
}
if ($Objective) { $arguments += '-Passage57Objective' }
$launch = [Diagnostics.ProcessStartInfo]::new((Resolve-Path -LiteralPath $exe).Path)
$launch.UseShellExecute = $false
$launch.CreateNoWindow = $true
$launch.RedirectStandardOutput = $true
$launch.RedirectStandardError = $true
$launch.WorkingDirectory = Split-Path -Parent $launch.FileName
foreach ($argument in $arguments) { $launch.ArgumentList.Add($argument) }
$binary = if ($launch.FileName -notlike '*UnrealEditor-Cmd.exe') { $exe } else { "$root/Binaries/Win64/UnrealEditor-GirlSavior.dll" }
@{Binary=$launch.FileName; ModuleHash=(Get-FileHash $binary).Hash; Arguments=$arguments} |
    ConvertTo-Json | Set-Content "$evidence/Launch.json"
$process = [Diagnostics.Process]::Start($launch)
$stdout = $process.StandardOutput.ReadToEndAsync()
$stderr = $process.StandardError.ReadToEndAsync()
if (!$process.WaitForExit(360000)) {
    $process.Kill()
    throw 'Timed out before normal exit'
}
$log = "$evidence/Walk.log"
$code = $process.ExitCode
$process.Dispose()
$stderr.GetAwaiter().GetResult() | Set-Content "$evidence/Stderr.txt"
if ($Cold) {
    $banksAfter = @(Get-BankEvidence)
    ConvertTo-Json -InputObject $banksAfter | Set-Content -LiteralPath "$evidence/BanksAfter.json"
    if ((ConvertTo-Json -InputObject $banksBefore -Compress) -cne (ConvertTo-Json -InputObject $banksAfter -Compress)) {
        throw 'Cold reconstruction changed the save banks.'
    }
} elseif (Test-Path -LiteralPath "$user/Saved/SaveGames") {
    ConvertTo-Json -InputObject @(Get-BankEvidence) | Set-Content -LiteralPath "$evidence/BanksAfter.json"
}
Get-Content $log | Select-String 'LogPassage57:' | Where-Object Line -NotMatch 'Sample world' | Select-Object -Last 14
if (Test-Path -LiteralPath $captureDir) { Copy-Item -LiteralPath $captureDir "$evidence/Captures" -Recurse }
if ($code -ne 0 -or !(Test-Path -LiteralPath $log) -or !(Select-String -Quiet -Path $log -Pattern 'PASSAGE57 RESULT PASS')) {
    throw "Passage proof failed, process exit $code"
}
if ($Objective -and !(Select-String -Quiet -Path $log -Pattern 'Objective verified 2/2')) { throw 'Missing objective gate witness' }
if ($Oscillate -and (!(Select-String -Quiet -Path $log -Pattern 'Door oscillation partial backstep .*requests=3 returns=2') -or
    !(Select-String -Quiet -Path "$evidence/Captures/Checkpoint.txt" -Pattern 'visit=1 .*objective=0/2'))) {
    throw 'Missing doorway oscillation or initial Gathering checkpoint witness'
}
if ($Fault) {
    $expectedFault = switch ($Fault) {
        'Missing' { 'GS57 failure stage=catalog' }
        'Nav' { 'GS57 failure stage=navigation' }
        'Write' { 'GS57 failure stage=checkpoint' }
        'Lost' { 'GS57 commit result=1 .*fault=Lost' }
    }
    if (!(Select-String -Quiet -Path $log -Pattern $expectedFault)) { throw "Stage mismatch, expected $expectedFault" }
    if ($Fault -eq 'Write' -and (!(Select-String -Quiet -Path $log -Pattern 'Rejected write contained and returned') -or
        !(Select-String -Quiet -Path $log -Pattern 'GS57 commit result=0 generation=1'))) { throw 'No verified retry after failed write' }
}
if (!$NullRHI) {
    $expected = if ($Cold) {'01ColdReady'} elseif ($Fault -in 'Missing','Nav','Write') {'05Returned'} else {'01Camp','02Entrance','03Passage','04Ward','06Active'}
    if ($Cache) { $expected += '07CacheCheckpoint' }
    foreach ($capture in $expected) {
        if (!(Test-Path -LiteralPath "$evidence/Captures/$capture.png")) { throw "Missing capture $capture" }
    }
}
