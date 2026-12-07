
param()
$ErrorActionPreference='Continue'
Add-Type -AssemblyName System.Drawing
$repo=(Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$chrome='C:\Program Files\Google\Chrome\Application\chrome.exe'
if(-not (Test-Path $chrome)){throw 'Chrome headless not available'}
$brand=Join-Path $repo 'custom_components\energy_meter_ha_fu\brand'
New-Item -ItemType Directory -Force $brand | Out-Null
$jobs=@(
 @{Input='energy-meter-icon.svg';Out='icon.png';Width=256;Height=256},
 @{Input='energy-meter-icon.svg';Out='icon@2x.png';Width=512;Height=512},
 @{Input='energy-meter-logo.svg';Out='logo.png';Width=570;Height=128}
)
foreach($job in $jobs){
 $svg=Get-Content (Join-Path $PSScriptRoot $job.Input) -Raw -Encoding UTF8
 $svg=$svg.Replace('<svg ','<svg width="'+$job.Width+'" height="'+$job.Height+'" ')
 $html='<!doctype html><html><head><meta charset="utf-8"></head><body style="margin:0;background:#fff;">'+$svg+'</body></html>'
 $htmlFile=Join-Path $env:TEMP ('energy-meter-brand-'+$job.Out+'.html')
 $shot=Join-Path $env:TEMP ('energy-meter-brand-'+$job.Out+'.shot.png')
 [IO.File]::WriteAllText($htmlFile,$html,[Text.UTF8Encoding]::new($false))
 $winWidth=[Math]::Max(640,$job.Width+40)
 $winHeight=[Math]::Max(700,$job.Height+150)
 $url=([Uri]::new($htmlFile)).AbsoluteUri
 & $chrome --headless=new --disable-gpu --no-first-run --no-default-browser-check --disable-extensions --hide-scrollbars --window-size="$winWidth,$winHeight" --screenshot="$shot" "$url" 2>$null | Out-Null
 if(-not (Test-Path $shot)){throw "No browser screenshot $shot"}
 $image=[Drawing.Bitmap]::new($shot)
 try{
  if($image.Width -lt $job.Width -or $image.Height -lt $job.Height){throw 'Screenshot is too small'}
  $output=[Drawing.Bitmap]::new($job.Width,$job.Height,[Drawing.Imaging.PixelFormat]::Format32bppArgb)
  try {
   $g=[Drawing.Graphics]::FromImage($output)
   try {$g.DrawImage($image,[Drawing.Rectangle]::new(0,0,$job.Width,$job.Height),[Drawing.Rectangle]::new(0,0,$job.Width,$job.Height),[Drawing.GraphicsUnit]::Pixel)} finally {$g.Dispose()}
   $outpath=Join-Path $brand $job.Out
   $output.Save($outpath,[Drawing.Imaging.ImageFormat]::Png)
   Write-Output ("PNG_RENDER_OK "+$job.Out+" "+$job.Width+"x"+$job.Height+" "+(Get-Item $outpath).Length+"B")
  }finally {$output.Dispose()}
 }finally {$image.Dispose()}
}
