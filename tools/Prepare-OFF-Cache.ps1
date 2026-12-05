param(
    [Parameter(Mandatory=$true)]
    [string]$GameDir
)

$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
$root = (Resolve-Path -LiteralPath $GameDir).Path
$converted = 0
$skipped = 0
$failed = 0

function Write-Xyz([string]$Path) {
    $bmp = [System.Drawing.Bitmap]::FromFile($Path)
    try {
        $isIndexed = (($bmp.PixelFormat -band [System.Drawing.Imaging.PixelFormat]::Indexed) -ne 0)
        $bpp = [System.Drawing.Image]::GetPixelFormatSize($bmp.PixelFormat)
        if (-not $isIndexed -or $bpp -ne 8 -or $bmp.Width -gt 65535 -or $bmp.Height -gt 65535) {
            return $false
        }

        $rect = New-Object System.Drawing.Rectangle(0, 0, $bmp.Width, $bmp.Height)
        $data = $bmp.LockBits($rect, [System.Drawing.Imaging.ImageLockMode]::ReadOnly,
                              [System.Drawing.Imaging.PixelFormat]::Format8bppIndexed)
        try {
            $w = $bmp.Width
            $h = $bmp.Height
            $raw = New-Object byte[] ($w * $h)
            $row = New-Object byte[] ([Math]::Abs($data.Stride))
            for ($y = 0; $y -lt $h; $y++) {
                $sourceY = if ($data.Stride -ge 0) { $y } else { $h - 1 - $y }
                $ptr = [IntPtr]::Add($data.Scan0, $sourceY * [Math]::Abs($data.Stride))
                [Runtime.InteropServices.Marshal]::Copy($ptr, $row, 0, $row.Length)
                [Array]::Copy($row, 0, $raw, $y * $w, $w)
            }
        }
        finally {
            $bmp.UnlockBits($data)
        }

        $palette = $bmp.Palette.Entries
        $payload = New-Object byte[] (768 + $raw.Length)
        for ($i = 0; $i -lt 256; $i++) {
            if ($i -lt $palette.Length) {
                $payload[$i * 3] = $palette[$i].R
                $payload[$i * 3 + 1] = $palette[$i].G
                $payload[$i * 3 + 2] = $palette[$i].B
            }
        }
        [Array]::Copy($raw, 0, $payload, 768, $raw.Length)

        $memory = New-Object System.IO.MemoryStream
        $deflate = New-Object System.IO.Compression.DeflateStream(
            $memory, [System.IO.Compression.CompressionMode]::Compress, $true)
        try { $deflate.Write($payload, 0, $payload.Length) }
        finally { $deflate.Dispose() }
        $compressed = $memory.ToArray()
        $memory.Dispose()

        # XYZ is a zlib stream: RFC1950 header + raw DEFLATE + Adler-32.
        $a = [long]1
        $b = [long]0
        foreach ($v in $payload) {
            $a = ($a + [long]$v) % 65521
            $b = ($b + $a) % 65521
        }
        $adler = [uint32](($b -band 65535) -shl 16 -bor ($a -band 65535))
        $out = New-Object System.IO.MemoryStream
        $writer = New-Object System.IO.BinaryWriter($out)
        $writer.Write([byte[]](0x58,0x59,0x5A,0x31))
        $writer.Write([uint16]$bmp.Width)
        $writer.Write([uint16]$bmp.Height)
        $writer.Write([byte[]](0x78,0x9C))
        $writer.Write($compressed)
        $writer.Write([byte](($adler -shr 24) -band 255))
        $writer.Write([byte](($adler -shr 16) -band 255))
        $writer.Write([byte](($adler -shr 8) -band 255))
        $writer.Write([byte]($adler -band 255))
        $writer.Flush()
        $bytes = $out.ToArray()
        $writer.Dispose()
        $out.Dispose()
        [System.IO.File]::WriteAllBytes([System.IO.Path]::ChangeExtension($Path, ".xyz"), $bytes)
        return $true
    }
    finally {
        $bmp.Dispose()
    }
}

Write-Host "Preparing lossless OFF image cache in: $root"
Write-Host "Original PNGs will not be changed."
Get-ChildItem -LiteralPath $root -Recurse -File -Filter *.png | ForEach-Object {
    $xyz = [System.IO.Path]::ChangeExtension($_.FullName, ".xyz")
    if ((Test-Path -LiteralPath $xyz) -and
        (Get-Item -LiteralPath $xyz).LastWriteTimeUtc -ge $_.LastWriteTimeUtc) {
        $script:skipped++
        return
    }
    try {
        if (Write-Xyz $_.FullName) {
            $script:converted++
        } else {
            $script:skipped++
        }
    } catch {
        Write-Warning ("Skipped {0}: {1}" -f $_.FullName, $_.Exception.Message)
        $script:failed++
    }
}

Write-Host ""
Write-Host ("Converted indexed PNGs: {0}" -f $converted)
Write-Host ("Skipped (not compatible or already cached): {0}" -f $skipped)
Write-Host ("Failed: {0}" -f $failed)
Write-Host "You can now copy this game folder to SD:/Aurora/Apps/C/OFF/"
