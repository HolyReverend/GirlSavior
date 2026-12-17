param([string]$Cases)
$ErrorActionPreference='Stop'
$root=$PSScriptRoot
foreach($case in $Cases.Split(',')){
  $build=if($case.StartsWith("Before")){"Control"}else{"Final"}
  $exe=Join-Path $root "$build/Win64Development/Archive/GirlSavior/Binaries/Win64/GirlSavior.exe"
  $dir=(New-Item -ItemType Directory -Path "$root/$case").FullName
  $profile=[guid]::NewGuid().ToString("N")
  $launch=@('/Game/Maps/TestMaps/ResourceGathering?game=/Script/Engine.GameModeBase','-ChestStudio','-unattended','-NoSplash','-NoSound','-NoCrashDialog','-RenderOffscreen','-windowed','-culture=ru','-d3d12','-ResX=2560','-ResY=1440','-ForceRes','-NoVSync',"-UserDir=$dir/User","-abslog=$dir/Game.log","-GirlSaviorWeaponTestProfile=$profile",'-ExecCmds=t.MaxFPS 0,r.VSync 0,r.ScreenPercentage 100,r.DynamicRes.OperationMode 0,sg.GlobalIlluminationQuality,sg.ReflectionQuality,GirlSavior.ChestLab')
  if($case.EndsWith('Photo')){$launch+='-PhotoChest'}
  $launch | Set-Content "$dir/Args.txt"
  $app=Start-Process -FilePath $exe -WindowStyle Hidden -PassThru -ArgumentList ($launch | ForEach-Object {'"'+$_+'"'})
  if(!$app.WaitForExit(120000)){throw "Timeout $case PID $($app.Id)"}
  $app.ExitCode | Set-Content "$dir/Exit.txt"
  if($app.ExitCode -ne 0 -or !(Test-Path "$dir/User/Saved/ChestFrames.csv")){throw "Failed $case"}
  if (Select-String -Quiet -Path "$dir/Game.log" -Pattern "Failed to compile Material|CDO Constructor|Fatal error|Failed to find object.*Abyss") {throw "Invalid material $case"}
  "$case ok"
}

