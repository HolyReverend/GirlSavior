[CmdletBinding()]
param([string]$BuildRoot = "$PSScriptRoot/../Saved/Step75/Final")
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $BuildRoot).Path
$binary = (Resolve-Path -LiteralPath "$root/Win64Development/Archive/GirlSavior/Binaries/Win64/GirlSavior.exe").Path
$manual = (New-Item -ItemType Directory -Force -Path "$root/Preview").FullName
$shell = New-Object -ComObject WScript.Shell
function New-ShieldbearerShortcut([string]$Name, [string]$Map, [bool]$Mute) {
    $file = Join-Path $manual "$Name.lnk"
    $shortcut = $shell.CreateShortcut($file)
    $shortcut.TargetPath = $binary
    $shortcut.WorkingDirectory = Split-Path -Parent $binary
    $shortcut.Description = $Name
    $sound = if ($Mute) { ' -NoSound' } else { '' }
    $profile = "Shield75$Map"
    $user = (New-Item -ItemType Directory -Force -Path "$root/Profiles/$profile").FullName
    $options = "/Game/Maps/TestMaps/Shieldbearer$Map -windowed -ResX=1280 -ResY=720 -nosplash -d3d11 -culture=ru -GirlSaviorWeaponCombatTest -GirlSaviorWeaponTestProfile=$profile `"-UserDir=$user/`" `"-ExecCmds=t.MaxFPS 120`"$sound"
    $shortcut.Arguments = $options
    $shortcut.Save()
    $saved = $shell.CreateShortcut($file)
    if ($saved.TargetPath -ne $binary -or $saved.Arguments -ne $options) { throw "Shortcut did not round-trip: $file" }
    Get-Item -LiteralPath $file
}
New-ShieldbearerShortcut '01 Щитоносец' Solo $false
New-ShieldbearerShortcut '02 Щитоносец без звука' Solo $true
New-ShieldbearerShortcut '03 Щитоносец и Преследователь без звука' Branch $true
New-ShieldbearerShortcut '04 Волны в боковой ветке' Waves $false
