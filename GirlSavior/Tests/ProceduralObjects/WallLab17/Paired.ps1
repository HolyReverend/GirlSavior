param([string]$Build,[string]$Series,[string]$Variants,[switch]$Photo,[switch]$NoTess)
$ErrorActionPreference='Stop'
$r=$PSScriptRoot
$exe=Join-Path $r "$Build/Win64Development/Archive/Lab/Binaries/Win64/Lab.exe"
foreach($v in $Variants.Split(',')){
 $dir=(New-Item -ItemType Directory -Path "$r/$Series/$v").FullName
 $cmds='t.MaxFPS 0,r.VSync 0,r.ScreenPercentage 100,r.DynamicRes.OperationMode 0,sg.GlobalIlluminationQuality,sg.ReflectionQuality,r.Nanite.Tessellation,Lab.Measure'
 if ($NoTess) { $cmds='r.Nanite.Tessellation 0,'+$cmds }
 $launch=@('/Engine/Maps/Entry?game=/Script/Engine.GameModeBase',"-WallVariant=$v",'-WallPaired','-unattended','-NoSplash','-NoSound','-NoCrashDialog','-RenderOffscreen','-windowed','-d3d12','-sm6','-ResX=2560','-ResY=1440','-ForceRes','-NoVSync',"-UserDir=$dir/User","-abslog=$dir/Game.log","-ExecCmds=$cmds")
 $launch+=@('-ini:Input:[/Script/Engine.InputSettings]:DefaultPlayerInputClass=/Script/EnhancedInput.EnhancedPlayerInput','-ini:Input:[/Script/Engine.InputSettings]:DefaultInputComponentClass=/Script/EnhancedInput.EnhancedInputComponent')
 if($Photo){$launch+='-WallPhoto'}
 $launch | Set-Content "$dir/Args.txt"
 $app=Start-Process -FilePath $exe -WindowStyle Hidden -PassThru -ArgumentList ($launch | ForEach-Object {'"'+$_+'"'})
 if(!$app.WaitForExit(240000)){throw "Timeout $v PID $($app.Id)"}
 $app.ExitCode | Set-Content "$dir/Exit.txt"
 if($app.ExitCode -ne 0 -or !(Test-Path "$dir/User/Saved/Wall.csv")){throw "Failed $v"}
 if($Photo){
   foreach($i in 0..3){ Copy-Item -LiteralPath "$dir/User/Saved/$v-$i.png" -Destination "$r/Images/$v-$i.png" }
 }
 "$Series/$v ok"
}

