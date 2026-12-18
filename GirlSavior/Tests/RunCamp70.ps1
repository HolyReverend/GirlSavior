[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$PackagedExe,
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Label,
    [ValidateSet('Fresh', 'Developed', 'Both', 'Export', 'Gathering', 'GateRegression', 'Construction', 'Reopen')][string]$Mode = 'Both',
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$SourceLabel
)

$ErrorActionPreference = 'Stop'
$exe = (Resolve-Path -LiteralPath $PackagedExe).Path
$project = Split-Path -Parent $PSScriptRoot
$evidence = Join-Path $project "Saved/CampPathsEvidence/$Label"
if (Test-Path -LiteralPath $evidence) { throw "Choose a new evidence label. $evidence already exists." }
New-Item -ItemType Directory -Path $evidence | Out-Null
$moduleHash = (Get-FileHash -LiteralPath $exe).Hash
$payload = Join-Path (Split-Path (Split-Path (Split-Path $exe -Parent) -Parent) -Parent) 'Content/Paks/GirlSavior-Windows.ucas'
$payloadHash = (Get-FileHash -LiteralPath $payload).Hash

function Invoke-CampWalkCase {
    param([string]$Case, [string]$Profile, [string]$Fixture)

    $caseRoot = Join-Path $evidence $Case
    $user = Join-Path $caseRoot 'User'
    $saveDir = Join-Path $user 'Saved/SaveGames'
    New-Item -ItemType Directory -Path $saveDir -Force | Out-Null
    if ($Fixture) {
        $banks = @(Get-ChildItem -LiteralPath $Fixture -Filter "E1_CampaignTest_${Profile}_?.sav" -File)
        if (!$banks.Count) { throw "No campaign banks for $Profile in $Fixture" }
        foreach ($bank in $banks) { Copy-Item -LiteralPath $bank.FullName -Destination $saveDir }
        $fixtureHash = @($banks | ForEach-Object { (Get-FileHash -LiteralPath $_.FullName).Hash })
    } else {
        $fixtureHash = $null
    }

    $log = Join-Path $caseRoot 'Walk.log'
    $arguments = @(
        '-Camp70Walk', '-unattended', '-nosplash', '-NoCrashDialog', '-ForceLogFlush',
        '-windowed', '-RenderOffscreen', '-ForceRes', '-ResX=1280', '-ResY=720', '-d3d11', '-culture=ru',
        '-ExecCmds=t.MaxFPS 120', "-UserDir=$user/", "-abslog=$log",
        "-GirlSaviorWeaponTestProfile=$Profile"
    )
    if ($Case -eq 'Export') { $arguments += '-Camp70ExportDeveloped' }
    if ($Case -eq 'Developed') { $arguments += '-Camp70Developed' }
    if ($Mode -eq 'Construction') {
        if ($Case -eq 'Export') { $arguments += '-Camp74Supplies' }
        if ($Case -eq 'Developed') { $arguments += '-Camp74Buy' }
    }
    if ($Mode -eq 'Gathering') { $arguments += '-CampPathsAllWeapons' }
    if ($Mode -eq 'GateRegression' -and $Case -ne 'Export') { $arguments += '-CampPathsGateRegression' }
    [ordered]@{
        Exe = $exe
        ModuleHash = $moduleHash
        PayloadHash = $payloadHash
        Profile = $Profile
        UserDir = $user
        FixtureHash = $fixtureHash
        Arguments = $arguments
    } | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $caseRoot 'Launch.json')
    $launch = [Diagnostics.ProcessStartInfo]::new($exe)
    $launch.UseShellExecute = $false
    $launch.CreateNoWindow = $true
    $launch.WorkingDirectory = Split-Path -Parent $exe
    $launch.RedirectStandardOutput = $true
    $launch.RedirectStandardError = $true
    foreach ($argument in $arguments) { $launch.ArgumentList.Add($argument) }
    $process = [Diagnostics.Process]::Start($launch)
    $stdout = $process.StandardOutput.ReadToEndAsync()
    $stderr = $process.StandardError.ReadToEndAsync()
    try {
        if (!$process.WaitForExit(200000)) {
            $process.Kill()
            $process.WaitForExit()
            throw "$Case timed out. See $log"
        }
        $exitCode = $process.ExitCode
    } finally {
        $process.Dispose()
        $stdout.GetAwaiter().GetResult() | Set-Content -LiteralPath (Join-Path $caseRoot 'Stdout.txt')
        $stderr.GetAwaiter().GetResult() | Set-Content -LiteralPath (Join-Path $caseRoot 'Stderr.txt')
    }
    $line = @(Select-String -LiteralPath $log -SimpleMatch 'CAMP70 RESULT')
    if ($exitCode -ne 0 -or $line.Count -ne 1 -or $line[0].Line -notmatch 'CAMP70 RESULT PASS') {
        throw "$Case failed with exit code $exitCode. See $log"
    }
    if ($Case -ne 'Export') {
        $shots = Join-Path $user 'Saved/CampPaths'
        $lastDoor = if ($Mode -eq 'Gathering') { '11-Gathering' } else { '11-Weapon' }
        $requiredCaptures = if ($Mode -eq 'GateRegression') {
            @('01-Spawn', 'Gate-LeftInnerArch', 'Gate-RightInnerArch', 'Gate-WeaponBeforeReturn',
                'Gate-1-Recon', 'Gate-1-Weapon', 'Gate-2-Recon', 'Gate-2-Weapon', 'Gate-3-Recon', 'Gate-3-Weapon')
        } else {
            @('01-Spawn','02-Arrival-from-annex','03-Arrival-at-platform',
                '04-Left-arch','05-Left-annex','06-Rescue','07-Hunt','08-Right-arch','09-Right-annex','10-Recon',$lastDoor)
        }
        foreach ($name in $requiredCaptures) {
            if (!(Test-Path -LiteralPath (Join-Path $shots "$name.png") -PathType Leaf)) {
                throw "$Case missing capture $name"
            }
        }
        if (!(Select-String -LiteralPath $log -SimpleMatch 'capFPS=120' -Quiet)) { throw "$Case missed runtime FPS cap verification" }
        if ($Mode -eq 'GateRegression') {
            $reconOpen = [int]($Case -eq 'Developed')
            $recon = @(Select-String -LiteralPath $log -SimpleMatch "gate held mission=Reconnaissance.Borderland open=$reconOpen afterReturns=1")
            $weapon = @(Select-String -LiteralPath $log -SimpleMatch 'gate held mission=WeaponSearch.Shotgun open=1 afterReturns=1')
            if ($recon.Count -ne 3 -or $weapon.Count -ne 3) {
                throw "$Case did not complete all six held gate approaches. See $log"
            }
        }
    }
    Write-Output $line[0].Line
}

$errors = [Collections.Generic.List[string]]::new()
if ($Mode -in 'Export','Developed','Both','Gathering','GateRegression','Construction','Reopen') {
    $profile = [guid]::NewGuid().ToString('N')
    try {
        $export = Join-Path $evidence 'Export'
        if ($Mode -eq 'Reopen') {
            if (!$SourceLabel) { throw 'Reopen requires the Construction evidence label.' }
            $source = Join-Path $project "Saved/CampPathsEvidence/$SourceLabel/Developed"
            $log = Join-Path $source 'Walk.log'
            if (!(Select-String -Quiet -LiteralPath $log -SimpleMatch 'CAMP74 purchased') -or
                !(Select-String -Quiet -LiteralPath $log -SimpleMatch 'CAMP70 RESULT PASS')) {
                throw 'No verified purchase and return in the source profile.'
            }
            $profile = (Get-Content -Raw -LiteralPath "$source/Launch.json" | ConvertFrom-Json).Profile
            if ($profile -notmatch '^[0-9a-f]{32}$') { throw 'Invalid purchase profile.' }
            New-Item -ItemType Directory -Force -Path "$export/User/Saved/SaveGames" | Out-Null
            Get-ChildItem -LiteralPath "$source/User/Saved/SaveGames" -Filter "E1_CampaignTest_${profile}_?.sav" -File |
                Copy-Item -Destination "$export/User/Saved/SaveGames"
        } elseif ($SourceLabel) {
            $export = Join-Path $project "Saved/CampPathsEvidence/$SourceLabel/Export"
            $metadata = Get-Content -LiteralPath (Join-Path $export 'Launch.json') -Raw | ConvertFrom-Json
            $profile = $metadata.Profile
            if ($profile -notmatch '^[0-9a-f]{32}$') { throw 'Export metadata has an invalid profile.' }
        } else {
            Invoke-CampWalkCase -Case Export -Profile $profile
        }
        if ($Mode -ne 'Export') {
            $fixture = Join-Path $export 'User/Saved/SaveGames'
            Invoke-CampWalkCase -Case Developed -Profile $profile -Fixture $fixture
        }
    } catch { $errors.Add($_.Exception.Message) }
}
if ($Mode -in 'Fresh','Both','GateRegression') {
    try {
        Invoke-CampWalkCase -Case Fresh -Profile ([guid]::NewGuid().ToString('N'))
    } catch { $errors.Add($_.Exception.Message) }
}
if ($errors.Count) { throw ($errors -join [Environment]::NewLine) }
