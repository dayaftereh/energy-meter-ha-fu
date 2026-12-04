param(
 [Parameter(Mandatory=$true)][string]$Binary,
 [Parameter(Mandatory=$true)][string]$Output,
 [string]$PrivateKey='C:\ASH\Workspace\Secrets\energy-meter-ha-fu-ota\ota-rsa-private.xml'
)
$ErrorActionPreference='Stop'
if(-not (Test-Path $PrivateKey)){throw 'Private signing key missing (must remain outside git).'}
if(-not (Test-Path $Binary)){throw 'Firmware binary missing'}
$image=[IO.File]::ReadAllBytes((Resolve-Path $Binary).Path)
if($image.Length -lt 16384 -or $image.Length -gt 1966080){throw 'Image size invalid'}
$rsa=New-Object System.Security.Cryptography.RSACryptoServiceProvider(2048)
try {
 $rsa.PersistKeyInCsp=$false
 $rsa.FromXmlString([IO.File]::ReadAllText((Resolve-Path $PrivateKey).Path))
 $signature=$rsa.SignData($image,[Security.Cryptography.SHA256]::Create())
 if($signature.Length -ne 256){throw 'Signature must be RSA 2048'}
 $ok=$rsa.VerifyData($image,[Security.Cryptography.SHA256]::Create(),$signature)
 if(-not $ok){throw 'Local RSA verify failed'}
 $dest=[IO.File]::Open($Output,[IO.FileMode]::Create,[IO.FileAccess]::Write)
 try{$dest.Write($image,0,$image.Length);$dest.Write($signature,0,$signature.Length)}
 finally{$dest.Dispose()}
 Write-Output ("OTA_PACKAGE_OK image_bytes="+$image.Length+" signature_bytes="+$signature.Length)
 Write-Output ("BINARY_SHA256="+([BitConverter]::ToString(([Security.Cryptography.SHA256]::Create()).ComputeHash($image))).Replace('-','').ToLowerInvariant())
}finally{$rsa.Dispose()}
