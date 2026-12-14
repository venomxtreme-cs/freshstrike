# tools/apply_overlay.ps1
#
# Copies this repo's overlay files into the upstream checkouts, so the submodules
# stay pristine (git -C upstream/<x> checkout . reverts everything).
#
# Layout:
#   overlay/NextClient/...    -> upstream/NextClient/...
#   overlay/cs16-client/...   -> upstream/cs16-client/...
#   overlay/xash3d-fwgs/...   -> upstream/xash3d-fwgs/...
#
# With -Check the script only reports what would change (no writes).

param(
    [string]$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path,
    [switch]$Check
)

$ErrorActionPreference = 'Stop'

$trees = @('NextClient', 'cs16-client', 'xash3d-fwgs')
$changed = 0

foreach ($tree in $trees) {
    $src = Join-Path $RepoRoot "overlay/$tree"
    $dst = Join-Path $RepoRoot "upstream/$tree"

    if (-not (Test-Path $src)) { continue }
    if (-not (Test-Path $dst)) {
        Write-Warning "overlay/$tree exists but upstream/$tree is not checked out (git submodule update --init)"
        continue
    }

    Get-ChildItem -Path $src -Recurse -File | ForEach-Object {
        $rel = $_.FullName.Substring($src.Length).TrimStart('\', '/')
        $target = Join-Path $dst $rel
        $targetDir = Split-Path $target -Parent
        if (-not (Test-Path $targetDir)) {
            if (-not $Check) { New-Item -ItemType Directory -Force -Path $targetDir | Out-Null }
        }
        if ($Check) {
            Write-Host "would copy  $tree/$rel"
            $script:changed++
        }
        else {
            Copy-Item -Force $_.FullName $target
            Write-Host "copied      $tree/$rel"
            $script:changed++
        }
    }
}

if ($changed -eq 0) { Write-Host 'nothing to do (no overlay/ files)' }
elseif ($Check) { Write-Host "$changed file(s) would be copied" }
else { Write-Host "$changed file(s) copied" }
