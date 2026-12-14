# tools/remap_submodules.ps1
#
# Points the NextClient submodules at YOUR forks (so patches land in your account)
# while leaving the engine / cs16-client pins on upstream, whose history contains
# the commits the reference APKs were built from.
#
# Run once after:  git submodule update --init --recursive

param(
    [string]$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
)

$ErrorActionPreference = 'Stop'

$NextClientUrl = 'https://github.com/venomxtreme-cs/NextClient.git'
$SdkUrl        = 'https://github.com/venomxtreme-cs/ncl-hl1-source-sdk.git'

Write-Host "repo: $RepoRoot"

# top level: NextClient -> own fork
git -C $RepoRoot config "submodule.upstream/NextClient.url" $NextClientUrl
Write-Host "upstream/NextClient      -> $NextClientUrl"

# nested inside NextClient: the VGUI2 SDK, where most of the porting work happens
$NextClientDir = Join-Path $RepoRoot 'upstream/NextClient'
if (Test-Path (Join-Path $NextClientDir '.git')) {
    git -C $NextClientDir config "submodule.dep/ncl-hl1-source-sdk.url" $SdkUrl
    Write-Host "dep/ncl-hl1-source-sdk   -> $SdkUrl"
}
else {
    Write-Host "upstream/NextClient is not checked out yet; run:"
    Write-Host "  git submodule update --init --recursive"
    Write-Host "then run this script again."
}

git -C $RepoRoot submodule sync --recursive

Write-Host ''
Write-Host 'current pins:'
git -C $RepoRoot submodule status --recursive
