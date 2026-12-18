# Add intermediate campaigns only after a cold launch verified the next objective or its preparation panel.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PlayRoot,
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$CheckLabel,
    [Parameter(Mandatory)][ValidateSet('Guardroom','Ida','Saira')][string]$Case
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$play = (Resolve-Path -LiteralPath $PlayRoot).Path
$shell = New-Object -ComObject WScript.Shell
$first = Get-ChildItem -LiteralPath $play -Filter '01*.lnk' -File | Select-Object -First 1
$binary = $shell.CreateShortcut($first.FullName).TargetPath
$proof = "$root/Saved/Step62Evidence/$CheckLabel"
$run = Get-Content -LiteralPath "$proof/Launch.json" -Raw | ConvertFrom-Json
if ($run.ModuleHash -ne (Get-FileHash -LiteralPath $binary).Hash -or
    $run.Arguments -notcontains "-Passage60Case=$Case" -or $run.Arguments -notcontains '-Passage60Source' -or
    !(Select-String -Quiet -LiteralPath "$proof/Walk.log" -Pattern 'PASSAGE60 RESULT PASS (preparation returned to original threshold|terminal success and verified Camp report)')) {
    throw 'Missing verified objective on this executable'
}
$source = Split-Path -Leaf (Split-Path -Parent $run.Source)
if ($source -notmatch '^[a-zA-Z0-9_-]+$') { throw 'Unexpected source label' }
$arg = @($run.Arguments | Where-Object { $_ -match '^-GirlSaviorWeaponTestProfile=[a-f0-9]{32}$' })
if ($arg.Count -ne 1) { throw 'Missing isolated test profile' }
$profile = $arg[0].Split('=')[1]
$expected = Get-Content -LiteralPath "$proof/BanksBefore.json" -Raw | ConvertFrom-Json
$banks = @(Get-ChildItem -LiteralPath "$root/Saved/Seamless62/$source/Saved/SaveGames" -Filter "E1_CampaignTest_${profile}_?.sav" -File)
if (!$banks.Count -or (($banks | ForEach-Object { (Get-FileHash -LiteralPath $_.FullName).Hash } | Sort-Object) -join ',') -ne
    (($expected.SHA256 | Sort-Object) -join ',')) {throw 'Pre-launch banks changed'}
$user = Join-Path $play "Profiles/$Case"
$name = @{Guardroom='04 — После дробовика — Поиск винтовки'; Ida='05 — После Лиоры — Спасение Иды'; Saira='06 — После Иды — Спасение Сайры'}[$Case]
$path = Join-Path $play "$name.lnk"
if ((Test-Path -LiteralPath $user) -or (Test-Path -LiteralPath $path)) { throw 'Manual profile already exists' }
New-Item -ItemType Directory -Path "$user/Saved/SaveGames" -Force | Out-Null
foreach ($bank in $banks) { Copy-Item -LiteralPath $bank.FullName -Destination "$user/Saved/SaveGames" }
$link = $shell.CreateShortcut($path)
$link.TargetPath = $binary
$link.WorkingDirectory = Split-Path -Parent $binary
$link.Arguments = '-windowed -ResX=1600 -ResY=900 -nosplash -d3d11 -culture=ru "-ExecCmds=t.MaxFPS 120" ' +
    ('"-UserDir={0}/" {1}' -f $user, $arg[0])
$link.Save()
$stored = $shell.CreateShortcut($path)
if ($stored.TargetPath -ne $binary -or $stored.Arguments -ne $link.Arguments) { throw "Invalid link $path" }
Write-Output $path
