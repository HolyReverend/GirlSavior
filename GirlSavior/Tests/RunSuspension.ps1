[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Label,
    [string]$PackagedExe,
    [switch]$NullRHI,
    [switch]$Spend,
    [switch]$LostDeposit,
    [switch]$TurnBack,
    [ValidateSet('Rear','Write','Missing','Quit','Lost')][string]$Fault,
    [ValidateSet('1280x720','1920x1080')][string]$Resolution = '1280x720',
    [switch]$Cold,
    [switch]$Finish,
    [switch]$Repeat,
    [switch]$Before,
    [switch]$After,
    [switch]$Step62
)
$ErrorActionPreference = 'Stop'
if (@($Cold, $Finish, $Repeat, $Before, $After).Where({ $_ }).Count -gt 1) {
    throw 'Select only one scenario switch.'
}
$root = Split-Path -Parent $PSScriptRoot
$step = if ($Step62) { '62' } else { '58' }
if ($Step62 -and !$PackagedExe) { throw 'Step62 requires a packaged executable.' }
$original = "$root/Saved/Step${step}Evidence/$Label"
$user = "$root/Saved/Seamless$step/$Label"
$phase = if ($Cold) { 'Cold' } elseif ($Finish) { 'Finish' } else { '' }
$evidence = if ($phase) { "$original/$phase" } else { $original }
$captureDir = "$user/Saved/Passage58$phase"
$map = '/Game/Maps/SeamlessWorld'
$exe = $PackagedExe
$scenario = @('-GirlSaviorCompactSeed=0')
if (Test-Path -LiteralPath $evidence) { throw 'Evidence already exists for this label and phase.' }
if ($phase) {
    $record = Get-Content -LiteralPath "$original/Launch.json" -Raw | ConvertFrom-Json
    $profileArg = @($record.Arguments | Where-Object { $_ -like '-GirlSaviorWeaponTestProfile=*' })
    if ($profileArg.Count -ne 1) { throw 'Re-entry requires the recorded isolated profile GUID.' }
    if ($record.Arguments -contains '-Passage58Spend') { $Spend = $true }
    if ($record.Arguments -contains '-Passage58Before') { $scenario += '-Passage58ReadBefore' }
    if ($record.Arguments -contains '-Passage58After') { $scenario += '-Passage58ReadAfter' }
    $scenario += "-Passage58$phase"
    if (!$PackagedExe -and $record.Binary -notlike '*UnrealEditor-Cmd.exe') { $exe = $record.Binary }
} else {
    if (Test-Path -LiteralPath $user) { throw 'Use a fresh label.' }
    New-Item -ItemType Directory -Path $user | Out-Null
    $profileArg = "-GirlSaviorWeaponTestProfile=$([guid]::NewGuid().ToString('N'))"
    if ($Repeat) { $scenario += '-Passage58Repeat' }
    if ($Before) { $scenario += '-Passage58Before' }
    if ($After) { $scenario += '-Passage58After' }
}
if ($Spend) { $scenario += '-Passage58Spend' }
if ($LostDeposit) { $scenario += '-Passage58LostDeposit' }
if ($TurnBack) {
    if (!$Cold -and !$Repeat) { throw 'TurnBack requires a suspended entrance.' }
    $scenario += '-Passage58TurnBack'
}
if ($Fault) {
    if (!$Cold) { throw 'Resume faults require Cold on an existing suspended save' }
    $scenario += "-Passage58Fault=$Fault"
}
$width,$height=$Resolution.Split('x')
New-Item -ItemType Directory -Path $evidence | Out-Null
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
ConvertTo-Json -InputObject @(Get-BankEvidence) | Set-Content -LiteralPath "$evidence/BanksBefore.json"
$arguments = @($map,'-Passage58Walk','-unattended','-nosplash','-nosound','-NoCrashDialog','-ForceLogFlush',
    '-windowed','-RenderOffscreen','-ForceRes',"-ResX=$width","-ResY=$height",'-d3d11','-ExecCmds=t.MaxFPS 120',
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
    else { $arguments += "-ExecutePythonScript=$PSScriptRoot/StartSuspensionPIE.py" }
} elseif ($NullRHI) {
    $arguments += '-NullRHI'
}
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
ConvertTo-Json -InputObject @(Get-BankEvidence) | Set-Content -LiteralPath "$evidence/BanksAfter.json"
Get-Content -LiteralPath $log | Select-String 'LogPassage58:' | Where-Object Line -NotMatch 'Sample phase' | Select-Object -Last 20
if (Test-Path -LiteralPath $captureDir) { Copy-Item -LiteralPath $captureDir "$evidence/Captures" -Recurse }
$verdict = if ($Before) { 'stopped before publication' } elseif ($After) { 'stopped after publication' } else { 'Suspension witness complete' }
if ($scenario -contains '-Passage58ReadBefore') { $verdict = 'verified previous active bank' }
if ($scenario -contains '-Passage58ReadAfter') { $verdict = 'verified committed Camp bank' }
if ($Fault -eq 'Quit') { $verdict = 'stopped before resume' }
if ($Fault -in 'Rear','Write','Missing') { $verdict = 'rollback kept suspended visit' }
if ($TurnBack -and !(Select-String -Quiet -LiteralPath $log -Pattern 'Bend reversal crossed')) { throw 'Missing reversal inside the gateway' }
if ($LostDeposit -and !(Select-String -Quiet -LiteralPath $log -Pattern 'GS58 deposit result=1')) { throw 'No lost deposit recovery' }
if ($Fault -eq 'Lost' -and !(Select-String -Quiet -LiteralPath $log -Pattern 'GS57 commit result=1')) { throw 'No lost resume recovery' }
if ($code -ne 0 -or !(Select-String -Quiet -LiteralPath $log -Pattern "PASSAGE58 RESULT PASS $verdict")) {
    throw "Passage proof failed, process exit $code"
}
if (!$NullRHI -and $verdict -eq 'Suspension witness complete') {
    $expected = @('01Camp', '02HUD')
    if ($Finish) { $expected += '09Objective' }
    if (!$Finish -and !$Cold) { $expected += @('05Exit1', '06Corridor1', '07Door1', '08CampDeposit1') }
    if ($Cold -or $Repeat) {
        $expected += @('03ClaimedCache', '04PriorRoom', '05Exit2', '06Corridor2', '07Door2', '08CampDeposit2')
    }
    foreach ($capture in $expected) {
        if (!(Test-Path -LiteralPath "$evidence/Captures/$capture.png")) { throw "Missing capture $capture" }
    }
}
