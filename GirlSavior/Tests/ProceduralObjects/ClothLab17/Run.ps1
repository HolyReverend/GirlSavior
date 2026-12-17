param($Series,$Mode,$Variants="0,1,2,3,4")

$Build="Win2"
$ErrorActionPreference='Stop'
$r=$PSScriptRoot
$exe=Join-Path $r "$Build/Win64Development/Archive/Lab/Binaries/Win64/Lab.exe"
foreach($v in $Variants.Split(',')){
 $dir=(New-Item -ItemType Directory -Path "$r/$Series/$v").FullName
 $cmds='t.MaxFPS 0,r.VSync 0,r.ScreenPercentage 100,r.DynamicRes.OperationMode 0,sg.GlobalIlluminationQuality,sg.ReflectionQuality,r.Nanite.Tessellation,Lab.Measure'
 if ($Series -eq "C3") { $cmds='r.AntiAliasingMethod 1,'+$cmds }
 $launch=@('/Engine/Maps/Entry?game=/Script/Engine.GameModeBase',"-Study=$v",'-unattended','-NoSplash','-NoSound','-NoCrashDialog','-RenderOffscreen','-windowed','-d3d12','-sm6','-ResX=1920','-ResY=1080','-ForceRes','-NoVSync',"-UserDir=$dir/User","-abslog=$dir/Game.log","-ExecCmds=$cmds")
 $launch+=@('-ini:Input:[/Script/Engine.InputSettings]:DefaultPlayerInputClass=/Script/EnhancedInput.EnhancedPlayerInput','-ini:Input:[/Script/Engine.InputSettings]:DefaultInputComponentClass=/Script/EnhancedInput.EnhancedInputComponent')
 if($Mode -eq "Clip"){ $launch=$launch -replace "1920","960" -replace "1080","540"}
 $launch+="-"+$Mode
 $launch | Set-Content "$dir/Args.txt"
 $app=Start-Process -FilePath $exe -WindowStyle Hidden -PassThru -ArgumentList ($launch | ForEach-Object {'"'+$_+'"'})
 if(!$app.WaitForExit(180000)){throw "Timeout $v PID $($app.Id)"}
 $app.ExitCode | Set-Content "$dir/Exit.txt"
 if($app.ExitCode -ne 0 -or !(Test-Path "$dir/User/Saved/Cloth.csv")){throw "Failed $v"}
 if($Mode -eq "Photo"){Copy-Item "$dir/User/Saved/*.png" "$r/Images"}
 if($Mode -eq "Clip"){Copy-Item "$dir/User/Saved/*.jpg" "$r/Motion"}
 "$Series/$v ok"
}
