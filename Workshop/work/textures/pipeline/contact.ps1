# Contact sheet: -List text file (path|caption per line) -Out png -Cols n -Cell px
param($List,$Out,[int]$Cols=8,[int]$Cell=160,[string]$Mode='bicubic')
Add-Type -AssemblyName System.Drawing
$L=@(Get-Content -LiteralPath $List -Encoding UTF8 | ?{$_})
$rows=[math]::Ceiling($L.Count/$Cols);$lh=14
$b=New-Object Drawing.Bitmap ($Cols*$Cell),($rows*($Cell+$lh))
$g=[Drawing.Graphics]::FromImage($b);$g.Clear([Drawing.Color]::FromArgb(90,60,110))
$g.InterpolationMode=$(if($Mode -eq 'nearest'){'NearestNeighbor'}else{'HighQualityBicubic'});$g.PixelOffsetMode='Half'
$f=New-Object Drawing.Font 'Arial',7.5
$ia=New-Object Drawing.Imaging.ImageAttributes;$ia.SetWrapMode('TileFlipXY')
for($i=0;$i -lt $L.Count;$i++){$p,$t=$L[$i].Split('|',2);$x=($i%$Cols)*$Cell;$y=[math]::Floor($i/$Cols)*($Cell+$lh)
 if(!(Test-Path -LiteralPath $p)){continue}
 $im=[Drawing.Image]::FromFile($p);$s=[math]::Min(($Cell-4)/$im.Width,($Cell-4)/$im.Height)
 $r=New-Object Drawing.Rectangle ($x+2),($y+2),([math]::Max(1,[int]($im.Width*$s))),([math]::Max(1,[int]($im.Height*$s)))
 $g.DrawImage($im,$r,0,0,$im.Width,$im.Height,'Pixel',$ia)
 $g.DrawString($t,$f,[Drawing.Brushes]::White,[single]$x,[single]($y+$Cell-1));$im.Dispose()}
$b.Save($Out);$b.Dispose()
