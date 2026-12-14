# adb install -r of a test APK, with a device check that explains what to do.
param(
    [Parameter(Mandatory = $true)][string]$Apk,
    [switch]$Uninstall,
    [string]$Package = ''
)

$ErrorActionPreference = 'Stop'
$sdk = if ($env:ANDROID_SDK_ROOT) { $env:ANDROID_SDK_ROOT } else { "$env:LOCALAPPDATA\Android\Sdk" }
$adb = Join-Path $sdk 'platform-tools\adb.exe'
if (-not (Test-Path $adb)) { throw "missing $adb" }

$devices = & $adb devices | Select-Object -Skip 1 | Where-Object { $_ -match '\sdevice$' }
if (-not $devices) {
    Write-Host 'no device/emulator in "device" state. Connect one and enable USB debugging, then retry.'
    & $adb devices
    exit 1
}

if ($Uninstall) {
    if (-not $Package) { throw '-Uninstall needs -Package <name>' }
    & $adb uninstall $Package
}

& $adb install -r -d $Apk
if ($LASTEXITCODE -ne 0) { throw "adb install failed ($LASTEXITCODE)" }
Write-Host 'installed.'
