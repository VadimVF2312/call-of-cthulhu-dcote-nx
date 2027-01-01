#!/usr/bin/env bash
# Packages the built Switch NRO and publishes a GitHub release.
#
#   tools/release_nro.sh <tag> [--notes-file FILE] [--notes TEXT] [--title TITLE]
#                        [--nro PATH] [--draft] [--prerelease] [--dry-run]
#
# Requires: gh (GitHub CLI) authenticated, python3, and a built NRO
# (build with ./build_nro.sh).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

TAG="" TITLE="" NOTES="" NOTES_FILE="" NRO="" DRAFT=0 PRERELEASE=0 DRY_RUN=0
usage() {
    sed -n '2,10s/^# \{0,1\}//p' "$0"
    exit "${1:-0}"
}

while [ $# -gt 0 ]; do
    case "$1" in
        -h|--help) usage 0 ;;
        --notes-file) NOTES_FILE="${2:?--notes-file needs a path}"; shift 2 ;;
        --notes) NOTES="${2:?--notes needs text}"; shift 2 ;;
        --title) TITLE="${2:?--title needs text}"; shift 2 ;;
        --nro) NRO="${2:?--nro needs a path}"; shift 2 ;;
        --draft) DRAFT=1; shift ;;
        --prerelease) PRERELEASE=1; shift ;;
        --dry-run) DRY_RUN=1; shift ;;
        --*) echo "error: unknown option $1" >&2; usage 1 ;;
        *)
            if [ -z "$TAG" ]; then TAG="$1"; shift
            else echo "error: unexpected argument $1" >&2; usage 1; fi
            ;;
    esac
done

[ -n "$TAG" ] || { echo "error: tag is required" >&2; usage 1; }

NRO="${NRO:-$ROOT/switch_sd/switch/callofcthulhu/callofcthulhu.nro}"
[ -f "$NRO" ] || { echo "error: NRO not found: $NRO" >&2; echo "Build it first with ./build_nro.sh <game>" >&2; exit 1; }

command -v gh >/dev/null || { echo "error: gh (GitHub CLI) not found in PATH" >&2; exit 1; }
command -v python3 >/dev/null || { echo "error: python3 not found in PATH" >&2; exit 1; }

TITLE="${TITLE:-Call of Cthulhu: DCotE NX $TAG}"
OUT_DIR="$ROOT/out/release"
mkdir -p "$OUT_DIR"

ZIP_NAME="CallOfCthulhu-NX-$TAG-switch.zip"
ZIP_PATH="$OUT_DIR/$ZIP_NAME"
NRO_ASSET_NAME="callofcthulhu-$TAG.nro"
NRO_ASSET_PATH="$OUT_DIR/$NRO_ASSET_NAME"

rm -f "$ZIP_PATH"
python3 - "$NRO" "$ZIP_PATH" <<'PY'
import sys, zipfile
nro, out = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(out, 'w', compression=zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    z.write(nro, 'switch/callofcthulhu/callofcthulhu.nro')
    z.writestr(zipfile.ZipInfo('switch/callofcthulhu/game/'), '')
PY
cp -f "$NRO" "$NRO_ASSET_PATH"

NRO_SIZE=$(python3 -c "import os; print('%.2f MB' % (os.path.getsize('$NRO')/1048576))")
ZIP_SIZE=$(python3 -c "import os; print('%.2f MB' % (os.path.getsize('$ZIP_PATH')/1048576))")

echo "NRO:     $NRO ($NRO_SIZE)"
echo "Package: $ZIP_PATH ($ZIP_SIZE)"
echo "Asset:   $NRO_ASSET_PATH"
echo "Tag:     $TAG"
echo "Title:   $TITLE"

REPO=""
REPO_URL="$(git remote get-url origin 2>/dev/null || true)"
if [ -n "$REPO_URL" ]; then
    REPO="$REPO_URL"
fi

ARGS=(release create "$TAG" "$ZIP_PATH" "$NRO_ASSET_PATH" --title "$TITLE")
[ "$DRAFT" = 1 ] && ARGS+=(--draft)
[ "$PRERELEASE" = 1 ] && ARGS+=(--prerelease)
if [ -n "$NOTES_FILE" ]; then
    ARGS+=(--notes-file "$NOTES_FILE")
elif [ -n "$NOTES" ]; then
    ARGS+=(--notes "$NOTES")
else
    ARGS+=(--generate-notes)
fi
[ -n "$REPO" ] && ARGS+=(--repo "$REPO")

if [ "$DRY_RUN" = 1 ]; then
    echo
    echo "Dry run. Would run:"
    printf 'gh'
    printf ' %q' "${ARGS[@]}"
    printf '\n'
    exit 0
fi

echo
echo "Creating GitHub release..."
gh "${ARGS[@]}"
echo "Done."
