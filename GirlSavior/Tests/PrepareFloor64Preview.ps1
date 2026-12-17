# Recreate manual launchers from the three pre-claim admission banks.
$ErrorActionPreference = 'Stop'
$root = Join-Path (Split-Path -Parent $PSScriptRoot) 'Saved'
$manual = Join-Path $root 'Floor64/Preview'
$game = 'HiddenPit1\Win64Development\Archive\GirlSavior\Binaries\Win64\GirlSavior.exe'
$templates = Join-Path $manual 'Templates'
New-Item -ItemType Directory -Force $templates | Out-Null
$tiers = @(
    @{Name='1 - Straight'; Case='Gathering'; Run='WinTrialE'},
    @{Name='2 - Corner'; Case='Vault'; Run='WinTurnG'},
    @{Name='3 - Pursuit'; Case='Liora'; Run='WinMixedG'}
)
$number = 0
foreach ($tier in $tiers) {
    ++$number
    $source = Join-Path $root "Seamless64/$($tier.Run)/Saved/SaveGames"
    $bank = @(Get-ChildItem -LiteralPath $source -Filter 'E1_CampaignTest_*_A.sav')
    if ($bank.Count -ne 1 -or $bank[0].Name -notmatch '^E1_CampaignTest_([0-9A-Fa-f]{32})_A.sav$') {
        throw "Missing floor fixture for $number"
    }
    $profile = $Matches[1]
    Copy-Item -LiteralPath $bank[0].FullName -Destination $templates -Force
    $launch = @"
@echo off
setlocal
set "run=%~dp0Runs\$number-%RANDOM%-%RANDOM%-%RANDOM%"
if exist "%run%" exit /b 1
mkdir "%run%\Saved\SaveGames" || exit /b 1
copy /y "%~dp0Templates\$($bank[0].Name)" "%run%\Saved\SaveGames\" >nul || exit /b 1
start "" "%~dp0$game" -windowed -ResX=1280 -ResY=720 -nosplash -d3d11 -culture=ru "-ExecCmds=t.MaxFPS 120" "-UserDir=%run%/" -GirlSaviorWeaponTestProfile=$profile -Passage60Walk -Passage60Case=$($tier.Case) -Passage60Source -Passage62Menu -Passage64Floor -Floor64Preview=$number
"@
    Set-Content -LiteralPath (Join-Path $manual "$($tier.Name).cmd") -Value ($launch -replace '\r?\n',"`r`n") -Encoding ascii
}
