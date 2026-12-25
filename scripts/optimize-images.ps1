<#
.SYNOPSIS
    Optimizes full-size phone photos from docs/images/originals/ into docs/images/ for GitHub.
.DESCRIPTION
    - Resizes images so the longest edge is at most MaxDimension pixels (default 1400).
    - Auto-applies phone EXIF orientation before stripping all EXIF/GPS metadata.
    - Converts to JPEG at the specified quality (default 82).
    - Cleans filenames (lowercase, spaces replaced with dashes).
    - Uses built-in Windows .NET System.Drawing (no external tools required).
.EXAMPLE
    .\scripts\optimize-images.ps1
    .\scripts\optimize-images.ps1 -Force -MaxDimension 1200 -Quality 80
#>
param(
    [int]$MaxDimension = 1400,
    [long]$Quality = 82,
    [switch]$Force
)

$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing

$repoRoot = Split-Path -Parent $PSScriptRoot
$outputDir = Join-Path $repoRoot "docs\images"
$originalsDir = Join-Path $outputDir "originals"

if (-not (Test-Path $originalsDir)) {
    New-Item -ItemType Directory -Path $originalsDir -Force | Out-Null
    Write-Host "Created $originalsDir - drop your full-size phone photos there and re-run."
    exit 0
}

$jpegCodec = [System.Drawing.Imaging.ImageCodecInfo]::GetImageEncoders() |
    Where-Object { $_.MimeType -eq "image/jpeg" } |
    Select-Object -First 1

$encoderParams = New-Object System.Drawing.Imaging.EncoderParameters(1)
$encoderParams.Param[0] = New-Object System.Drawing.Imaging.EncoderParameter(
    [System.Drawing.Imaging.Encoder]::Quality,
    $Quality
)

$files = Get-ChildItem -Path $originalsDir -File | Where-Object {
    $_.Extension -match '^\.(jpg|jpeg|png|bmp)$'
}

if (-not $files) {
    Write-Host "No images found in $originalsDir"
    exit 0
}

function Apply-ExifOrientation {
    param([System.Drawing.Image]$Image)
    $orientationId = 0x0112
    if ($Image.PropertyIdList -contains $orientationId) {
        $prop = $Image.GetPropertyItem($orientationId)
        $val = [BitConverter]::ToUInt16($prop.Value, 0)
        switch ($val) {
            2 { $Image.RotateFlip([System.Drawing.RotateFlipType]::RotateNoneFlipX) }
            3 { $Image.RotateFlip([System.Drawing.RotateFlipType]::Rotate180FlipNone) }
            4 { $Image.RotateFlip([System.Drawing.RotateFlipType]::Rotate180FlipX) }
            5 { $Image.RotateFlip([System.Drawing.RotateFlipType]::Rotate90FlipX) }
            6 { $Image.RotateFlip([System.Drawing.RotateFlipType]::Rotate90FlipNone) }
            7 { $Image.RotateFlip([System.Drawing.RotateFlipType]::Rotate270FlipX) }
            8 { $Image.RotateFlip([System.Drawing.RotateFlipType]::Rotate270FlipNone) }
        }
    }
}

foreach ($file in $files) {
    $cleanBase = ($file.BaseName.ToLowerInvariant() -replace '[^a-z0-9]+', '-').Trim('-')
    $destPath = Join-Path $outputDir ($cleanBase + ".jpg")

    if (-not $Force -and (Test-Path $destPath) -and ((Get-Item $destPath).LastWriteTimeUtc -ge $file.LastWriteTimeUtc)) {
        Write-Host "Skip (up to date): $($file.Name) -> $cleanBase.jpg"
        continue
    }

    $srcImg = [System.Drawing.Image]::FromFile($file.FullName)
    try {
        Apply-ExifOrientation -Image $srcImg

        $origW = $srcImg.Width
        $origH = $srcImg.Height
        $scale = 1.0
        if ($origW -gt $MaxDimension -or $origH -gt $MaxDimension) {
            $scale = [Math]::Min($MaxDimension / [double]$origW, $MaxDimension / [double]$origH)
        }

        $newW = [Math]::Max(1, [int][Math]::Round($origW * $scale))
        $newH = [Math]::Max(1, [int][Math]::Round($origH * $scale))

        # Drawing onto a fresh Bitmap also strips all EXIF / GPS metadata
        $destBmp = New-Object System.Drawing.Bitmap($newW, $newH)
        try {
            $gfx = [System.Drawing.Graphics]::FromImage($destBmp)
            try {
                $gfx.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
                $gfx.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::HighQuality
                $gfx.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
                $gfx.DrawImage($srcImg, 0, 0, $newW, $newH)
            } finally {
                $gfx.Dispose()
            }
            $destBmp.Save($destPath, $jpegCodec, $encoderParams)
        } finally {
            $destBmp.Dispose()
        }
    } finally {
        $srcImg.Dispose()
    }

    $origKB = [Math]::Round($file.Length / 1KB, 1)
    $newKB = [Math]::Round((Get-Item $destPath).Length / 1KB, 1)
    Write-Host "Optimized: $($file.Name) (${origKB} KB) -> $cleanBase.jpg (${newKB} KB, ${newW}x${newH})"
}
