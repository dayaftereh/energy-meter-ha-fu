param([ValidateSet('stable','ota','all')][string]$Target='all')
$ErrorActionPreference='Stop'
$root=Split-Path -Parent $PSScriptRoot
$fw=Join-Path $root 'firmware'
$py='C:\Users\LLO\.platformio\penv\Scripts\python.exe'
if(-not(Test-Path $py)){$py='python'}
Push-Location $fw
try{
  & $py tools\embed_web.py
  if($LASTEXITCODE -ne 0){throw 'embed web failed'}
  & $py tools\embed_docs.py
  if($LASTEXITCODE -ne 0){throw 'embed docs failed'}
  if($Target -eq 'stable' -or $Target -eq 'all'){
    & $py -m platformio run
    if($LASTEXITCODE -ne 0){throw 'stable build failed'}
  }
  if($Target -eq 'ota' -or $Target -eq 'all'){
    & $py -m platformio run -c platformio_ota_lab.ini
    if($LASTEXITCODE -ne 0){throw 'OTA build failed'}
    & $py tools\test_ota_lab.py
    if($LASTEXITCODE -ne 0){throw 'OTA offline tests failed'}
  }
  Write-Output "MONOREPO_BUILD_PASS target=$Target"
} finally {Pop-Location}
