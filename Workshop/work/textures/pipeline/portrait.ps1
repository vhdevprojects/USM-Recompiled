Add-Type -AssemblyName System.Drawing; $d="$PSScriptRoot\..\eyes\portrait"; $i=[Drawing.Image]::FromFile("$d\base.png"); $b=New-Object Drawing.Bitmap $i; $i.Dispose()
$g=[Drawing.Graphics]::FromImage($b); $g.SmoothingMode='AntiAlias'; $g.PixelOffsetMode='HighQuality'
function P($a){ ,([Drawing.PointF[]]@(for($k=0;$k -lt $a.Count;$k+=2){New-Object Drawing.PointF $a[$k],$a[$k+1]})) }
function C($r,$v,$l,$a=255){[Drawing.Color]::FromArgb($a,$r,$v,$l)}
function Stroke($a,$w,$c){ $p=New-Object Drawing.Pen $c,$w; $p.StartCap='Round';$p.EndCap='Round'; $g.DrawBeziers($p,(P $a)); $p.Dispose() }
function Eye($up,$lo,$ix,$iy,$rx,$ry,$white,$w){
 $path=New-Object Drawing.Drawing2D.GraphicsPath; $path.AddBeziers((P $up)); $path.AddBeziers((P $lo)); $path.CloseFigure()
 $g.SetClip($path); $g.FillPath((New-Object Drawing.SolidBrush $white),$path)
 $g.FillEllipse((New-Object Drawing.SolidBrush (C 38 22 14)),[single]($ix-$rx),[single]($iy-$ry),[single](2*$rx),[single](2*$ry))
 $g.FillEllipse((New-Object Drawing.SolidBrush (C 122 74 38)),[single]($ix-$rx*.78),[single]($iy-$ry*.7),[single](1.56*$rx),[single](1.5*$ry))
 $g.FillEllipse((New-Object Drawing.SolidBrush (C 10 6 5)),[single]($ix-$rx*.42),[single]($iy-$ry*.42),[single](.84*$rx),[single](.84*$ry)); $g.ResetClip()
 Stroke $up $w (C 14 8 6); Stroke $lo 0.9 (C 62 34 24 200)
 $g.FillEllipse((New-Object Drawing.SolidBrush (C 255 250 240)),[single]($ix+$rx*.15),[single]($iy-$ry*.6),[single]1.9,[single]1.9) }
Eye @(86,159,90,151,103,149.5,110.5,158) @(110.5,158,105,163.5,93,164,86,159) 101.5 156.2 5.2 5.4 (C 214 190 168) 2.3
Eye @(136.5,157.5,138,151.5,145,150.5,148.5,156) @(148.5,156,147,161.5,140,162,136.5,157.5) 143.6 156 3.3 5.2 (C 240 216 188) 2.0
Stroke @(90,150.5,95,147.2,102,146.8,107,149.5) 0.8 (C 70 40 28 170)
$g.Dispose(); $b.Save("$d\9a34119e.png"); $b.Dispose()
