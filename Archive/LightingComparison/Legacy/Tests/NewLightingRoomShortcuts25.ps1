param([Parameter(Mandatory)][string]$Executable)

$ErrorActionPreference = 'Stop'
if ($PSVersionTable.PSVersion.Major -lt 7) { throw 'Invoke this script with PowerShell 7 or later.' }
$gamePath = (Resolve-Path -LiteralPath $Executable).Path
$gameRoot = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$output = Join-Path $gameRoot 'Saved/LightingComparison/CompareProfiles'
New-Item -ItemType Directory -Force -Path $output | Out-Null
$launcher = Join-Path $PSScriptRoot 'InvokeLightingComparison.ps1'
$names = [ordered]@{
    Direct = '01 Direct - прямой свет'
    LumenLite = '02 Lumen Lite - отражённый свет'
    LocalFill = '03 Local Fill - локальное заполнение'
}
$windowsShell = New-Object -ComObject WScript.Shell
foreach ($profileName in $names.Keys) {
    $label = "Interactive25$profileName$([guid]::NewGuid().ToString('N').Substring(0, 8))"
    $settingsDir = & $launcher -Executable $gamePath -Profile $profileName -Scenario LightingRoom -Manual -PlanOnly -Label $label
    $launch = Get-Content -Raw -LiteralPath (Join-Path $settingsDir 'Launch.json') | ConvertFrom-Json
    $shortcutPath = Join-Path $output ($names[$profileName] + '.lnk')
    $shortcut = $windowsShell.CreateShortcut($shortcutPath)
    $shortcut.TargetPath = $gamePath
    $shortcut.WorkingDirectory = Split-Path -Parent $gamePath
    $shortcut.Arguments = ($launch.Arguments | ForEach-Object { if ($_ -match '\s') { '"' + $_ + '"' } else { $_ } }) -join ' '
    $shortcut.Description = 'GirlSavior · пункт 25 · ' + $profileName
    $shortcut.IconLocation = "$gamePath,0"
    $shortcut.Save()
    $readback = $windowsShell.CreateShortcut($shortcutPath)
    if ($readback.TargetPath -ne $gamePath -or $readback.Arguments -ne $shortcut.Arguments) {
        throw "Could not verify shortcut $shortcutPath"
    }
    Write-Output $shortcutPath
}
