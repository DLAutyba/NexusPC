# Generates app.ico: a rounded-square gradient icon with an "N" monogram.
# ICO container: 16/32/48 raw BMP entries + 256 PNG entry.
Add-Type -AssemblyName System.Drawing

$outPath = Join-Path $PSScriptRoot "app.ico"
$workDir = Join-Path $env:TEMP ("nexus_icon_" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Path $workDir | Out-Null

function New-IconBitmap([int]$size) {
    $bmp = New-Object System.Drawing.Bitmap($size, $size)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit

    $rect = New-Object System.Drawing.Rectangle(0, 0, $size, $size)
    # gradient background
    $brush = New-Object System.Drawing.Drawing2D.LinearGradientBrush(
        $rect,
        [System.Drawing.Color]::FromArgb(255, 42, 171, 238),   # telegram blue
        [System.Drawing.Color]::FromArgb(255, 22, 90, 160),
        55.0)

    $radius = [int]($size * 0.22)
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $d = $radius * 2
    $path.AddArc(0, 0, $d, $d, 180, 90)
    $path.AddArc($size - $d, 0, $d, $d, 270, 90)
    $path.AddArc($size - $d, $size - $d, $d, $d, 0, 90)
    $path.AddArc(0, $size - $d, $d, $d, 90, 90)
    $path.CloseFigure()

    $g.FillPath($brush, $path)

    # "N" monogram
    $fontSize = [int]($size * 0.62)
    $font = New-Object System.Drawing.Font("Segoe UI", $fontSize,
        [System.Drawing.FontStyle]::Bold, [System.Drawing.GraphicsUnit]::Pixel)
    $fmt = New-Object System.Drawing.StringFormat
    $fmt.Alignment = [System.Drawing.StringAlignment]::Center
    $fmt.LineAlignment = [System.Drawing.StringAlignment]::Center
    $whiteBrush = New-Object System.Drawing.SolidBrush([System.Drawing.Color]::White)
    $g.DrawString("N", $font, $whiteBrush, (New-Object System.Drawing.RectangleF(0, ($size * -0.02), $size, $size)), $fmt)

    $g.Dispose()
    return $bmp
}

$sizes = @(16, 32, 48, 256)
$bitmaps = @{}
foreach ($s in $sizes) { $bitmaps[$s] = New-IconBitmap $s }

# Build ICO file
$ms = New-Object System.IO.MemoryStream
$bw = New-Object System.IO.BinaryWriter($ms)

# ICONDIR
$bw.Write([uint16]0)      # reserved
$bw.Write([uint16]1)      # type icon
$bw.Write([uint16]$sizes.Count)

$images = New-Object System.Collections.Generic.List[byte[]]
foreach ($s in $sizes) {
    if ($s -eq 256) {
        $pngStream = New-Object System.IO.MemoryStream
        $bitmaps[$s].Save($pngStream, [System.Drawing.Imaging.ImageFormat]::Png)
        $images.Add($pngStream.ToArray())
    } else {
        # raw BMP entry: BITMAPINFOHEADER (height doubled) + XOR (32bpp BGRA) + AND mask
        $bmp = $bitmaps[$s]
        $xor = New-Object System.Collections.Generic.List[byte]
        for ($y = $s - 1; $y -ge 0; $y--) {
            for ($x = 0; $x -lt $s; $x++) {
                $px = $bmp.GetPixel($x, $y)
                $xor.Add($px.B); $xor.Add($px.G); $xor.Add($px.R); $xor.Add($px.A)
            }
        }
        # AND mask: 1bpp, rows padded to 32 bits, all opaque (alpha handled by XOR)
        $rowBytes = [math]::Ceiling($s / 32.0) * 4
        $and = New-Object byte[] ($rowBytes * $s)

        $img = New-Object System.Collections.Generic.List[byte]
        # BITMAPINFOHEADER
        $img.AddRange([BitConverter]::GetBytes([uint32]40))
        $img.AddRange([BitConverter]::GetBytes([int32]$s))
        $img.AddRange([BitConverter]::GetBytes([int32]($s * 2)))
        $img.AddRange([BitConverter]::GetBytes([uint16]1))
        $img.AddRange([BitConverter]::GetBytes([uint16]32))
        $img.AddRange([BitConverter]::GetBytes([uint32]0))   # BI_RGB
        $img.AddRange([BitConverter]::GetBytes([uint32]($xor.Count + $and.Length)))
        $img.AddRange([BitConverter]::GetBytes([int32]0))
        $img.AddRange([BitConverter]::GetBytes([int32]0))
        $img.AddRange([BitConverter]::GetBytes([uint32]0))
        $img.AddRange([BitConverter]::GetBytes([uint32]0))
        $img.AddRange($xor)
        $img.AddRange($and)
        $images.Add($img.ToArray())
    }
}

# directory entries
$offset = 6 + 16 * $sizes.Count
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $s = $sizes[$i]
    $bw.Write([byte]($(if ($s -eq 256) { 0 } else { $s })))  # width
    $bw.Write([byte]($(if ($s -eq 256) { 0 } else { $s })))  # height
    $bw.Write([byte]0)     # palette
    $bw.Write([byte]0)     # reserved
    $bw.Write([uint16]1)   # planes
    $bw.Write([uint16]32)  # bpp
    $bw.Write([uint32]$images[$i].Length)
    $bw.Write([uint32]$offset)
    $offset += $images[$i].Length
}
foreach ($img in $images) { $bw.Write($img) }
$bw.Flush()

[System.IO.File]::WriteAllBytes($outPath, $ms.ToArray())
$bw.Dispose(); $ms.Dispose()
foreach ($b in $bitmaps.Values) { $b.Dispose() }
Remove-Item -Recurse -Force $workDir -ErrorAction SilentlyContinue
Write-Host "ICO written: $outPath ($([math]::Round($ms.Length/1KB,1)) KB)"
