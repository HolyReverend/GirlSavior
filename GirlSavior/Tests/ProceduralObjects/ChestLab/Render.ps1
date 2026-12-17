Push-Location (Resolve-Path "$PSScriptRoot/../../..")
try {
    & 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' "$PWD/GirlSavior/GirlSavior.uproject" /Game/Maps/TestMaps/ResourceGathering?game=/Script/Engine.GameModeBase -game -ChestStudio -ExecCmds="GirlSavior.ChestLab" -RenderOffscreen -ResX=1280 -ResY=900 -windowed -unattended -nosound -NoSplash -NoLiveCoding "-UserDir=$PWD/GirlSavior/Saved/ChestLab/Render" "-abslog=$PWD/GirlSavior/Saved/ChestLab/Render.log" -ini:Engine:[/Script/PythonScriptPlugin.PythonScriptPluginSettings]:bRunPipInstallOnStartup=False
    if ($LASTEXITCODE -ne 0) { throw "Unreal exited with $LASTEXITCODE" }
} finally { Pop-Location }
