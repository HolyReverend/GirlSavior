[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$ProjectFile,
    [Parameter(Mandatory)][ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Label,
    [switch]$CampObjectDetails
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$run = "$root/Saved/Step70Evidence/$Label"
if (Test-Path -LiteralPath $run) { throw 'Use an unused label' }
$config = "$run/Saved/Config/WindowsEditor"
New-Item -ItemType Directory -Force -Path $config | Out-Null
@('[/Script/UnrealEd.EditorLoadingSavingSettings]', 'bAutoSaveEnable=False',
  '[/Script/UnrealEd.LevelEditorPlaySettings]', 'LastExecutedPlayModeType=PlayMode_InEditorFloating',
  'NewWindowWidth=1280', 'NewWindowHeight=720', 'GameGetsMouseControl=True') |
    Set-Content -LiteralPath "$config/EditorPerProjectUserSettings.ini"
$profile = [guid]::NewGuid().ToString('N')
$project = (Resolve-Path -LiteralPath $ProjectFile).Path
$options = @()
if ($CampObjectDetails) { $options += '-CampObjectDetails' }
& 'C:/Program Files/Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' $project /Game/Maps/SeamlessWorld @options -unattended -nosplash -nop4 -NoTurnkey -NoLiveCoding -NoAssetRegistryCache -RenderOffscreen -windowed -ForceRes -ResX=1280 -ResY=720 -d3d11 -culture=ru "-UserDir=$run/" "-abslog=$run/Measure.log" "-GirlSaviorWeaponTestProfile=$profile" "-ExecutePythonScript=$PSScriptRoot/MeasureCamp70PIE.py" '-DisablePlugins=ModelContextProtocol,UnrealCanvas' '-ini:Engine:[/Script/Engine.Engine]:bSmoothFrameRate=False' '-ExecCmds=t.MaxFPS 0,r.VSync 0,r.VSyncEditor 0,GetIni Engine:/Script/Engine.Engine bSmoothFrameRate' -stdout *> "$run/Console.log"
if ($LASTEXITCODE) { throw "Editor failed with $LASTEXITCODE" }
if ($CampObjectDetails -and !(Select-String -Quiet -SimpleMatch 'CAMP74 DETAILS PASS' -LiteralPath "$run/Measure.log")) {
    throw "Camp detail capture failed. See $run/Measure.log"
}
Get-Content -LiteralPath "$run/Saved/Camp70Frames.json" -Raw | ConvertFrom-Json | Select-Object pawn,camera,median,p95
