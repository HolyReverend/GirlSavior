[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackagedExe,
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Prefix,
    [ValidateSet('Smoke','Terminal','Deposit','Loss','Menu','Variants')][string]$Group = 'Smoke'
)

$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path -LiteralPath $PackagedExe).Path
$saved = Join-Path (Split-Path -Parent $PSScriptRoot) 'Saved'
$evidence = Join-Path $saved 'Step62Evidence'
$userRoot = Join-Path $saved 'Seamless62'
$batch = Join-Path $evidence "$Prefix-$Group-Batch"
if ((Test-Path -LiteralPath $batch) -or (Test-Path -LiteralPath $userRoot -PathType Leaf)) {
    throw 'Use a fresh prefix and an available profile directory.'
}
New-Item -ItemType Directory -Path $batch | Out-Null
$results = [Collections.Generic.List[object]]::new()

function Invoke-RestartCase {
    param(
        [string]$Name,
        [string]$Mode,
        [string]$Source,
        [string]$Boundary,
        [string]$DepositPhase,
        [switch]$FromDeposit,
        [switch]$LostDeposit
    )
    $label = "$Prefix-$Group-$Name"
    $started = [DateTime]::UtcNow
    $result = [ordered]@{ Label = $label; Status = 'Pass'; Error = $null }
    try {
        $arguments = @{ Label = $label; PackagedExe = $exe; Step62 = $true }
        if ($DepositPhase) {
            if ($DepositPhase -ne 'Start') { $arguments[$DepositPhase] = $true }
            if ($LostDeposit) { $arguments.LostDeposit = $true }
            & "$PSScriptRoot/RunSuspension.ps1" @arguments
            if ($DepositPhase -eq 'Cold') {
                $original = Join-Path $evidence $label
                $old = Get-Content -Raw -LiteralPath "$original/BanksAfter.json" | ConvertFrom-Json
                $new = Get-Content -Raw -LiteralPath "$original/Cold/BanksBefore.json" | ConvertFrom-Json
                if ((ConvertTo-Json -InputObject $old -Depth 4 -Compress) -cne
                    (ConvertTo-Json -InputObject $new -Depth 4 -Compress)) {
                    throw 'Restart did not begin with the exact banks left by the previous process.'
                }
            }
        } else {
            $arguments.Mode = $Mode
            if ($Boundary) { $arguments.StopAt = $Boundary }
            if ($Source) {
                $sourceLabel = "$Prefix-$Group-$Source"
                if ($FromDeposit) { $arguments.Source58Label = $sourceLabel }
                else { $arguments.SourceTerminalLabel = $sourceLabel }
            }
            & "$PSScriptRoot/RunTerminal.ps1" @arguments
            if ($Source) {
                $old = Get-Content -Raw -LiteralPath "$evidence/$sourceLabel/BanksAfter.json" | ConvertFrom-Json
                $new = Get-Content -Raw -LiteralPath "$evidence/$label/BanksBefore.json" | ConvertFrom-Json
                if ((ConvertTo-Json -InputObject $old -Depth 4 -Compress) -cne
                    (ConvertTo-Json -InputObject $new -Depth 4 -Compress)) {
                    throw 'Fork did not begin with the exact banks left by the previous process.'
                }
            }
        }
    } catch {
        $result.Status = 'Failed'
        $result.Error = $_.Exception.Message
        throw
    } finally {
        $result.Seconds = [Math]::Round(([DateTime]::UtcNow - $started).TotalSeconds, 2)
        $results.Add($result)
        ConvertTo-Json -InputObject @($results.ToArray()) -Depth 4 |
            Set-Content -LiteralPath "$batch/Results.json"
    }
}

switch ($Group) {
    'Smoke' {
        Invoke-RestartCase Admitted SeedActive -Boundary Admitted
        Invoke-RestartCase Continue Active Admitted
        Invoke-RestartCase ExitToMenu QuitMenu Continue
        Invoke-RestartCase ContinueAgain Active ExitToMenu
    }
    'Terminal' {
        Invoke-RestartCase Outbound Success -Boundary Outbound
        Invoke-RestartCase OutboundRead Camp Outbound
        Invoke-RestartCase BeforeTerminal Success -Boundary BeforeTerminal
        Invoke-RestartCase BeforeTerminalRead Active BeforeTerminal
        Invoke-RestartCase AfterTerminal Success -Boundary AfterTerminal
        Invoke-RestartCase AfterTerminalRead Report AfterTerminal
        Invoke-RestartCase Inbound Success -Boundary Inbound
        Invoke-RestartCase InboundRead Report Inbound
        Invoke-RestartCase BeforeAck Acknowledge AfterTerminal -Boundary BeforeAck
        Invoke-RestartCase BeforeAckRead Report BeforeAck
        Invoke-RestartCase AfterAck Acknowledge BeforeAck -Boundary AfterAck
        Invoke-RestartCase AfterAckRead Camp AfterAck
        Invoke-RestartCase AfterAckRetry Camp AfterAckRead
    }
    'Deposit' {
        Invoke-RestartCase Before -DepositPhase Before
        Invoke-RestartCase Before -DepositPhase Cold
        Invoke-RestartCase After -DepositPhase After
        Invoke-RestartCase After -DepositPhase Cold
        Invoke-RestartCase Lost -DepositPhase Start -LostDeposit
        Invoke-RestartCase Abort Cancel Lost -FromDeposit
        Invoke-RestartCase Abandon Abandon Lost -FromDeposit
        Invoke-RestartCase Early Success Lost -FromDeposit
        Invoke-RestartCase EarlyReport Report Early
    }
    'Loss' {
        Invoke-RestartCase WriteRefusal Write
        Invoke-RestartCase RefusalReport Report WriteRefusal
        Invoke-RestartCase LostReadback Lost
        Invoke-RestartCase LostReport Report LostReadback
        Invoke-RestartCase LostAgain Report LostReport
        Invoke-RestartCase Death Death
        Invoke-RestartCase DeathReport Report Death
        Invoke-RestartCase Race Race
        Invoke-RestartCase RaceReport Report Race
        Invoke-RestartCase Final Final
        Invoke-RestartCase FinalReport Report Final
    }
    'Menu' {
        Invoke-RestartCase NewStory SeedStory
        Invoke-RestartCase ContinueStory Story NewStory
        Invoke-RestartCase CancelReplacement CancelNew ContinueStory
        Invoke-RestartCase AfterCancel Story CancelReplacement
        Invoke-RestartCase Replace Replace CancelReplacement
        Invoke-RestartCase AfterReplace Camp Replace
    }
    'Variants' {
        Invoke-RestartCase Spur SeedSpur
        Invoke-RestartCase SpurRead Active Spur
        Invoke-RestartCase Upgrade SeedOffer
        Invoke-RestartCase UpgradeRead Offer Upgrade
    }
}
