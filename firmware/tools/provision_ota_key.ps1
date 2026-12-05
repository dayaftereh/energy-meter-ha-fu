param([string]$SecretDir = 'C:\ASH\Workspace\Secrets\energy-meter-ha-fu-ota')
$ErrorActionPreference='Stop'
New-Item -ItemType Directory -Force $SecretDir | Out-Null
$private=Join-Path $SecretDir 'ota-rsa-private.xml'
if(Test-Path $private){throw "Private key already exists at $private; refusing to overwrite"}
$rsa=New-Object System.Security.Cryptography.RSACryptoServiceProvider(2048)
try {
  $rsa.PersistKeyInCsp=$false
  [IO.File]::WriteAllText($private,$rsa.ToXmlString($true),[Text.UTF8Encoding]::new($false))
  $p=$rsa.ExportParameters($false)
  function ToArray([byte[]]$bytes) {return ($bytes | ForEach-Object {'0x'+$_.ToString('X2')}) -join ','}
  $h=@"
// Public key ONLY. Private RSA key stored outside Git repository.
#pragma once
#include <stdint.h>
static unsigned char OTA_RSA_N[] = {$(ToArray $p.Modulus)};
static unsigned char OTA_RSA_E[] = {$(ToArray $p.Exponent)};
static constexpr uint32_t OTA_KEY_BYTES=256;
"@
  [IO.File]::WriteAllText('src\ota_public_key.h',$h,[Text.UTF8Encoding]::new($false))
  $rsa.Dispose()
  Write-Output 'OTA RSA public key generated; private key outside Git workspace.'
  Write-Output ('PUBLIC_MODULUS_BYTES='+$p.Modulus.Length)
} finally { $rsa.Dispose() }
