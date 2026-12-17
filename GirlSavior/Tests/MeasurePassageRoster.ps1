[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackagedExe,
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Prefix,
    [ValidateRange(1,25)][int]$First = 1,
    [ValidateRange(1,25)][int]$Last = 25,
    [switch]$SkipControls
)
$ErrorActionPreference = 'Stop'
if ($First -gt $Last) { throw 'First must precede Last.' }
$binary = (Resolve-Path -LiteralPath $PackagedExe).Path
$hash = (Get-FileHash -LiteralPath $binary).Hash
$root = Join-Path (Split-Path -Parent $PSScriptRoot) 'Saved/Step61Evidence'
$cases = 'Gathering', 'Liora', 'Recon', 'Vault', 'Guardroom', 'Hunt', 'Borderland', 'VaultReplay', 'GuardroomReplay'
$failures = [Collections.Generic.List[string]]::new()
function Invoke-PassageSample([string]$Name, [string]$Mission, [hashtable]$Options) {
    $label = "$Prefix$Name"
    if ((Get-FileHash -LiteralPath $binary).Hash -ne $hash) { throw 'The packaged module changed.' }
    if (Test-Path -LiteralPath "$root/$label") { throw "Use a fresh label for $label." }
    Write-Host "Starting $label $Mission"
    try {
        & "$PSScriptRoot/RunPassage61.ps1" -PackagedExe $binary -Label $label -Case $Mission -Measure @Options *> "$root/$label.txt"
        Write-Host "PASS $label"
        return $true
    } catch {
        Write-Warning "$label $_"
        $failures.Add($label)
        return $false
    }
}
if (!$SkipControls) {
    foreach ($fast in $false, $true) {
        $mode = if ($fast) { 'Dash' } else { 'Walk' }
        if (!(Invoke-PassageSample $mode Gathering @{ Control=$true; Fast=$fast })) {
            throw "Control failed in $mode"
        }
    }
}
# Independent processes, paired by the exact bank snapshot. Do not mix in faults or captures.
foreach ($index in $First..$Last) {
    $case = $cases[($index - 1) % $cases.Count]
    $key = $index.ToString('00')
    $fast = $index % 2 -eq 0
    $firstOptions = @{ Fast=$fast; Seed=[int][Math]::Floor(($index - 1) / $cases.Count) }
    if ($case -in 'Gathering','Recon','Borderland') { $firstOptions.TakeOne = $true }
    if ($index -eq 2) { $firstOptions.LongRescue = $true; $firstOptions.Seed = 693317394 }
    if ($index -eq 11) { $firstOptions.Partial = $true }
    if (Invoke-PassageSample "N$key" $case $firstOptions) {
        $resume = @{ Fast=(!$fast); SourceLabel="$($Prefix)N$key"; Complete=$true; Final=$true }
        [void](Invoke-PassageSample "R$key" $case $resume)
    }
}
if ($failures.Count) { throw "Failed samples $($failures -join ', ')" }
