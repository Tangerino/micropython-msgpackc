#!/usr/bin/env bash
# Build MicroPython (the micropython/ submodule) with msgpackc for an ESP32
# family board, using the repo-local ESP-IDF (tools/setup-esp-idf.sh).
#
# Usage: tools/build-esp32.sh BOARD [VARIANT] [--test] [--natmod] [--without-msgpackc]
#   BOARD     a board of micropython/ports/esp32/boards, e.g. ESP32_GENERIC,
#             ESP32_GENERIC_S3, ESP32_GENERIC_C3, ESP32_GENERIC_P4
#   VARIANT   optional board variant, e.g. SPIRAM (ESP32_GENERIC) or
#             PRE_REV3 (ESP32_GENERIC_P4 with a chip older than revision 3)
#   --test    test/benchmark firmware (firmware/manifest_test.py): RAM
#             filesystem, flash data partitions never touched
#   --natmod  the test firmware without the module, which it imports from
#             msgpackc.mpy, the native module build (tools/build-natmod.sh),
#             put on its RAM filesystem
#   --without-msgpackc   same firmware without the module (size comparison)
#
# Output: build/esp32-<board>[-<variant>][-test|-natmod][-nomsgpackc]/firmware.bin
# (full image for address 0) and micropython.bin (application only).
#
# The esp32 port's Makefile is not used because its BUILD variable leaks into
# the nested mpy-cross build; this script runs the same idf.py command.
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BOARD="${1:?usage: $0 BOARD [VARIANT] [--test] [--natmod] [--without-msgpackc]}"
shift
VARIANT=""
TEST=0
NATMOD=0
WITH_MODULE=1
for arg in "$@"; do
    case "$arg" in
        --test) TEST=1 ;;
        --natmod) NATMOD=1; WITH_MODULE=0 ;;
        --without-msgpackc) WITH_MODULE=0 ;;
        -*) echo "unknown option: $arg" >&2; exit 2 ;;
        *) VARIANT="$arg" ;;
    esac
done

PORT_DIR="$ROOT/micropython/ports/esp32"
if [[ ! -d "$PORT_DIR/boards/$BOARD" ]]; then
    echo "unknown board: $BOARD (see micropython/ports/esp32/boards)" >&2
    exit 2
fi

name="$(echo "$BOARD" | tr 'A-Z_' 'a-z-')"
[[ -n "$VARIANT" ]] && name="$name-$(echo "$VARIANT" | tr 'A-Z_' 'a-z-')"
[[ $TEST == 1 ]] && name="$name-test"
if [[ $NATMOD == 1 ]]; then
    name="$name-natmod"
elif [[ $WITH_MODULE == 0 ]]; then
    name="$name-nomsgpackc"
fi
OUT="$ROOT/build/$name"

manifest="$ROOT/firmware/manifest.py"
[[ $TEST == 1 ]] && manifest="$ROOT/firmware/manifest_test.py"
[[ $NATMOD == 1 ]] && manifest="$ROOT/firmware/manifest_natmod.py"

# shellcheck source=esp-env.sh
source "$ROOT/tools/esp-env.sh"

# The component manager's check for newer component versions fails the build
# when a newer version, not the locked one, uses a Kconfig option that the
# locked one does not define: esp_hosted 3.1.0 on the ESP32-P4
# (espressif/idf-component-manager#119).
export IDF_COMPONENT_CHECK_NEW_VERSION=0

if [[ $NATMOD == 1 ]]; then
    # The chip's architecture: Xtensa (ESP32, S2, S3) or RISC-V (C3, C6, P4...).
    case "$BOARD" in
        *_C[0-9]* | *_H[0-9]* | *_P[0-9]*) arch=rv32imc ;;
        *) arch=xtensawin ;;
    esac
    "$ROOT/tools/build-natmod.sh" "$arch"
    mkdir -p "$ROOT/build/natmod/test-firmware"
    python3 -c 'import sys; print("DATA = %r" % open(sys.argv[1], "rb").read())' \
        "$ROOT/build/natmod/$arch/msgpackc.mpy" > "$ROOT/build/natmod/test-firmware/_msgpackc_mpy.py"
fi

make -C "$ROOT/micropython/mpy-cross" -j8 >/dev/null
if [[ ! -f "$ROOT/micropython/lib/berkeley-db-1.xx/README" ]]; then
    make -C "$PORT_DIR" BOARD="$BOARD" submodules
fi

flags=(-D MICROPY_BOARD="$BOARD" -D MICROPY_BOARD_DIR="$PORT_DIR/boards/$BOARD"
       -D MICROPY_FROZEN_MANIFEST="$manifest")
[[ -n "$VARIANT" ]] && flags+=(-D MICROPY_BOARD_VARIANT="$VARIANT")
if [[ $WITH_MODULE == 1 ]]; then
    flags+=(-D USER_C_MODULES="$ROOT/cmodules/micropython.cmake")
else
    flags+=(-D USER_C_MODULES=)
fi

echo ">> Building $BOARD${VARIANT:+ ($VARIANT)} into build/$name"
cd "$PORT_DIR"
idf.py "${flags[@]}" -B "$OUT" build
python3 makeimg.py "$OUT/sdkconfig" "$OUT/bootloader/bootloader.bin" \
    "$OUT/partition_table/partition-table.bin" "$OUT/micropython.bin" \
    "$OUT/firmware.bin" "$OUT/micropython.uf2"
echo ">> Done: build/$name/firmware.bin ($(wc -c < "$OUT/firmware.bin") bytes)"
