# Build repeatable, isolated launches only from checked campaign banks.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackagedExe,
    [Parameter(Mandatory)][string]$Manifest
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$manual = "$root/Saved/Step69/Play"
$qa = "$root/Saved/Step69Evidence/QA"
$binary = (Resolve-Path -LiteralPath $PackagedExe).Path
$hash = (Get-FileHash -LiteralPath $binary).Hash
$shell = New-Object -ComObject WScript.Shell
New-Item -ItemType Directory -Force -Path "$manual/Launch" | Out-Null
$relativeExe = [IO.Path]::GetRelativePath("$manual/Launch", $binary)
if ([IO.Path]::IsPathRooted($relativeExe) -or $relativeExe -match '[^\u0020-\u007E]|[%!]') { throw 'Use an ASCII relative executable path.' }
$items = Get-Content -LiteralPath $Manifest -Raw | ConvertFrom-Json
foreach ($item in $items) {
    if ($item.Case -notmatch '^[A-Za-z]+$' -or $item.Source -notmatch '^[A-Za-z0-9_-]+$' -or
        $item.Cold -notmatch '^[A-Za-z0-9_-]+$' -or $item.Name -notmatch '^[0-9]{2} [а-яА-ЯёЁ0-9 ,—+().-]+$') {
        throw 'Invalid preview name or evidence key.'
    }
    $source = "$qa/$($item.Source)/$($item.Case)"
    $cold = "$qa/$($item.Cold)/$($item.Case)"
    $record = Get-Content "$source/Launch.json" -Raw | ConvertFrom-Json
    $proof = Get-Content "$cold/Launch.json" -Raw | ConvertFrom-Json
    $result = Get-Content "$qa/$($item.Cold)/Results.json" -Raw | ConvertFrom-Json |
        Where-Object Case -EQ $item.Case
    $profile = $record.Profile
    if ($profile -notmatch '^[0-9a-f]{32}$' -or $proof.Profile -ne $profile -or $proof.Source -ne $item.Source -or
        $proof.ModuleHash -ne $hash -or $result.Status -ne 'Pass' -or $result.ExitCode -ne 0 -or
        $result.Restored -notmatch 'capFPS=120' -or $result.ProbeResult -notmatch 'PASSAGE60 RESULT PASS Puzzle69 cold Continue') {
        throw "Unverified preview $cold"
    }
    $banks = @(Get-ChildItem "$source/Saved/SaveGames" -Filter "E1_CampaignTest_${profile}_?.sav" -File | Sort-Object Name)
    $bankHashes = @($banks | ForEach-Object { (Get-FileHash -LiteralPath $_.FullName).Hash } | Sort-Object)
    if (!$banks.Count -or @($banks | Where-Object Attributes -Match ReparsePoint).Count -or
        ($bankHashes -join ',') -ne (@($proof.SourceBankHashes | Sort-Object) -join ',')) {
        throw "Campaign banks changed in $source"
    }
    $key = $item.Name.Substring(0, 2) + "-" + $profile
    $template = "$manual/Launch/$key"
    New-Item -ItemType Directory -Force -Path $template | Out-Null
    foreach ($bank in $banks) { Copy-Item -LiteralPath $bank.FullName -Destination $template -Force }
    $previewArgs = if ($item.Floor) { '-Passage64Floor -Floor64Preview=1' } else { '-Passage69Puzzles -Puzzle69Manual' }
    $target = "$manual/Launch/$key.cmd"
    @"
@echo off
setlocal
set "run=%~dp0Runs\$profile-%RANDOM%-%RANDOM%-%RANDOM%"
if exist "%run%" exit /b 1
mkdir "%run%\Saved\SaveGames" || exit /b 1
copy /y "%~dp0$key\E1_CampaignTest_${profile}_?.sav" "%run%\Saved\SaveGames\" >nul || exit /b 1
start "" "%~dp0$relativeExe" -windowed -ResX=1280 -ResY=720 -nosplash -d3d11 -culture=ru "-ExecCmds=t.MaxFPS 120" "-UserDir=%run%/" -GirlSaviorWeaponTestProfile=$profile -Passage60Walk -Passage60Case=$($item.Case) -Passage60Source -Passage62Menu $previewArgs
"@ | Set-Content -LiteralPath $target -Encoding ascii
    $path = "$manual/$($item.Name).lnk"
    $link = $shell.CreateShortcut($path)
    $link.TargetPath = $target
    $link.WorkingDirectory = $manual
    $link.IconLocation = "$binary,0"
    $link.WindowStyle = 7
    $link.Save()
    if ($shell.CreateShortcut($path).TargetPath -ne [IO.Path]::GetFullPath($target)) { throw "Invalid target for $path" }
    Write-Output $path
}
