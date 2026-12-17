param([string]$Cases)
$ErrorActionPreference='Stop'
$root=$PSScriptRoot
$relative='Win64Development/Archive/GirlSavior/Binaries/Win64/GirlSavior.exe'
foreach($case in $Cases.Split(',')){
  $build=if($case.StartsWith("Before")){"Before"}else{"Package"}
  $exe=Join-Path "$root/$build" $relative
  $dir=(New-Item -ItemType Directory -Path "$root/$case").FullName
  $profile=[guid]::NewGuid().ToString("N")
  $launch=@('/Game/Maps/TestMaps/CampPrototype','-unattended','-NoSplash','-NoSound','-NoCrashDialog','-RenderOffscreen','-windowed','-culture=ru','-d3d12','-ResX=2560','-ResY=1440','-ForceRes','-NoVSync',"-UserDir=$dir/User","-abslog=$dir/Game.log","-GirlSaviorWeaponTestProfile=$profile",'-ExecCmds=t.MaxFPS 0,r.VSync 0,r.ScreenPercentage 100,r.DynamicRes.OperationMode 0,sg.GlobalIlluminationQuality,sg.ReflectionQuality','-GirlSaviorGeneratedTableProbe=Generated','-GirlSaviorGeneratedTableProbeMission=Rescue.Liora','-GirlSaviorGeneratedTableProbeMap=/Game/Maps/TestMaps/RescueLioraGenerated','-GirlSaviorProbeSmallReturns','-GirlSaviorCompactSeed=0')

  if($case.EndsWith('Photo')){$launch+='-WallPhotos'}
  $launch | Set-Content "$dir/Args.txt"
  $app=Start-Process -FilePath $exe -WindowStyle Hidden -PassThru -ArgumentList ($launch | ForEach-Object {'"'+$_+'"'})
  if(!$app.WaitForExit(150000)){throw "Timeout $case PID $($app.Id)"}
  $app.ExitCode | Set-Content "$dir/Exit.txt"
  if($app.ExitCode -ne 0 -or !(Select-String -Quiet -Path "$dir/Game.log" -Pattern "GIRLSAVIOR_14C_PASS scenario=Generated mission=Rescue.Liora.*rooms=16")){throw "Failed $case"}
  if (Select-String -Quiet -Path "$dir/Game.log" -Pattern "Error: |Failed to compile Material|CDO Constructor|Using fallback gate|Keeping authored walls|Failed to find object.*Abyss") {throw "Invalid material $case"}
  "$case ok"
}



