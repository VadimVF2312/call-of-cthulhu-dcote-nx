#!/usr/bin/env bash
# Fetches the SDK (XboxXBERecomp by TGP482, MIT) at the commit this port is made on and applies this port's changes.
#   tools/get_sdk.sh          makes sdk/ when it is not there
#   tools/get_sdk.sh --save   writes the changes made in sdk/ back to tools/sdk.patch
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
URL=https://github.com/TGP482/XboxXBERecomp.git
COMMIT=d5a476365ed64cd1033f8428cdd17adebbe7a7f8
PATCH="$ROOT/tools/sdk.patch"
SDK="$ROOT/sdk"

if [ "${1:-}" = --save ]; then
    # an index of its own, so that the checkout's stays as it is
    index="$(mktemp -u)"
    trap 'rm -f "$index"' EXIT
    export GIT_INDEX_FILE="$index"
    git -C "$SDK" read-tree "$COMMIT"
    git -C "$SDK" add -A
    git -C "$SDK" diff --cached --binary "$COMMIT" > "$PATCH"
    echo "wrote $PATCH"
    exit 0
fi
if [ -f "$SDK/cmake/XbeRecomp.cmake" ]; then exit 0; fi
if [ -e "$SDK" ]; then
    echo "error: $SDK is there but is not the SDK, move it away first" >&2
    exit 1
fi
part="$SDK.part"
rm -rf "$part"
git init -q "$part"
git -C "$part" config core.autocrlf false
git -C "$part" fetch -q --depth 1 "$URL" "$COMMIT"
git -C "$part" checkout -q FETCH_HEAD
git -C "$part" apply --whitespace=nowarn "$PATCH"
mv "$part" "$SDK"
echo "sdk/ is ready"
