# ComicBook PNG -> BMP converter.
#
# Reads Russian comic pages from comic_src\*.png (4x source, e.g. 1920x1280),
# downscales them to the engine's logical page size multiplied by SCALE and
# writes 24-bit BMP files to comic\*.bmp, keeping the same base file name.
#
# The game looks for comic\<name>.bmp next to the executable and falls back to
# the original English page inside Doom 2 RPG.ipa when a file is missing.
#
# Usage:
#   powershell -NoProfile -ExecutionPolicy Bypass -File tools\loc\comic-bmp.ps1

param(
    [string]$SourceDir = (Join-Path $PSScriptRoot '..\..\comic_src'),
    [string]$DestDir   = (Join-Path $PSScriptRoot '..\..\comic'),
    [int]$Width  = 1920,
    [int]$Height = 1280
)

Add-Type -AssemblyName System.Drawing

$SourceDir = [System.IO.Path]::GetFullPath($SourceDir)
$DestDir   = [System.IO.Path]::GetFullPath($DestDir)

if (-not (Test-Path -LiteralPath $SourceDir)) {
    Write-Error "Source folder not found: $SourceDir"
    exit 1
}

New-Item -ItemType Directory -Force -Path $DestDir | Out-Null

$files = Get-ChildItem -LiteralPath $SourceDir -Filter '*.png' -File | Sort-Object Name
if ($files.Count -eq 0) {
    Write-Error "No PNG files in $SourceDir"
    exit 1
}

Write-Output ("Source: {0}" -f $SourceDir)
Write-Output ("Dest:   {0}" -f $DestDir)
Write-Output ("Size:   {0}x{1} 24-bit BMP" -f $Width, $Height)

$count = 0
foreach ($file in $files) {
    $image = [System.Drawing.Image]::FromFile($file.FullName)
    try {
        $bmp = New-Object System.Drawing.Bitmap $Width, $Height, ([System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
        try {
            $graphics = [System.Drawing.Graphics]::FromImage($bmp)
            try {
                $graphics.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
                $graphics.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
                $graphics.DrawImage($image, 0, 0, $Width, $Height)
            }
            finally {
                $graphics.Dispose()
            }

            $outPath = Join-Path $DestDir ($file.BaseName + '.bmp')
            $bmp.Save($outPath, [System.Drawing.Imaging.ImageFormat]::Bmp)
            $count++
            Write-Output ("  {0} -> {1}" -f $file.Name, (Split-Path $outPath -Leaf))
        }
        finally {
            $bmp.Dispose()
        }
    }
    finally {
        $image.Dispose()
    }
}

Write-Output ("Done: {0} file(s)" -f $count)
