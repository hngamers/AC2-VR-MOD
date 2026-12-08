$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$path=Join-Path $PSScriptRoot '../config/codex/ezio-tpose.png'
$art=[Drawing.Bitmap]::new($path)
$format=[Drawing.Imaging.PixelFormat]::Format32bppPArgb
$tile=[Drawing.Bitmap]::new(480,480,$format)
$g=[Drawing.Graphics]::FromImage($tile)
try {
  $g.InterpolationMode=[Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
  $g.DrawImage($art,0,0,480,480)
  $g.Flush()
  $data=$tile.LockBits([Drawing.Rectangle]::new(0,0,480,480),[Drawing.Imaging.ImageLockMode]::ReadOnly,$format)
  try {
    $bytes=New-Object byte[] (480*480*4)
    [Runtime.InteropServices.Marshal]::Copy($data.Scan0,$bytes,0,$bytes.Length)
    [IO.File]::WriteAllBytes((Join-Path $PSScriptRoot '../bin/ezio.bgra'),$bytes)
  } finally { $tile.UnlockBits($data) }
} finally { $g.Dispose(); $tile.Dispose(); $art.Dispose() }
