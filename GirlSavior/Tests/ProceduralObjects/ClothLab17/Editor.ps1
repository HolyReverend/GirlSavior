param($Label,$Task)
$ErrorActionPreference='Stop'
$r=$PSScriptRoot
$pr="$r/Lab/Lab.uproject"
$ue='C:/Program Files/Epic Games/UE_5.9/Engine'
if ($Task -eq 'Build') { & "$ue/Build/BatchFiles/Build.bat" LabEditor Win64 Development "-Project=$pr" -WaitMutex -NoHotReloadFromIDE -MaxParallelActions=6 *> "$r/$Label.log" }
else {
$opts=@($pr,'-unattended','-nosound','-nosplash','-nop4','-NoScreenMessages','-NoLiveCoding','-DDC=(EnginePak=InstalledEnginePak,Local)',"-LocalDataCachePath=$r/../RuntimeExpeditionGeneration/38/DDC",'-SkipZenStore','-DisablePlugins=ModelContextProtocol,UnrealCanvas','-ini:Engine:[/Script/PythonScriptPlugin.PythonScriptPluginSettings]:bRunPipInstallOnStartup=False','-NoCrashDialog','-NoZenAutolaunch','-NoTurnkey','-stdout','-FullStdOutLogOutput',"-UserDir=$r/$Label-User","-abslog=$r/$Label.log",'-run=pythonscript',"-script=$r/$Task.py",'-AllowCommandletRendering','-RenderOffscreen','-d3d12','-sm6')
& "$ue/Binaries/Win64/UnrealEditor-Cmd.exe" @opts *> "$r/$Label.stdout"
}
$code=$LASTEXITCODE; Get-Content "$r/$Label.log" -Tail 10;exit $code
