#!/usr/bin/env bash
# Name a native module build for a GitHub release, and write the package
# description that lets mip install it as msgpackc.mpy:
#   mpremote mip install https://github.com/Tangerino/micropython-msgpackc/releases/latest/download/msgpackc-<arch>.json
#
# Usage: tools/package-natmod.sh ARCH VERSION OUTDIR
# Reads build/natmod/ARCH/msgpackc.mpy (tools/build-natmod.sh); writes
# OUTDIR/msgpackc-ARCH.mpy and OUTDIR/msgpackc-ARCH.json.
# Used by .github/workflows/release.yml; tools/release-notes.sh lists the
# same file names.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ARCH="${1:?usage: $0 ARCH VERSION OUTDIR}"
VERSION="${2:?usage: $0 ARCH VERSION OUTDIR}"
OUT="${3:?usage: $0 ARCH VERSION OUTDIR}"

mkdir -p "$OUT"
cp "$ROOT/build/natmod/$ARCH/msgpackc.mpy" "$OUT/msgpackc-$ARCH.mpy"
cat > "$OUT/msgpackc-$ARCH.json" <<JSON
{
  "urls": [
    ["msgpackc.mpy", "https://github.com/Tangerino/micropython-msgpackc/releases/download/v$VERSION/msgpackc-$ARCH.mpy"]
  ],
  "version": "$VERSION"
}
JSON
echo ">> $OUT/msgpackc-$ARCH.mpy, $OUT/msgpackc-$ARCH.json"
