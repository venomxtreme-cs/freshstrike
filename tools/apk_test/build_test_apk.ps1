# Builds a signed test APK by swapping native libraries into one of the dev's APKs.
#
#   .\build_test_apk.ps1 -BaseApk "..\..\Xash3D FWGS_0.21-a4d4155.apk" `
#       -Libs @{ 'libGameUI.so' = 'C:\build\libGameUI.so' } `
#       -OutApk  "C:\build\test-xash.apk"
#
# The originals are only ever opened for reading; everything is written under -OutDir.
param(
    [Parameter(Mandatory = $true)][string]$BaseApk,
    [Parameter(Mandatory = $true)][hashtable]$Libs,
    [string]$Abi = 'arm64-v8a',
    [string]$OutDir = '',
    [string]$OutApk = '',
    [string]$Keystore = "$env:USERPROFILE\.android\debug.keystore",
    [string]$KeyAlias = 'androiddebugkey',
    [string]$StorePass = 'android'
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)   # freshstrike/
if (-not $OutDir) { $OutDir = Join-Path $root 'build\apk_test' }
New-Item -ItemType Directory -Force $OutDir | Out-Null

$sdk = if ($env:ANDROID_SDK_ROOT) { $env:ANDROID_SDK_ROOT } else { "$env:LOCALAPPDATA\Android\Sdk" }
$bt = Get-ChildItem "$sdk\build-tools" -Directory | Sort-Object Name -Descending | Select-Object -First 1
$zipalign = Join-Path $bt.FullName 'zipalign.exe'
$apksigner = Join-Path $bt.FullName 'apksigner.bat'
foreach ($t in @($zipalign, $apksigner)) {
    if (-not (Test-Path $t)) { throw "missing build tool: $t" }
}

$baseName = [IO.Path]::GetFileNameWithoutExtension($BaseApk)
if (-not $OutApk) { $OutApk = Join-Path $OutDir ("{0}-test.apk" -f ($baseName -replace '\s+', '_')) }
$unsigned = Join-Path $OutDir ("{0}-unsigned.apk" -f [IO.Path]::GetFileNameWithoutExtension($OutApk))
$aligned = Join-Path $OutDir ("{0}-aligned.apk" -f [IO.Path]::GetFileNameWithoutExtension($OutApk))

$libArgs = @()
foreach ($name in $Libs.Keys) { $libArgs += @('--lib', "$name=$($Libs[$name])") }

Write-Host "==> repack $BaseApk"
python (Join-Path $PSScriptRoot 'repack_apk.py') $BaseApk $unsigned --abi $Abi @libArgs
if ($LASTEXITCODE -ne 0) { throw "repack failed ($LASTEXITCODE)" }

Write-Host "==> zipalign"
& $zipalign -f -p 4 $unsigned $aligned
if ($LASTEXITCODE -ne 0) { throw "zipalign failed ($LASTEXITCODE)" }

Write-Host "==> sign"
& $apksigner sign --ks $Keystore --ks-key-alias $KeyAlias --ks-pass "pass:$StorePass" --key-pass "pass:$StorePass" --out $OutApk $aligned
if ($LASTEXITCODE -ne 0) { throw "apksigner failed ($LASTEXITCODE)" }

Write-Host "==> verify"
& $apksigner verify --print-certs $OutApk
if ($LASTEXITCODE -ne 0) { throw "signature verification failed" }

Remove-Item $unsigned, $aligned -ErrorAction SilentlyContinue
Write-Host "OK: $OutApk"
