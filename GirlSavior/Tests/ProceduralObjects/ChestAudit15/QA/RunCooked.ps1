[CmdletBinding()]
param(
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9-]+$')][string]$Label,
    [Parameter(Mandatory)][string]$GameExe,
    [Parameter(Mandatory)][ValidatePattern('^[A-Fa-f0-9]{64}$')][string]$ExpectedExeHash,
    [ValidateSet('Compact','Phased')][string]$Mode = 'Compact',
    [int]$CompactSeed = 5,
    [int]$TimeoutSeconds = 120,
    [switch]$D3D11,
    [switch]$AllowConcurrentOffscreen,
    [switch]$VerifyOnly
)
$ErrorActionPreference = 'Stop'
$game = (Resolve-Path -LiteralPath "$PSScriptRoot/../../..").Path
$exe = (Resolve-Path -LiteralPath $GameExe).Path
if ((Get-FileHash -LiteralPath $exe).Hash -cne $ExpectedExeHash.ToUpperInvariant()) { throw "Assigned Win64 executable does not match $exe" }
$Win64Dir = Split-Path -Parent $exe
$binaries = Split-Path -Parent $Win64Dir
$packagedProject = Split-Path -Parent $binaries
if ((Split-Path -Leaf $Win64Dir) -ne 'Win64' -or (Split-Path -Leaf $binaries) -ne 'Binaries' -or
    (Split-Path -Leaf $packagedProject) -ne 'GirlSavior') {
    throw "Supply the inner GirlSavior/Binaries/Win64 executable: $exe"
}
if ($VerifyOnly) { return }
if (!$AllowConcurrentOffscreen -and (Get-Process -Name 'GirlSavior','GirlSavior-Win64-Development' -ErrorAction SilentlyContinue)) {
    throw 'A GirlSavior game process is already running.'
}
$root = Join-Path $PSScriptRoot $Label
if (Test-Path -LiteralPath $root) { throw "Evidence directory already exists: $root" }
$userDir = Join-Path $root 'User'
$saveDir = Join-Path $userDir 'Saved/SaveGames'
New-Item -ItemType Directory -Path $saveDir | Out-Null
$profile = [Guid]::NewGuid().ToString('N')
$handoff = Join-Path $userDir 'GatheringWitness.txt'
$primaryChest = @('Early', 'Shared', 'Final')
$pattern = 'Chest46 id=ResourceGathering\.Cache\.(?<part>\w+) style=(?<style>\d+) seed=(?<seed>\d+) mesh=(?<mesh>[0-9a-fA-F]+) finish=(?<finish>\S+) opened=(?<opened>[01]) hinge=(?<hinge>P=(?<pitch>[-.\d]+) Y=(?<yaw>[-.\d]+) R=(?<roll>[-.\d]+)) moving=(?<moving>[01]) hidden=(?<hidden>[01]) body=(?<body>\S+) lid=(?<lid>\S+)'

function Test-LidPose($Sample) {
    $radians = [Math]::PI / 180
    $pitch = [double]$Sample.pitch * $radians
    $yaw = [double]$Sample.yaw * $radians
    $roll = [double]$Sample.roll * $radians
    $sp = [Math]::Sin($pitch)
    $cp = [Math]::Cos($pitch)
    $sy = [Math]::Sin($yaw)
    $cy = [Math]::Cos($yaw)
    $sr = [Math]::Sin($roll)
    $cr = [Math]::Cos($roll)
    $target = [int]$Sample.opened * 105 * $radians
    $forward = @($cp * $cy; $cp * $sy; $sp)
    $up = @(-$cr * $sp * $cy - $sr * $sy; $cy * $sr - $cr * $sp * $sy; $cr * $cp)
    $targetForward = @([Math]::Cos($target); 0; [Math]::Sin($target))
    $targetUp = @(-[Math]::Sin($target); 0; [Math]::Cos($target))
    for ($i = 0; $i -lt 3; $i++) {
        if ([Math]::Abs($forward[$i] - $targetForward[$i]) -ge .002 -or [Math]::Abs($up[$i] - $targetUp[$i]) -ge .002) { return $false }
    }
    return $true
}

$replayFields = 'part','style','seed','mesh','finish','body','lid','hidden'
$phases = if ($Mode -eq 'Compact') { @('Play','ColdTable') } else { @('Seed','Complete','Extract','Report') }
$all = [ordered]@{}
foreach ($phase in $phases) {
    $out = Join-Path $root $phase
    $log = Join-Path $out 'Game.log'
    $temp = Join-Path $out 'Temp'
    $banks = Join-Path $out 'Banks'
    $captures = Join-Path $out 'Captures'
    New-Item -ItemType Directory -Path $temp,$banks,$captures | Out-Null
    $before = @(Get-ChildItem -LiteralPath $saveDir -Filter 'CampaignTest_*.sav' -File | Get-FileHash)
    $arguments = @('/Game/Maps/TestMaps/CampPrototype','-unattended','-NoSplash','-NoSound','-NoCrashDialog',
        '-ForceLogFlush','-windowed','-RenderOffscreen','-ResX=1280','-ResY=720','-ForceRes','-culture=ru','-ExecCmds=t.MaxFPS 60',
        '-GirlSaviorChestWitness', "-GirlSaviorWeaponTestProfile=$profile", "-UserDir=$userDir", "-abslog=$log")
    if ($D3D11) { $arguments += '-d3d11' }
    if ($phase -eq 'Play') {
        $arguments += '-GirlSaviorGeneratedTableProbe=Generated','-GirlSaviorGeneratedTableProbeMission=ResourceGathering.Weapon',
            '-GirlSaviorGeneratedTableProbeMap=/Game/Maps/TestMaps/ResourceGatheringGenerated','-GirlSaviorProbeSmallReturns',
            "-GirlSaviorCompactSeed=$CompactSeed",'-GirlSaviorRouteLengthTestLevel=10','-GirlSaviorWitnessSideChallenges','-GirlSaviorWitnessGathering'
    } elseif ($phase -eq 'ColdTable') {
        $arguments += '-GirlSaviorGeneratedTableProbe=ResumeTable','-GirlSaviorGeneratedTableProbeMission=ResourceGathering.Weapon'
    } else {
        $arguments += '-GirlSaviorGatheringGenerated',"-GirlSaviorResourceGatheringPackageProbe=$phase","-GirlSaviorGatheringWitness=$handoff"
    }
    [ordered]@{ revision = (& git -C $game rev-parse HEAD); executable = $exe; sha256 = $ExpectedExeHash.ToUpperInvariant()
        arguments = $arguments; phase = $phase; profile = $profile; priorBanks = $before } |
        ConvertTo-Json -Depth 4 | Set-Content -LiteralPath "$out/Launch.json"
    $start = [Diagnostics.ProcessStartInfo]::new($exe)
    $start.WorkingDirectory = Split-Path -Parent $exe
    $start.WindowStyle = [Diagnostics.ProcessWindowStyle]::Hidden
$start.UseShellExecute = $false
    $start.CreateNoWindow = $true
    $start.RedirectStandardOutput = $true
    $start.RedirectStandardError = $true
    $start.Environment['TMP'] = $temp
    $start.Environment['TEMP'] = $temp
    foreach ($arg in $arguments) { $start.ArgumentList.Add($arg) }
    $startedAt = [DateTime]::UtcNow
    $process = [Diagnostics.Process]::Start($start)
    $stdout = $process.StandardOutput.ReadToEndAsync()
    $stderr = $process.StandardError.ReadToEndAsync()
    $process.Id | Set-Content -LiteralPath "$out/ProcessId.txt"
    try {
        if (!$process.WaitForExit($TimeoutSeconds * 1000)) {
            $process.Kill($true)
            $process.WaitForExit()
            $code = 124
        } else { $code = $process.ExitCode }
        $stdout.GetAwaiter().GetResult() | Set-Content -LiteralPath "$out/Stdout.txt"
        $stderr.GetAwaiter().GetResult() | Set-Content -LiteralPath "$out/Stderr.txt"
    } finally { $process.Dispose() }
    $code | Set-Content -LiteralPath "$out/ExitCode.txt"
    $bankFiles = @(Get-ChildItem -LiteralPath $saveDir -Filter 'CampaignTest_*.sav' -File)
    $bankFiles | Copy-Item -Destination $banks
    if (Test-Path -LiteralPath $handoff) { Copy-Item -LiteralPath $handoff -Destination $out }
    $files = @(Get-ChildItem -LiteralPath "$userDir/Saved" -Filter 'Chest46*.png' -File -Recurse |
        Where-Object LastWriteTimeUtc -ge $startedAt)
    foreach ($file in $files) { Copy-Item -LiteralPath $file.FullName -Destination $captures }
    $lines = @(Get-Content -LiteralPath $log -ErrorAction SilentlyContinue)
    $lines | Where-Object { $_ -match 'Chest46 |GIRLSAVIOR_14C_|18D GATHERING|Gathering verified|Runtime Table departure |Checkpoint verified|Checkpoint restored and paused|Failed to load|Error:' } |
        Set-Content -LiteralPath "$out/Timeline.txt"
    $observations = @($lines | Select-String -Pattern $pattern | ForEach-Object {
        $match = $_.Matches[0]
        $sample = [ordered]@{}
        foreach ($group in 'part','style','seed','mesh','finish','opened','hinge','pitch','yaw','roll','moving','hidden','body','lid') {
            $sample[$group] = $match.Groups[$group].Value
        }
        $sample.validEndpoint = $sample.moving -eq '1' -or (Test-LidPose $sample)
        $seedFloat = ([long]$sample.seed % 65536) / 64
        $expectedPrimitive = $seedFloat.ToString('F6', [CultureInfo]::InvariantCulture) + '/' + $sample.style
        $sample.validPrimitiveData = $sample.body -ceq $expectedPrimitive -and $sample.lid -ceq $expectedPrimitive
        [pscustomobject]$sample
    })
    ConvertTo-Json -InputObject $observations | Set-Content -LiteralPath "$out/Chests.json"
    $wrongPresentation = @($observations | Where-Object {
        $_.finish -cne 'MI_AbyssChest' -or $_.style -cne $(if ($_.part -eq 'Early') {'0'} else {'1'}) -or
        !$_.validEndpoint -or !$_.validPrimitiveData
    })
    $expectedMarker = switch ($phase) {
        'Play' { 'GIRLSAVIOR_14C_PASS scenario=SideChallenges' }
        'ColdTable' { 'GIRLSAVIOR_14C_PASS scenario=ResumeTable' }
        default { "18D GATHERING RESULT PASS phase=$phase " }
    }
    $completed = @($lines | Select-String -SimpleMatch $expectedMarker).Count -eq 1
    $closed = @($observations | Where-Object { $_.opened -eq '0' -and $_.moving -eq '0' -and $_.hidden -eq '0' } | ForEach-Object part | Sort-Object -Unique)
    $spent = @($observations | Where-Object { $_.opened -eq '1' -and $_.moving -eq '0' -and $_.hidden -eq '0' } | ForEach-Object part | Sort-Object -Unique)
    $pass = $code -eq 0 -and $completed -and $wrongPresentation.Count -eq 0
    if ($phase -eq 'Play') {
        $pass = $pass -and @($primaryChest | Where-Object { $_ -notin $closed }).Count -eq 0 -and
            'Early' -in $spent -and 'Shared' -in $spent -and @($lines | Select-String -SimpleMatch 'Gathering verified').Count -eq 1
        $requiredCaptures = 'Chest46EarlyClosed.png','Chest46EarlySpent.png','Chest46SharedClosed.png','Chest46SharedSpent.png'
        $pass = $pass -and @($requiredCaptures | Where-Object { $_ -notin $files.Name }).Count -eq 0
    }
    if ($phase -eq 'ColdTable') {
        $after = @($bankFiles | Get-FileHash)
        $bankChanges = @(Compare-Object @($before.Hash) @($after.Hash))
        $pass = $pass -and 'Early' -in $spent -and 'Shared' -in $spent -and $bankChanges.Count -eq 0
    }
    $all[$phase] = [ordered]@{ passed = $pass; exitCode = $code; expectedMarker = $expectedMarker; closed = $closed; spent = $spent;
        observations = $observations.Count; banks = @($bankFiles | Get-FileHash); captureHashes = @(Get-ChildItem -LiteralPath $captures -Filter '*.png' -File | Get-FileHash) }
    $all | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath "$root/Verdict.json"
    if (!$pass) { throw "Cooked $Mode phase $phase incomplete at exit $code. Evidence: $out" }
}
if ($Mode -eq 'Phased') {
    $samples = @{}
    foreach ($phase in 'Seed','Complete','Extract') { $samples[$phase] = @(Get-Content -LiteralPath "$root/$phase/Chests.json" -Raw | ConvertFrom-Json) }
    $openedEarly = @($samples.Seed | Where-Object { $_.part -eq 'Early' -and $_.opened -eq '1' -and $_.moving -eq '0' }) | Select-Object -Last 1
    $coldEarly = @($samples.Complete | Where-Object { $_.part -eq 'Early' -and $_.opened -eq '1' -and $_.moving -eq '0' }) | Select-Object -First 1
    $earlyMatches = $openedEarly -and $coldEarly -and @($replayFields | Where-Object { $openedEarly.$_ -cne $coldEarly.$_ }).Count -eq 0
    $coldShared = @($samples.Extract | Where-Object { $_.part -eq 'Shared' -and $_.opened -eq '1' -and $_.moving -eq '0' }) | Select-Object -First 1
    $openedShared = @($samples.Complete | Where-Object { $_.part -eq 'Shared' -and $_.opened -eq '1' -and $_.moving -eq '0' }) | Select-Object -Last 1
    $sharedMatches = $openedShared -and $coldShared -and @($replayFields | Where-Object { $openedShared.$_ -cne $coldShared.$_ }).Count -eq 0
    $finalSpent = 'Final' -in $all.Extract.spent
    $all['ReplayComparison'] = [ordered]@{ passed = ($earlyMatches -and $sharedMatches -and $finalSpent); earlyIdentical = $earlyMatches;
        sharedIdentical = $sharedMatches; finalSpent = $finalSpent; seedEarly = $openedEarly; restoredEarly = $coldEarly;
        completeShared = $openedShared; restoredShared = $coldShared }
    $all | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath "$root/Verdict.json"
    if (!$all.ReplayComparison.passed) { throw "Cooked phased chest appearance mismatch. Evidence: $root/Verdict.json" }
} else {
    $play = @(Get-Content -LiteralPath "$root/Play/Chests.json" -Raw | ConvertFrom-Json)
    $cold = @(Get-Content -LiteralPath "$root/ColdTable/Chests.json" -Raw | ConvertFrom-Json)
    $replay = [ordered]@{}
    foreach ($part in 'Early','Shared') {
        $live = $play | Where-Object { $_.part -eq $part -and $_.opened -eq '1' -and $_.moving -eq '0' } | Select-Object -Last 1
        $restored = $cold | Where-Object { $_.part -eq $part -and $_.opened -eq '1' -and $_.moving -eq '0' } | Select-Object -First 1
        $animated = @($cold | Where-Object { $_.part -eq $part -and $_.moving -eq '1' }).Count -gt 0
        $matches = $live -and $restored -and @($replayFields | Where-Object { $live.$_ -cne $restored.$_ }).Count -eq 0
        $replay[$part] = [ordered]@{ passed = ($matches -and !$animated); live = $live; restored = $restored; animatedOnContinue = $animated }
    }
    $all['ReplayComparison'] = $replay
    $all | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath "$root/Verdict.json"
    if (!$replay.Early.passed -or !$replay.Shared.passed) { throw "Cooked compact chest appearance mismatch. Evidence: $root/Verdict.json" }
}
if ((Get-FileHash -LiteralPath $exe).Hash -cne $ExpectedExeHash.ToUpperInvariant()) { throw 'Win64 executable changed during the check.' }
Write-Output "Verified cooked $Mode. Evidence: $root/Verdict.json"

