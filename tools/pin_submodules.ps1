# tools/pin_submodules.ps1
#
# Rewrites the three upstream gitlink entries from the pins in this script.
#
# Why a script: the submodules are deliberately NOT checked out in the working tree,
# so a plain `git add -A` treats their directories as deleted and drops the gitlinks.
# After any `git add -A`, run this to restore them.

param(
    [string]$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
)

$ErrorActionPreference = 'Stop'

$pins = [ordered]@{
    'upstream/NextClient'  = '1b0c7bd4593ea7e59479b584c47c8cf6939ed3f4'
    'upstream/cs16-client' = 'bb60674c120ae9bf8fa7854018bea8a77e71c17f'
    'upstream/xash3d-fwgs' = 'f31b8c3b0cb6290c666222348d8ff2b1ba2f6e26'
}

foreach ($path in $pins.Keys) {
    $sha = $pins[$path]
    git -C $RepoRoot update-index --add --cacheinfo "160000,$sha,$path"
    Write-Host ("{0} -> {1}" -f $path, $sha)
}

Write-Host ''
git -C $RepoRoot submodule status
