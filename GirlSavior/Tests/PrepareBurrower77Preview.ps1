[CmdletBinding()]
param([string]$BuildRoot = "$PSScriptRoot/../Saved/Step77/Playtest")
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $BuildRoot).Path
$binary = (Resolve-Path -LiteralPath "$root/Win64Development/Archive/GirlSavior/Binaries/Win64/GirlSavior.exe").Path
$manual = (New-Item -ItemType Directory -Force -Path "$root/Preview").FullName
$shell = New-Object -ComObject WScript.Shell
function New-BurrowerShortcut([string]$Name, [string]$Map, [bool]$Mute) {
    $file = Join-Path $manual "$Name.lnk"
    $shortcut = $shell.CreateShortcut($file)
    $shortcut.TargetPath = $binary
    $shortcut.WorkingDirectory = Split-Path -Parent $binary
    $shortcut.Description = $Name
    $sound = if ($Mute) { ' -NoSound' } else { '' }
    $walk = if ($Mute) { ",GirlSavior.BurrowerWalkStart" } else { "" }
    $profile = "Burrower77$Map" + $(if ($Mute) { "Mute" } else { "Sound" })
    $user = (New-Item -ItemType Directory -Force -Path "$root/Profiles/$profile").FullName
    $namespace = [guid]::NewGuid().ToString('N')
    $options = "/Game/Maps/TestMaps/Burrower$Map -windowed -ResX=1280 -ResY=720 -nosplash -d3d11 -culture=ru -GirlSaviorWeaponCombatTest -GirlSaviorWeaponTestProfile=$namespace `"-UserDir=$user/`" `"-ExecCmds=t.MaxFPS 120$walk`"$sound"
    $shortcut.Arguments = $options
    $shortcut.Save()
    $saved = $shell.CreateShortcut($file)
    if ($saved.TargetPath -ne $binary -or $saved.Arguments -ne $options) { throw "Shortcut did not round-trip: $file" }
    Get-Item -LiteralPath $file
}
New-BurrowerShortcut '01 Подкопник' Solo $false
New-BurrowerShortcut '02 Подкопник без звука, рывок на перезарядке' Solo $true
New-BurrowerShortcut '03 Подкопник и Преследователь' Branch $false
New-BurrowerShortcut '04 Подкопник и Преследователь без звука, рывок на перезарядке' Branch $true
