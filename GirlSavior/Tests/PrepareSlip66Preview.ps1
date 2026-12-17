# Prepare isolated, replayable manual starts from verified pre-finish profiles.
[CmdletBinding()]
param(
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Package = 'PackageH',
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Straight = 'ReadyD',
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Corner = 'DashD',
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Pursuit = 'MixedD'
)
$ErrorActionPreference = 'Stop'
$saved = Join-Path (Split-Path -Parent $PSScriptRoot) 'Saved'
$manual = Join-Path $saved 'Slip66/Preview'
$binary = "..\$Package\Win64Development\Archive\GirlSavior\Binaries\Win64\GirlSavior.exe"
$tiers = @(
    @{Name='1 - Straight'; Case='Borderland'; Run=$Straight; Variant='I.Trial'},
    @{Name='2 - Corner'; Case='Hunt'; Run=$Corner; Variant='II.Trial'},
    @{Name='3 - Pursuit'; Case='Liora'; Run=$Pursuit; Variant='III'}
)
New-Item -ItemType Directory -Force -Path $manual | Out-Null
if (!(Test-Path -LiteralPath (Join-Path $manual $binary))) { throw 'Missing packaged executable.' }
foreach ($tier in $tiers) {
    $source = Join-Path $saved "Seamless66/$($tier.Run)/Saved/SaveGames"
    $log = Join-Path $saved "Step66Evidence/$($tier.Run)/Walk.log"
    if (!(Select-String -Quiet -LiteralPath $log -SimpleMatch 'PASSAGE60 RESULT PASS') -or
        !(Select-String -Quiet -LiteralPath $log -SimpleMatch "variant=Runtime.SlipperyFloor.$($tier.Variant) ") -or
        (Select-String -Quiet -LiteralPath $log -SimpleMatch 'trial=3')) { throw "Invalid source run $($tier.Run)" }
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
start "" "%~dp0$binary" -windowed -ResX=1280 -ResY=720 -nosplash -d3d11 -culture=ru "-ExecCmds=t.MaxFPS 120" "-UserDir=%run%/" -GirlSaviorWeaponTestProfile=$id -Passage60Walk -Passage60Case=$($tier.Case) -Passage60Source -Passage62Menu -Passage66Slip -Slip66State=Preview -Slip66Manual
"@
    Set-Content -LiteralPath (Join-Path $manual "$($tier.Name).cmd") -Value $launch -Encoding ascii
}
