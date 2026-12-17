[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Label,
    [string]$PackagedExe,
    [switch]$Prepared,
    [switch]$Faults,
    [ValidateSet("1280x720","1920x1080","2560x1080")][string]$Resolution = "1280x720"
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$evidence = "$root/Saved/Step56Evidence/$Label"
$user = "$root/Saved/Seamless56/$Label"
if ((Test-Path -LiteralPath $user) -or (Test-Path -LiteralPath $evidence)) { throw 'Use a fresh label.' }
New-Item -ItemType Directory -Path $evidence,$user | Out-Null
$map = '/Game/Maps/SeamlessWorld'
$exe = $PackagedExe
$width, $height = $Resolution.Split('x')
$arguments = @($map,'-Passage56Walk','-unattended','-nosplash','-nosound','-NoCrashDialog','-ForceLogFlush',
    '-windowed','-RenderOffscreen','-ForceRes',"-ResX=$width","-ResY=$height",'-d3d11','-ExecCmds=t.MaxFPS 60',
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
    $arguments += "-ExecutePythonScript=$PSScriptRoot/StartSeamlessWorldPIE.py"
}
if ($Prepared) { $arguments += '-Passage56Prepared' }
if ($Faults) {
    if ($Prepared) { throw 'Faults require the three-trip route' }
    $arguments += '-Passage56Faults'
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
Get-Content $log | Select-String 'LogPassage56:' | Where-Object Line -NotMatch 'Sample world' | Select-Object -Last 14
if (Test-Path "$user/Saved/Passage56") { Copy-Item "$user/Saved/Passage56" "$evidence/Captures" -Recurse }
if ($code -ne 0 -or !(Select-String -Quiet -Path $log -Pattern 'PASSAGE56 RESULT PASS')) {
    throw "Seamless world walk failed, process exit $code"
}
if ($Faults) {
    foreach ($event in 'Injected destination failure','Ignored expired response','Injected Camp visibility timeout') {
        if (!(Select-String -Quiet -Path $log -Pattern $event)) { throw "Missing $event" }
    }
}
$expected = @('01Camp','03Entrance','04MidpointOut','05GatewayOut','06Mock','07GatewayBack','08Returned')
if ($Prepared) { $expected += '02Table' }
else { $expected += '09ReverseA','10ReverseB' }
foreach ($capture in $expected) {
    if (!(Test-Path -LiteralPath "$evidence/Captures/$capture.png")) { throw "Missing capture $capture" }
}
