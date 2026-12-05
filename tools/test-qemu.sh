#!/usr/bin/env bash
# Test the native module (natmod/) on an emulated microcontroller: the
# MicroPython qemu port, built without msgpackc, imports msgpackc.mpy from a
# ROM filesystem and runs the tests that tools/test-device.sh runs on a board.
#
# Usage: tools/test-qemu.sh ARCH [--quick]
#   armv6m, armv7m   Cortex-M3 (mps2-an385), single precision soft floats
#   armv7emsp        Cortex-M7 (mps2-an500), single precision floats
#   armv7emdp        Cortex-M7 (mps2-an500), double precision floats
#   rv32imc          RISC-V 32 (virt), single precision soft floats
#
# Needs qemu-system-arm or qemu-system-riscv32, arm-none-eabi-gcc or
# riscv64-unknown-elf-gcc (with picolibc), GNU make 3.82 or newer, and the
# project's virtualenv (make setup). On Ubuntu:
#   apt install qemu-system-arm qemu-system-misc gcc-arm-none-eabi \
#       libnewlib-arm-none-eabi gcc-riscv64-unknown-elf picolibc-riscv64-unknown-elf
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ARCH="${1:?usage: $0 ARCH [--quick]}"
QUICK=0
[[ "${2:-}" == "--quick" ]] && QUICK=1

PY="$ROOT/.venv/bin/python"
MPREMOTE="$ROOT/.venv/bin/mpremote"
[[ -x "$PY" ]] || { PY=python3; MPREMOTE=mpremote; }

board_args=()
case "$ARCH" in
    armv6m | armv7m) board=MPS2_AN385 ;;
    armv7emsp) board=MPS2_AN500; board_args=(MICROPY_FLOAT_IMPL=float) ;;
    armv7emdp) board=MPS2_AN500 ;;
    rv32imc) board=VIRT_RV32 ;;
    *) echo "no emulated board for architecture: $ARCH" >&2; exit 2 ;;
esac
OUT="$ROOT/build/qemu-$ARCH"
PORT="$ROOT/micropython/ports/qemu"
# The tests need more than the port's 140 KiB heap.
make_args=(-C "$PORT" BOARD="$board" BUILD="$OUT" "${board_args[@]}" MICROPY_HEAP_SIZE=1048576
    FROZEN_MANIFEST="$ROOT/firmware/manifest_qemu.py" QEMU_ROMFS_IMG0="$OUT/romfs.img")

step() { echo; echo "== $*"; }

step "msgpackc.mpy for $ARCH"
"$ROOT/tools/build-natmod.sh" "$ARCH"

step "MicroPython qemu port for $board"
[[ -f "$ROOT/micropython/lib/micropython-lib/README.md" ]] || make -C "$PORT" submodules
make "${make_args[@]}" -j8 >"$OUT.log" 2>&1 || { tail -30 "$OUT.log"; exit 1; }
rm -rf "$OUT/romfs"
mkdir -p "$OUT/romfs"
cp "$ROOT/build/natmod/$ARCH/msgpackc.mpy" "$OUT/romfs/"
"$MPREMOTE" romfs -o "$OUT/romfs.img" build "$OUT/romfs" >/dev/null

# The emulator command, with the options the port's Makefile gives it.
qemu="$(make "${make_args[@]}" --no-print-directory \
    --eval 'print-qemu: ; @echo $(QEMU_SYSTEM) $(QEMU_ARGS) -serial pty' print-qemu | tail -1)"
device="execpty:$qemu -kernel $OUT/firmware.elf"
rc=0

# Run a script, preceded by a line of Python, and print the last line it writes.
run() {
    local script
    script="$(mktemp -t msgpackc-qemu.XXXXXX)"
    { echo "$1"; cat "$2"; } > "$script"
    "$PY" "$ROOT/micropython/tools/pyboard.py" -d "$device" "$script" 2>&1 |
        tr -d '\r' | grep -v '^Warning: Comparison' | tail -1
    rm -f "$script"
}

step "run-tests.py suite"
mkdir -p "$OUT/results"
(cd "$ROOT/micropython/tests" &&
    "$PY" run-tests.py -t "$device" -r "$OUT/results" "$ROOT"/tests/mp/*.py) || rc=1

step "differential test against umsgpack"
seeds="1 2 3"
[[ $QUICK == 1 ]] && seeds="1"
for seed in $seeds; do
    out="$(run "import sys; sys.argv[:] = ['', 'quick', 'seed=$seed']" "$ROOT/tests/diff/diff_umsgpack.py")"
    echo "seed $seed: $out"
    [[ "$out" == RESULT:\ OK* ]] || rc=1
done

step "msgpack-test-suite conformance"
suite="$("$PY" -c 'import sys; print("SUITE_JSON = %r" % open(sys.argv[1], encoding="utf-8").read())' \
    "$ROOT/third_party/msgpack-test-suite/dist/msgpack-test-suite.json")"
out="$(run "$suite" "$ROOT/tests/conformance/conformance.py")"
echo "$out"
[[ "$out" == RESULT:\ OK* ]] || rc=1

step "fuzzer"
iterations=5000
[[ $QUICK == 1 ]] && iterations=1000
out="$(run "import sys; sys.argv[:] = ['', 'iterations=$iterations']" "$ROOT/tests/fuzz/fuzz_msgpackc.py")"
echo "$out"
[[ "$out" == RESULT:\ OK* ]] || rc=1

echo
[[ $rc == 0 ]] && echo "ALL QEMU TESTS PASSED for $ARCH" || echo "SOME QEMU TESTS FAILED for $ARCH"
exit $rc
