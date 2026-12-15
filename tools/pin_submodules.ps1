# tools/pin_submodules.ps1
#
# Rewrites the upstream gitlink entries from the pins in this script.
#
# Why a script: some submodules are deliberately NOT checked out in the working tree,
# so a plain `git add -A` treats their directories as deleted and drops the gitlinks.
# After any `git add -A`, run this to restore them.

param(
    [string]$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
)

$ErrorActionPreference = 'Stop'

# Every module the port consumes. The SDK pin is the one NclNitroApi shipped with
# (that is what the reference APK was built against), not the SDK's own main tip.
$pins = [ordered]@{
    'upstream/NextClient'          = '1b0c7bd4593ea7e59479b584c47c8cf6939ed3f4'
    'upstream/NclNitroApi'         = 'ea8b002773d7d7e5c8362c6ba791b1aec460f78e'
    'upstream/ncl-hl1-source-sdk'  = 'c9f95e6f91f67d79002a79df13244a7538ab799f'
    'upstream/vgui2-dev'           = 'bb7fdba43994bf27934d75d5031d917a448e1010'
    'upstream/cs16-client'         = 'bb60674c120ae9bf8fa7854018bea8a77e71c17f'
    'upstream/xash3d-fwgs'         = 'f31b8c3b0cb6290c666222348d8ff2b1ba2f6e26'
    # public host sources (no mirror needed): the VGUI2 support API on the engine side
    'upstream/freevgui'            = '410c35cd7ed4271ebc0b49ddb5351a248447c319'
    'upstream/vgui2-support'       = '91868378f21ebb39aefd255db5ae6e21b74a4a3b'
}

foreach ($path in $pins.Keys) {
    $sha = $pins[$path]
    git -C $RepoRoot update-index --add --cacheinfo "160000,$sha,$path"
    Write-Host ("{0} -> {1}" -f $path, $sha)
}

Write-Host ''
git -C $RepoRoot submodule status
