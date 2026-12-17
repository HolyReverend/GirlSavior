param([string]$Label,[string]$Task)
$ErrorActionPreference='Stop'
$root=$PSScriptRoot
$project=(Resolve-Path "$root/../..").Path
$ue='C:/Program Files/Epic Games/UE_5.9/Engine'
if ($Task -eq 'Build') {
  & "$ue/Build/BatchFiles/Build.bat" GirlSaviorEditor Win64 Development "-Project=$project/GirlSavior.uproject" -WaitMutex -NoHotReloadFromIDE *> "$root/$Label.log"
  Get-Content "$root/$Label.log" -Tail 12
  exit $LASTEXITCODE
}
$opts=@("$project/GirlSavior.uproject",'-unattended','-nosound','-nosplash','-nop4','-NoScreenMessages','-NoLiveCoding','-DDC=(EnginePak=InstalledEnginePak,Local)',"-LocalDataCachePath=$project/Saved/RuntimeExpeditionGeneration/38/DDC",'-SkipZenStore','-DisablePlugins=ModelContextProtocol,UnrealCanvas','-ini:Engine:[/Script/PythonScriptPlugin.PythonScriptPluginSettings]:bRunPipInstallOnStartup=False','-NoCrashDialog','-NoZenAutolaunch','-NoTurnkey','-NoAssetRegistryCache','-stdout','-FullStdOutLogOutput',"-UserDir=$root/$Label-User","-abslog=$root/$Label.log")
if ($Task -eq 'Tests') {
 $opts+=@('-NullRHI','-GirlSaviorStep39ReadLegacyBanks','-ExecCmds=Automation RunTests GirlSavior.','-TestExit=Automation Test Queue Empty',"-ReportExportPath=$root/$Label-Report")
} else {
 $opts+=@('-run=pythonscript',"-script=$root/$Task.py",'-AllowCommandletRendering','-RenderOffscreen','-d3d11')
}
& "$ue/Binaries/Win64/UnrealEditor-Cmd.exe" @opts *> "$root/$Label.stdout"
$code=$LASTEXITCODE
Get-Content "$root/$Label.stdout" -Tail 12
exit $code

