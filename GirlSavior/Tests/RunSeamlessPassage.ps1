[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Label,
    [string]$PackagedExe,
    [switch]$NullRHI
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$evidence = "$root/Saved/Step54Evidence/$Label"
$user = "$root/Saved/Seamless54/$Label"
if ((Test-Path -LiteralPath $user) -or (Test-Path -LiteralPath $evidence)) { throw 'Use a fresh label.' }
New-Item -ItemType Directory -Path $evidence,$user | Out-Null
$map = '/Game/Maps/TestMaps/SeamlessPassageProof'
$exe = $PackagedExe
$arguments = @($map,'-Passage54Walk','-unattended','-nosplash','-nosound','-NoCrashDialog','-ForceLogFlush',
    '-windowed','-RenderOffscreen','-ForceRes','-ResX=1280','-ResY=720','-d3d11','-ExecCmds=t.MaxFPS 60',
    "-UserDir=$user","-abslog=$evidence/Walk.log", "-GirlSaviorWeaponTestProfile=$([guid]::NewGuid().ToString('N'))")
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
    else { $arguments += "-ExecutePythonScript=$PSScriptRoot/StartPassageProofPIE.py" }
}
$launch = [Diagnostics.ProcessStartInfo]::new((Resolve-Path -LiteralPath $exe).Path)
$launch.UseShellExecute = $false
$launch.CreateNoWindow = $true
$launch.RedirectStandardOutput = $true
$launch.RedirectStandardError = $true
$launch.WorkingDirectory = Split-Path -Parent $launch.FileName
foreach ($argument in $arguments) { $launch.ArgumentList.Add($argument) }
$binary = if ($PackagedExe) { $exe } else { "$root/Binaries/Win64/UnrealEditor-GirlSavior.dll" }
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
Get-Content $log | Select-String 'LogPassage54:' | Where-Object Line -NotMatch 'Sample world' | Select-Object -Last 14
if (Test-Path "$user/Saved/Passage54") { Copy-Item "$user/Saved/Passage54" "$evidence/Captures" -Recurse }
if ($code -ne 0 -or !(Select-String -Quiet -Path $log -Pattern 'PASSAGE54 RESULT PASS')) {
    throw "Passage proof failed, process exit $code"
}
if (!$NullRHI -and @(Get-ChildItem "$evidence/Captures" -Filter '*.png').Count -ne 10) { throw 'Missing captures' }
