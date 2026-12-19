[CmdletBinding()]
param(
    [string]$BuildRoot = "$PSScriptRoot/../Saved/Step78/Acceptance",
    [string]$BranchArguments = '',
    [Parameter(Mandatory)] [string]$BranchSourceUserDir,
    [ValidatePattern('^[0-9a-fA-F]{32}$')]
    [Parameter(Mandatory)] [string]$BranchSourceProfile
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $BuildRoot).Path
$binary = (Resolve-Path -LiteralPath "$root/Win64Development/Archive/GirlSavior/Binaries/Win64/GirlSavior.exe").Path
$preview = (New-Item -ItemType Directory -Force -Path "$root/Preview").FullName
$shell = New-Object -ComObject WScript.Shell

function New-RiftWeaverShortcut(
    [string]$Name, [string]$Map, [string]$Profile, [string]$ModeArguments,
    [string]$SaveNamespace, [switch]$MutedWalk
) {
    $file = Join-Path $preview "$Name.lnk"
    $shortcut = $shell.CreateShortcut($file)
    $shortcut.TargetPath = $binary
    $shortcut.WorkingDirectory = Split-Path -Parent $binary
    $shortcut.Description = $Name
    $user = (New-Item -ItemType Directory -Force -Path "$root/Profiles/$Profile").FullName
    $sound = if ($MutedWalk) { ' -NoSound' } else { '' }
    $walk = if ($MutedWalk) { ',GirlSavior.RiftWeaverWalkStart' } else { '' }
    $options = "$Map -windowed -ResX=1280 -ResY=720 -nosplash -d3d11 -culture=ru -GirlSaviorWeaponTestProfile=$SaveNamespace `"-UserDir=$user/`" `"-ExecCmds=t.MaxFPS 120$walk`"$sound $ModeArguments"
    $shortcut.Arguments = $options
    $shortcut.Save()
    $saved = $shell.CreateShortcut($file)
    if ($saved.TargetPath -ne $binary -or $saved.Arguments -ne $options -or $saved.WorkingDirectory -ne $shortcut.WorkingDirectory) {
        throw "Shortcut did not round-trip: $file"
    }
    Get-Item -LiteralPath $file
}

$solo = '/Game/Maps/TestMaps/RiftWeaverSolo'
$mixed = '/Game/Maps/TestMaps/RiftWeaverMixed'
New-RiftWeaverShortcut '01 Ткач разломов' $solo RiftWeaver78Solo '-GirlSaviorWeaponCombatTest' '78e62d77377f4271b43a2abe107f4601'
New-RiftWeaverShortcut '02 Ткач без звука, рывок на перезарядке' $solo RiftWeaver78Walk '-GirlSaviorWeaponCombatTest' '78e62d77377f4271b43a2abe107f4602' -MutedWalk
New-RiftWeaverShortcut '03 Ткач и Преследователи' $mixed RiftWeaver78Mixed '-GirlSaviorWeaponCombatTest' '78e62d77377f4271b43a2abe107f4603'
$branchNamespace = '78e62d77377f4271b43a2abe107f4604'
if ($BranchSourceUserDir -or $BranchSourceProfile) {
    if (!$BranchSourceUserDir -or !$BranchSourceProfile) {
        throw 'Pass both the isolated branch source user directory and profile.'
    }
    $bankName = "E1_CampaignTest_${BranchSourceProfile}_*.sav"
    $banks = @(Get-ChildItem -LiteralPath "$BranchSourceUserDir/Saved/SaveGames" -Filter $bankName -File)
    if (!$banks.Count -or @($banks | Where-Object Attributes -Match 'ReparsePoint').Count) {
        throw 'The isolated branch campaign banks are missing or linked.'
    }
    $saveDir = (New-Item -ItemType Directory -Force -Path "$root/Profiles/RiftWeaver78Branch/Saved/SaveGames").FullName
    foreach ($bank in $banks) {
        $destination = Join-Path $saveDir $bank.Name
        if (!(Test-Path -LiteralPath $destination)) {
            Copy-Item -LiteralPath $bank.FullName -Destination $destination
        }
    }
    $branchNamespace = $BranchSourceProfile
}
New-RiftWeaverShortcut '04 Отмеченная боевая ветка и Продолжить' '/Game/Maps/MainMenu' RiftWeaver78Branch "-RiftWeaver78 $BranchArguments" -SaveNamespace $branchNamespace
