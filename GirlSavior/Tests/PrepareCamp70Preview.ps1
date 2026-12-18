# Keep both manual saves isolated, including across relaunches. Never overwrite an existing playthrough.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackagedExe,
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$EvidenceLabel
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$play = "$root/Saved/Camp70/Play"
$evidence = "$root/Saved/Step70Evidence/$EvidenceLabel"
$binary = (Resolve-Path -LiteralPath $PackagedExe).Path
$hash = (Get-FileHash -LiteralPath $binary).Hash
$developed = Get-Content -Raw -LiteralPath "$evidence/Developed/Launch.json" | ConvertFrom-Json
$banks = @(Get-ChildItem -LiteralPath "$evidence/Export/User/Saved/SaveGames" -File -Filter "E1_CampaignTest_$($developed.Profile)_?.sav")
$hashes = @($banks | ForEach-Object { (Get-FileHash -LiteralPath $_.FullName).Hash } | Sort-Object)
if ($hash -ne $developed.ModuleHash -or $developed.Profile -notmatch '^[a-f0-9]{32}$' -or
    !$banks.Count -or ($hashes -join ',') -ne (($developed.FixtureHash | Sort-Object) -join ',') -or
    !(Select-String -Quiet -LiteralPath "$evidence/Developed/Walk.log" -SimpleMatch 'CAMP70 RESULT PASS')) {
    throw 'Verify the developed campaign in the same build before preparing shortcuts.'
}
if (Test-Path -LiteralPath $play) { throw "Manual profiles already exist at $play" }
$shell = New-Object -ComObject WScript.Shell
foreach ($case in 'Fresh','Developed') {
    $user = [IO.Path]::GetFullPath("$play/Profiles/$case")
    New-Item -ItemType Directory -Path "$user/Saved/SaveGames" -Force | Out-Null
    if ($case -eq 'Developed') {
        $profile = $developed.Profile
        $name = '02 — Развитый лагерь — Продолжить'
        foreach ($bank in $banks) { Copy-Item -LiteralPath $bank.FullName -Destination "$user/Saved/SaveGames" }
    } else {
        $profile = [guid]::NewGuid().ToString('N')
        $name = '01 — Стартовый лагерь — Новая игра'
    }
    $path = "$play/$name.lnk"
    $link = $shell.CreateShortcut($path)
    $link.TargetPath = $binary
    $link.WorkingDirectory = Split-Path -Parent $binary
    $link.Arguments = '-windowed -ResX=1600 -ResY=900 -nosplash -d3d11 -culture=ru "-ExecCmds=t.MaxFPS 120" ' +
        ('"-UserDir={0}/" -GirlSaviorWeaponTestProfile={1}' -f $user, $profile)
    $link.Save()
    $saved = $shell.CreateShortcut($path)
    if ($saved.TargetPath -ne $binary -or $saved.Arguments -ne $link.Arguments) { throw "Invalid link $path" }
    Write-Output $path
}
