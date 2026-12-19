[CmdletBinding()]
param([string]$BuildRoot = "$PSScriptRoot/../Saved/Step76/Acceptance")
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $BuildRoot).Path
$binary = (Resolve-Path -LiteralPath "$root/Win64Development/Archive/GirlSavior/Binaries/Win64/GirlSavior.exe").Path
$manual = (New-Item -ItemType Directory -Force -Path "$root/Preview").FullName
$shell = New-Object -ComObject WScript.Shell
function New-SummonerShortcut([string]$Name, [string]$Map, [bool]$Mute) {
    $file = Join-Path $manual "$Name.lnk"
    $shortcut = $shell.CreateShortcut($file)
    $shortcut.TargetPath = $binary
    $shortcut.WorkingDirectory = Split-Path -Parent $binary
    $shortcut.Description = $Name
    $sound = if ($Mute) { ' -NoSound' } else { '' }
    $profile = "Summoner76$Map" + $(if ($Mute) { "Mute" } else { "Sound" })
    $user = (New-Item -ItemType Directory -Force -Path "$root/Profiles/$profile").FullName
    $namespace = [guid]::NewGuid().ToString('N')
    $options = "/Game/Maps/TestMaps/Summoner$Map -windowed -ResX=1280 -ResY=720 -nosplash -d3d11 -culture=ru -GirlSaviorWeaponCombatTest -GirlSaviorWeaponTestProfile=$namespace `"-UserDir=$user/`" `"-ExecCmds=t.MaxFPS 120`"$sound"
    $shortcut.Arguments = $options
    $shortcut.Save()
    $saved = $shell.CreateShortcut($file)
    if ($saved.TargetPath -ne $binary -or $saved.Arguments -ne $options) { throw "Shortcut did not round-trip: $file" }
    Get-Item -LiteralPath $file
}
New-SummonerShortcut '01 Призыватель' Solo $false
New-SummonerShortcut '02 Призыватель без звука' Solo $true
New-SummonerShortcut '03 Призыватель и Преследователь без звука' Branch $true
New-SummonerShortcut '04 Одно свободное место' Limited $false
