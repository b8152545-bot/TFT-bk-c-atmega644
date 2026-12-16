# fontpreview.ps1 - ASCII preview of a rendered glyph
param(
    [string]$CpList = "0x30,0x41,0x410,0x411,0x430",
    [int]$H = 11,
    [string]$Family = "Arial"
)
Add-Type -AssemblyName System.Drawing

function Make-Font([string]$family, [int]$targetH) {
    for ($try = ($targetH - 2); $try -le ($targetH + 4); $try += 0.5) {
        $f = New-Object System.Drawing.Font($family, [single]$try, [System.Drawing.FontStyle]::Regular, [System.Drawing.GraphicsUnit]::Pixel)
        $asc  = [math]::Round($f.FontFamily.GetCellAscent($f.Style)  * $f.Size / $f.FontFamily.GetEmHeight($f.Style))
        $desc = [math]::Round($f.FontFamily.GetCellDescent($f.Style) * $f.Size / $f.FontFamily.GetEmHeight($f.Style))
        if (($asc + $desc) -ge $targetH) { return @{ Font = $f; Ascent = $asc } }
    }
    $f = New-Object System.Drawing.Font($family, [single]$targetH, [System.Drawing.FontStyle]::Regular, [System.Drawing.GraphicsUnit]::Pixel)
    return @{ Font = $f; Ascent = [math]::Round($f.Size) }
}

$made = Make-Font $Family $H
$font = $made.Font
Write-Host ("family={0} size={1} ascent={2}" -f $Family, $font.Size, $made.Ascent)

$bmp = New-Object System.Drawing.Bitmap 96, ($H + 8)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::SingleBitPerPixelGridFit
$fmt = [System.Drawing.StringFormat]::GenericTypographic

foreach ($cpStr in $CpList.Split(",")) {
    $cp = [Convert]::ToInt32($cpStr.Trim(), 16)
    $s = [string][char]$cp
    $g.Clear([System.Drawing.Color]::Black)
    $g.DrawString($s, $font, [System.Drawing.Brushes]::White, 0, 0, $fmt)
    $sz = $g.MeasureString($s, $font, 1000, $fmt)
    $w = [int][math]::Ceiling($sz.Width)
    Write-Host ("--- U+{0:X4} '{1}' width={2} ---" -f $cp, $s, $w)
    for ($y = 0; $y -lt $H; $y++) {
        $line = ""
        for ($x = 0; $x -lt ([math]::Max($w, 6)); $x++) {
            $px = $bmp.GetPixel($x, $y)
            $line += $(if ($px.R -gt 127) { "#" } else { "." })
        }
        Write-Host $line
    }
}
$g.Dispose(); $bmp.Dispose(); $font.Dispose()
