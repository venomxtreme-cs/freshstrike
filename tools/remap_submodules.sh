#!/usr/bin/env bash
# tools/remap_submodules.sh - POSIX twin of remap_submodules.ps1
#
# Run once after:  git submodule update --init --recursive
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
NEXTCLIENT_URL="https://github.com/venomxtreme-cs/NextClient.git"
SDK_URL="https://github.com/venomxtreme-cs/ncl-hl1-source-sdk.git"

echo "repo: $ROOT"

git -C "$ROOT" config "submodule.upstream/NextClient.url" "$NEXTCLIENT_URL"
echo "upstream/NextClient      -> $NEXTCLIENT_URL"

if [ -e "$ROOT/upstream/NextClient/.git" ]; then
    git -C "$ROOT/upstream/NextClient" config "submodule.dep/ncl-hl1-source-sdk.url" "$SDK_URL"
    echo "dep/ncl-hl1-source-sdk   -> $SDK_URL"
else
    echo "upstream/NextClient is not checked out yet; run:"
    echo "  git submodule update --init --recursive"
    echo "then run this script again."
fi

git -C "$ROOT" submodule sync --recursive

echo
echo "current pins:"
git -C "$ROOT" submodule status --recursive || true
