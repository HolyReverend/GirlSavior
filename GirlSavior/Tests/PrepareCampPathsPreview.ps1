[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackagedExe,
    [Parameter(Mandatory)][string]$PlayRoot,
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$EvidenceLabel,
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$GatheringEvidenceLabel,
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$ConstructionEvidenceLabel
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$play = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($PlayRoot)
$binary = (Resolve-Path -LiteralPath $PackagedExe).Path
$hash = (Get-FileHash -LiteralPath $binary).Hash
$payload = Join-Path (Split-Path (Split-Path (Split-Path $binary -Parent) -Parent) -Parent) 'Content/Paks/GirlSavior-Windows.ucas'
$payloadHash = (Get-FileHash -LiteralPath $payload).Hash
if (Test-Path -LiteralPath $play) { throw "Choose a new shortcut folder. It already exists at $play" }

function Get-TestedPreviewBanks {
    param([string]$Label)
    $evidence = "$root/Saved/CampPathsEvidence/$Label"
    $launch = Get-Content -Raw -LiteralPath "$evidence/Developed/Launch.json" | ConvertFrom-Json
    if ($launch.Profile -notmatch '^[a-f0-9]{32}$' -or $launch.ModuleHash -cne $hash -or
        $launch.PayloadHash -cne $payloadHash -or
        !(Select-String -Quiet -LiteralPath "$evidence/Developed/Walk.log" -SimpleMatch 'CAMP70 RESULT PASS')) {
        throw "The developed profile has not passed against this build. See $evidence"
    }

    $banks = @(Get-ChildItem -LiteralPath "$evidence/Export/User/Saved/SaveGames" -File -Filter "E1_CampaignTest_$($launch.Profile)_?.sav")
    $actual = @($banks | ForEach-Object { (Get-FileHash -LiteralPath $_.FullName).Hash } | Sort-Object)
    if (!$banks.Count -or ($actual -join ',') -cne (($launch.FixtureHash | Sort-Object) -join ',')) {
        throw "Saved banks have changed since the cold launch was tested. See $evidence"
    }
    return @{ Profile = $launch.Profile; Banks = $banks }
}

$cases = @(
    @{ Key = 'Fresh'; File = '01 — Новый Лагерь — Новая игра'; Profile = [guid]::NewGuid().ToString('N'); Banks = @() }
    (Get-TestedPreviewBanks -Label $EvidenceLabel)
)
$cases[1].Key = 'Developed'
$cases[1].File = '02 — Развитый Лагерь — Продолжить'
if ($GatheringEvidenceLabel) {
    $case = Get-TestedPreviewBanks -Label $GatheringEvidenceLabel
    $case.Key = 'Gathering'
    $case.File = '03 — Сбор ресурсов — Продолжить'
    $cases += $case
}

if ($ConstructionEvidenceLabel) {
    $case = Get-TestedPreviewBanks -Label $ConstructionEvidenceLabel
    if (!(Select-String -Quiet -LiteralPath "$root/Saved/CampPathsEvidence/$ConstructionEvidenceLabel/Developed/Walk.log" -SimpleMatch 'CAMP74 purchased')) {
        throw 'Construction shortcut requires a tested supplies profile.'
    }
    $case.Key = 'Construction'
    $case.File = '02 — Материалы для построек — Продолжить'
    $cases[1].File = '03 — Развитый Лагерь — Продолжить'
    if ($GatheringEvidenceLabel) { $cases[2].File = '04 — Сбор ресурсов — Продолжить' }
    $cases += $case
}

$shell = New-Object -ComObject WScript.Shell
foreach ($case in $cases) {
    $user = Join-Path $play "Profiles/$($case.Key)"
    $saves = Join-Path $user 'Saved/SaveGames'
    New-Item -ItemType Directory -Path $saves -Force | Out-Null
    foreach ($bank in $case.Banks) { Copy-Item -LiteralPath $bank.FullName -Destination $saves }

    $path = Join-Path $play "$($case.File).lnk"
    $link = $shell.CreateShortcut($path)
    $link.TargetPath = $binary
    $link.WorkingDirectory = Split-Path -Parent $binary
    $link.Arguments = '-windowed -ResX=1600 -ResY=900 -nosplash -d3d11 -culture=ru "-ExecCmds=t.MaxFPS 120" ' +
        ('"-UserDir={0}/" -GirlSaviorWeaponTestProfile={1}' -f $user, $case.Profile)
    $link.Save()
    $stored = $shell.CreateShortcut($path)
    if ($stored.TargetPath -ne $binary -or $stored.Arguments -ne $link.Arguments) { throw "Invalid link $path" }
    Write-Output $path
}
