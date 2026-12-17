# Prepare isolated, replayable manual starts from verified pre-finish profiles.
[CmdletBinding()]
param(
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Package = 'PackageH',
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Ready = 'ReadyD',
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Plain = 'TimingD'
)
$ErrorActionPreference = 'Stop'
$saved = Join-Path (Split-Path -Parent $PSScriptRoot) 'Saved'
$manual = Join-Path $saved 'Duck67/Preview'
$binary = "..\$Package\Win64Development\Archive\GirlSavior\Binaries\Win64\GirlSavior.exe"
$tiers = @(
    @{Name='DuckPlain'; Label='01 - Обычная печать'; Case='Hunt'; Run=$Plain; Variant='I'; Goal='Timing'},
    @{Name='DuckCurse'; Label='02 - Испытание с сундуком'; Case='Borderland'; Run=$Ready; Variant='I.Trial'; Goal='Ready'}
)
$shell = New-Object -ComObject WScript.Shell
New-Item -ItemType Directory -Force -Path $manual | Out-Null
if (!(Test-Path -LiteralPath (Join-Path $manual $binary))) { throw 'Missing packaged executable.' }
foreach ($tier in $tiers) {
    $source = Join-Path $saved "Seamless67/$($tier.Run)/Saved/SaveGames"
    $log = Join-Path $saved "Step67Evidence/$($tier.Run)/Walk.log"
    if (!(Select-String -Quiet -LiteralPath $log -SimpleMatch 'PASSAGE60 RESULT PASS') -or
        !(Select-String -Quiet -LiteralPath $log -SimpleMatch "variant=Runtime.DuckCurse.$($tier.Variant) ") -or
        !(Select-String -Quiet -LiteralPath $log -SimpleMatch "goal=$($tier.Goal) ")) { throw "Invalid source run $($tier.Run)" }
    $banks = @(Get-ChildItem -LiteralPath $source -Filter 'E1_CampaignTest_*.sav' -File)
    if (!$banks.Count -or $banks[0].Name -notmatch '^E1_CampaignTest_([0-9A-Fa-f]{32})_[AB].sav$') {
        throw 'Missing isolated campaign.'
    }
    $id = $Matches[1]
    $template = Join-Path $manual "Templates/$id"
    New-Item -ItemType Directory -Force -Path $template | Out-Null
    foreach ($bank in $banks) {
        if (!$bank.Name.Contains($id) -or ($bank.Attributes -band [IO.FileAttributes]::ReparsePoint)) {
            throw 'Unexpected bank identity or linked file.'
        }
        Copy-Item -LiteralPath $bank.FullName -Destination $template -Force
    }
    $launch = @"
@echo off
setlocal
set "run=%~dp0Runs\$id-%RANDOM%-%RANDOM%-%RANDOM%"
if exist "%run%" exit /b 1
mkdir "%run%\Saved\SaveGames" || exit /b 1
copy /y "%~dp0Templates\$id\*.sav" "%run%\Saved\SaveGames\" >nul || exit /b 1
start "" "%~dp0$binary" -windowed -ResX=1280 -ResY=720 -nosplash -d3d11 -culture=ru "-ExecCmds=t.MaxFPS 120" "-UserDir=%run%/" -GirlSaviorWeaponTestProfile=$id -Passage60Walk -Passage60Case=$($tier.Case) -Passage60Source -Passage62Menu -Passage67Duck -DuckState=Preview -Duck67Manual
"@
    $target = Join-Path $manual "$($tier.Name).cmd"
    Set-Content -LiteralPath $target -Value $launch -Encoding ascii
    $link = $shell.CreateShortcut((Join-Path $manual "$($tier.Label).lnk"))
    $link.TargetPath = $target
    $link.WorkingDirectory = $manual
    $link.IconLocation = (Resolve-Path (Join-Path $manual $binary)).Path + ',0'
    $link.WindowStyle = 7
    $link.Save()
}
