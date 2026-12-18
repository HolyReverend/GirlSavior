# Create repeatable manual starts from the four verified Ready witnesses.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackagedExe,
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Plain,
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Trial,
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$TierII,
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$TierIII,
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$VerifiedPreviewPrefix,
    [ValidateSet('I','I.Trial','II','III')][string]$OnlyVariant
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
. "$PSScriptRoot/Boulder68Fixtures.ps1"
$runRoot = "$root/Saved/Boulder68"
$manual = "$runRoot/Preview"
$binary = (Resolve-Path -LiteralPath $PackagedExe).Path
$hash = (Get-FileHash -LiteralPath $binary).Hash
$relativeBinary = [IO.Path]::GetRelativePath($manual, $binary)
if ([IO.Path]::IsPathRooted($relativeBinary) -or $relativeBinary -match '[^\u0020-\u007E]|[%!]') {
    throw 'Keep the package on the same drive as the preview. Use an ASCII relative path without percent signs or exclamation marks.'
}
$sources = @{'I'=$Plain; 'I.Trial'=$Trial; 'II'=$TierII; 'III'=$TierIII}
$fixtures = foreach ($variant in $Boulder68Fixtures.Keys) {
    if ($OnlyVariant -and $variant -ne $OnlyVariant) { continue }
    $run = "$runRoot/$($sources[$variant])"
    $record = Get-Content -LiteralPath "$run/Launch.json" -Raw | ConvertFrom-Json
    $log = "$run/Walk.log"
    if ($record.Variant -ne $variant -or $record.State -ne 'Ready' -or
        $record.Source -or $record.Profile -notmatch '^[a-f0-9]{32}$' -or $record.Case -notmatch '^[a-zA-Z0-9_]+$' -or
        !(Select-String -Quiet -LiteralPath $log -SimpleMatch 'PASSAGE60 RESULT PASS') -or
        !(Select-String -Quiet -LiteralPath $log -Pattern "Boulder68 .*variant=Runtime\.RollingBoulder\.$([regex]::Escape($variant))\s") -or
        !(Select-String -Quiet -LiteralPath $log -Pattern 'Boulder68 .*capFPS=120(?:\s|$)')) {
        throw "Invalid source fixture at $run"
    }
    $profile = $record.Profile
    $banks = @(Get-ChildItem -LiteralPath "$run/Saved/SaveGames" -Filter "E1_CampaignTest_${profile}_?.sav" -File |
        Sort-Object Name)
    if (!$banks.Count -or @($banks | Where-Object Attributes -Match 'ReparsePoint').Count) {
        throw "Missing or linked campaign banks at $run"
    }
    if ($record.ModuleHash -ne $hash -and !$VerifiedPreviewPrefix) {
        throw "Verify the earlier banks with the given package before preparing $variant."
    }
    if ($VerifiedPreviewPrefix) {
        $verified = "$runRoot/$VerifiedPreviewPrefix-$($variant.Replace('.', '-'))"
        $proof = Get-Content -LiteralPath "$verified/Launch.json" -Raw | ConvertFrom-Json
        $sourceBankHashes = @($banks | ForEach-Object { (Get-FileHash -LiteralPath $_.FullName).Hash })
        if ($proof.ModuleHash -ne $hash -or $proof.State -ne 'Preview' -or $proof.Variant -ne $variant -or
            $proof.Profile -ne $profile -or $proof.Source -ne $sources[$variant] -or
            ($sourceBankHashes -join ',') -ne ($proof.SourceBankHashes -join ',') -or
            !(Select-String -Quiet -LiteralPath "$verified/Walk.log" -SimpleMatch 'PASSAGE60 RESULT PASS') -or
            !(Select-String -Quiet -LiteralPath "$verified/Walk.log" -Pattern 'Boulder68 .*goal=Preview capFPS=120(?:\s|$)')) {
            throw "Cold verification does not match the candidate banks at $verified"
        }
    }
    [pscustomobject]@{ Detail=$Boulder68Fixtures[$variant]; Record=$record; Banks=$banks }
}
$shell = New-Object -ComObject WScript.Shell
New-Item -ItemType Directory -Force -Path $manual | Out-Null
foreach ($fixture in $fixtures) {
    $detail = $fixture.Detail
    $record = $fixture.Record
    $profile = $record.Profile
    $template = "$manual/Templates/$profile"
    New-Item -ItemType Directory -Force -Path $template | Out-Null
    foreach ($bank in $fixture.Banks) { Copy-Item -LiteralPath $bank.FullName -Destination $template -Force }
    $target = "$manual/$($detail.Name).cmd"
    @"
@echo off
setlocal
set "run=%~dp0Runs\$profile-%RANDOM%-%RANDOM%-%RANDOM%"
if exist "%run%" exit /b 1
mkdir "%run%\Saved\SaveGames" || exit /b 1
copy /y "%~dp0Templates\$profile\E1_CampaignTest_${profile}_?.sav" "%run%\Saved\SaveGames\" >nul || exit /b 1
start "" "%~dp0$relativeBinary" -windowed -ResX=1280 -ResY=720 -nosplash -d3d11 -culture=ru "-ExecCmds=t.MaxFPS 120" "-UserDir=%run%/" -GirlSaviorWeaponTestProfile=$profile -Passage60Walk -Passage60Case=$($record.Case) -Passage60Source -Passage62Check -Passage62Menu -Passage68Boulder -BoulderState=Preview -Boulder68Manual
"@ | Set-Content -LiteralPath $target -Encoding ascii
    $shortcut = "$manual/$($detail.Label).lnk"
    $link = $shell.CreateShortcut($shortcut)
    $link.TargetPath = $target
    $link.WorkingDirectory = $manual
    $link.IconLocation = "$binary,0"
    $link.WindowStyle = 7
    $link.Save()
    if ($shell.CreateShortcut($shortcut).TargetPath -ne [IO.Path]::GetFullPath($target)) {
        throw "Shortcut target could not be verified at $shortcut"
    }
    Write-Output $shortcut
}
