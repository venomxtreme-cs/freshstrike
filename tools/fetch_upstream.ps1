# fetch_upstream.ps1 - materialise the pinned submodules
#
# The repo stores upstream trees as gitlinks only (that is what pins a SHA). This script
# turns them into working checkouts at exactly the pinned commits, with the proxy
# workaround this machine needs: git fails with "Proxy CONNECT aborted" when
# HTTP(S)_PROXY is set, but direct connections work.
#
# Optional extra modules (not required to build the GameUI stack):
#   -NitroApi   fetch CS-NextClient/NclNitroApi (account/friends backend, used by GameUI)
#   -Client     fetch upstream/cs16-client (HUD + menu sources)
#   -Xash       fetch upstream/xash3d-fwgs (engine, needs it only for engine work)

param(
    [switch]$NitroApi,
    [switch]$Client,
    [switch]$Xash,
    [switch]$All
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

# git must not inherit the broken proxy
$env:HTTP_PROXY = ''
$env:HTTPS_PROXY = ''
$env:http_proxy = ''
$env:https_proxy = ''

function Get-Submodule([string]$path) {
    Write-Host "==> $path"
    git submodule update --init --depth 1 -- $path
    if ($LASTEXITCODE -ne 0) { throw "failed to init $path" }
    $sha = (git -C $path rev-parse HEAD).Trim()
    Write-Host "    at $sha"
}

if ($All -or $Client) { Get-Submodule 'upstream/cs16-client' }
if ($All -or $NitroApi) {
    if (-not (Test-Path 'upstream/NclNitroApi')) {
        # registered lazily so the core clone stays small
        git submodule add --depth 1 https://github.com/venomxtreme-cs/NclNitroApi-src.git upstream/NclNitroApi
        if ($LASTEXITCODE -ne 0) { throw 'failed to add NclNitroApi' }
    } else {
        Get-Submodule 'upstream/NclNitroApi'
    }
}
if ($All -or $Xash) { Get-Submodule 'upstream/xash3d-fwgs' }

# NextClient is always needed: it holds gameui, engine_mini and the packages
Get-Submodule 'upstream/NextClient'

Write-Host ''
Write-Host 'Submodule status:'
git submodule status
