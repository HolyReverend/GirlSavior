[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Prefix,
    [string]$PackagedExe,
    [ValidateSet('Both','Minimum','Maximum')][string]$Sizes = 'Both',
    [switch]$NullRHI
)
$ErrorActionPreference = 'Stop'
$root = Join-Path (Split-Path -Parent $PSScriptRoot) 'Saved/Step62Evidence'
$summary = Join-Path $root "$Prefix-Roster.json"
if (Test-Path -LiteralPath $summary) { throw 'Choose a new prefix.' }
$results = [Collections.Generic.List[object]]::new()
foreach ($size in 'Minimum', 'Maximum') {
    if ($Sizes -ne 'Both' -and $size -ne $Sizes) { continue }
    foreach ($case in 'Gathering', 'Liora', 'Taught', 'Hunt', 'Recon', 'Borderland', 'Vault', 'Guardroom', 'VaultReplay', 'GuardroomReplay') {
        $label = "$Prefix-$size-$case"
        $mission = if ($case -eq 'Taught') { 'Liora' } else { $case }
        $options = @{ Label=$label; Case=$mission; FixedStep=$true; Step62=$true; Muted=$true; NullRHI=[bool]$NullRHI }
        if ($PackagedExe) { $options.PackagedExe = $PackagedExe; $options.FromMenu = $true }
        if ($case -eq 'Taught') { $options.Taught = $true }
        if ($size -eq 'Maximum') {
            if ($case -eq 'Taught') { $options.LongRescue = $true }
            else { $options.Maximum = $true }
        }
        if ($case -in 'Gathering','Recon','Borderland') { $options.TakeOne = $true }
        $result = [ordered]@{ Label=$label; Status='Failed'; Error=$null }
        try {
            & "$PSScriptRoot/RunPassage61.ps1" @options *> "$root/$label.txt"
            $entry = @(Select-String -LiteralPath "$root/$label/Walk.log" -SimpleMatch 'PASSAGE62 topology')
            if ($entry.Count -ne 1) { throw 'Missing unique frozen route evidence.' }
            $result.Topology = $entry[0].Line
            $result.Status = 'Pass'
        } catch { $result.Error = $_.Exception.Message }
        $results.Add($result)
        ConvertTo-Json -InputObject $results -Depth 4 | Set-Content -LiteralPath $summary
        Write-Host "$label $($result.Status)"
    }
}
if ($results.Status -contains 'Failed') { throw "Failures recorded in $summary" }
