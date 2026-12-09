[CmdletBinding(DefaultParameterSetName = 'Video')]
param(
    [Parameter(Mandatory, ParameterSetName = 'Video')][string]$FrameDirectory,
    [Parameter(Mandatory, ParameterSetName = 'Video')]
    [ValidatePattern('^[A-Za-z0-9_-]+$')][string]$FramePrefix,
    [Parameter(Mandatory, ParameterSetName = 'Video')]
    [ValidateRange(1, 120)][int]$FramesPerSecond,
    [Parameter(Mandatory, ParameterSetName = 'Video')][string]$VideoPath,
    [Parameter(ParameterSetName = 'Video')][string]$FfmpegPath,
    [Parameter(Mandatory, ParameterSetName = 'Comparison')][string]$DirectPng,
    [Parameter(Mandatory, ParameterSetName = 'Comparison')][string]$LumenLitePng,
    [Parameter(Mandatory, ParameterSetName = 'Comparison')][string]$LocalFillPng,
    [Parameter(Mandatory, ParameterSetName = 'Comparison')][string]$ComparisonPath
)

Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'

function Get-MediaOutputPath([string]$Path, [string]$Extension) {
    $absolutePath = $ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Path)
    if ([IO.Path]::GetExtension($absolutePath) -ine $Extension) {
        throw "Expected a $Extension output path. Received '$Path'."
    }
    if (Test-Path -LiteralPath $absolutePath) {
        throw "Output already exists at '$absolutePath'. Choose a new path."
    }
    New-Item -ItemType Directory -Force -Path ([IO.Path]::GetDirectoryName($absolutePath)) | Out-Null
    return $absolutePath
}

function Get-PngSize([string]$Path) {
    $stream = [IO.File]::OpenRead($Path)
    try {
        $header = [byte[]]::new(24)
        if ($stream.Read($header, 0, $header.Length) -ne $header.Length -or
            [Convert]::ToHexString($header, 0, 16) -ne '89504E470D0A1A0A0000000D49484452') {
            throw "Invalid PNG header in '$Path'."
        }
        $width = [Convert]::ToInt32([Convert]::ToHexString($header, 16, 4), 16)
        $height = [Convert]::ToInt32([Convert]::ToHexString($header, 20, 4), 16)
        if ($width -le 0 -or $height -le 0) { throw "Invalid PNG dimensions in '$Path'." }
        return [pscustomobject]@{ Width = $width; Height = $height }
    }
    finally {
        $stream.Dispose()
    }
}

if ($PSCmdlet.ParameterSetName -eq 'Video') {
    if (!$FfmpegPath) {
        $ffmpegCommand = Get-Command ffmpeg -CommandType Application -ErrorAction SilentlyContinue
        if ($ffmpegCommand) {
            $FfmpegPath = $ffmpegCommand.Source
        }
        else {
            $FfmpegPath = Join-Path $env:ProgramFiles 'Jellyfin/Server/ffmpeg.exe'
        }
    }
    if (!(Test-Path -LiteralPath $FfmpegPath -PathType Leaf)) {
        throw "FFmpeg was not found. Specify an existing executable with -FfmpegPath."
    }
    $FfmpegPath = (Resolve-Path -LiteralPath $FfmpegPath).ProviderPath
    $frameFolder = Get-Item -LiteralPath $FrameDirectory
    if (!$frameFolder.PSIsContainer -or $frameFolder.FullName.Contains('%')) {
        throw "FrameDirectory must be a directory without '%' in its path."
    }

    $frameNamePattern = '^' + [regex]::Escape($FramePrefix) + '(?<Index>[0-9]+)\.png$'
    $frames = @(Get-ChildItem -LiteralPath $frameFolder.FullName -File -Filter "$FramePrefix*.png" |
        ForEach-Object {
            if ($_.Name -cmatch $frameNamePattern) {
                [pscustomobject]@{
                    File = $_
                    Index = [int]$Matches.Index
                    DigitCount = $Matches.Index.Length
                }
            }
        } | Sort-Object Index)
    if ($frames.Count -eq 0) { throw "No numbered '$FramePrefix' PNG frames in '$FrameDirectory'." }

    $firstFrame = $frames[0]
    $frameSize = Get-PngSize $firstFrame.File.FullName
    if ($frameSize.Width % 2 -or $frameSize.Height % 2) {
        throw "H.264 output requires even frame dimensions. Received $($frameSize.Width)x$($frameSize.Height)."
    }
    $expectedIndex = $firstFrame.Index
    foreach ($frame in $frames) {
        if ($frame.Index -ne $expectedIndex -or $frame.DigitCount -ne $firstFrame.DigitCount) {
            throw "Expected frame index $expectedIndex with $($firstFrame.DigitCount) digits. Found '$($frame.File.Name)'."
        }
        $size = Get-PngSize $frame.File.FullName
        if ($size.Width -ne $frameSize.Width -or $size.Height -ne $frameSize.Height) {
            throw "Frame '$($frame.File.Name)' has a different size from '$($firstFrame.File.Name)'."
        }
        $expectedIndex++
    }

    $outputPath = Get-MediaOutputPath $VideoPath '.mp4'
    $temporaryPath = Join-Path ([IO.Path]::GetDirectoryName($outputPath)) "$([guid]::NewGuid()).mp4"
    $inputPattern = Join-Path $frameFolder.FullName "$FramePrefix%0$($firstFrame.DigitCount)d.png"
    try {
        & $FfmpegPath -hide_banner -loglevel error -nostdin -xerror -framerate $FramesPerSecond `
            -start_number $firstFrame.Index -i $inputPattern -frames:v $frames.Count -an `
            -c:v libx264 -crf 16 -pix_fmt yuv420p -movflags +faststart $temporaryPath
        if ($LASTEXITCODE -ne 0) { throw "FFmpeg exited with code $LASTEXITCODE." }
        [IO.File]::Move($temporaryPath, $outputPath)
    }
    finally {
        if (Test-Path -LiteralPath $temporaryPath) { Remove-Item -LiteralPath $temporaryPath }
    }
    Write-Output $outputPath
    return
}

Add-Type -AssemblyName System.Drawing
$profileLabels = @('Direct', 'Lumen Lite', 'Local Fill')
$sourcePaths = @($DirectPng, $LumenLitePng, $LocalFillPng) | ForEach-Object {
    (Resolve-Path -LiteralPath $_).ProviderPath
}
if (@($sourcePaths | Select-Object -Unique).Count -ne $profileLabels.Count) {
    throw 'Select three distinct profile screenshots.'
}
$frameSize = Get-PngSize $sourcePaths[0]
foreach ($sourcePath in $sourcePaths) {
    $size = Get-PngSize $sourcePath
    if ($size.Width -ne $frameSize.Width -or $size.Height -ne $frameSize.Height) {
        throw "All three profile screenshots must have matching dimensions. Check '$sourcePath'."
    }
}

$outputPath = Get-MediaOutputPath $ComparisonPath '.png'
$temporaryPath = Join-Path ([IO.Path]::GetDirectoryName($outputPath)) "$([guid]::NewGuid()).png"
$labelHeight = 42
$sheet = [Drawing.Bitmap]::new(($frameSize.Width * $profileLabels.Count), ($frameSize.Height + $labelHeight))
try {
    $graphics = [Drawing.Graphics]::FromImage($sheet)
    try {
        $graphics.Clear([Drawing.Color]::FromArgb(24, 24, 24))
        $font = [Drawing.Font]::new([Drawing.FontFamily]::GenericSansSerif, 22, [Drawing.GraphicsUnit]::Pixel)
        try {
            for ($profile = 0; $profile -lt $profileLabels.Count; $profile++) {
                $offsetX = $profile * $frameSize.Width
                $image = [Drawing.Image]::FromFile($sourcePaths[$profile])
                try {
                    $graphics.DrawImageUnscaled($image, $offsetX, $labelHeight)
                    $graphics.DrawString($profileLabels[$profile], $font, [Drawing.Brushes]::White, ($offsetX + 12), 7)
                }
                finally {
                    $image.Dispose()
                }
            }
        }
        finally {
            $font.Dispose()
        }
    }
    finally {
        $graphics.Dispose()
    }
    $sheet.Save($temporaryPath, [Drawing.Imaging.ImageFormat]::Png)
    [IO.File]::Move($temporaryPath, $outputPath)
}
finally {
    $sheet.Dispose()
    if (Test-Path -LiteralPath $temporaryPath) { Remove-Item -LiteralPath $temporaryPath }
}
Write-Output $outputPath
