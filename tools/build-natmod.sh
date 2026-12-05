#!/usr/bin/env bash
# Build msgpackc as a native module: an .mpy file that a firmware built
# without the module imports from its filesystem (see natmod/).
#
# Usage: tools/build-natmod.sh ARCH...
#   x64        MicroPython unix port on x86-64 (used by the host tests)
#   armv6m     Cortex-M0/M0+: RP2040 (Raspberry Pi Pico)
#   armv7m     Cortex-M3
#   armv7emsp  Cortex-M4F: STM32F4, L4... (firmware with single precision floats)
#   armv7emdp  Cortex-M7 with a double precision FPU: STM32F7, H7... (firmware
#              with double precision floats)
#   xtensawin  ESP32, ESP32-S2, ESP32-S3
#   rv32imc    ESP32-C3, ESP32-C6, ESP32-P4
#   all        every architecture except x64
#
# Output: build/natmod/<arch>/msgpackc.mpy
#
# Needs the GCC of the architecture in PATH: arm-none-eabi-gcc,
# xtensa-esp32-elf-gcc and riscv32-esp-elf-gcc (the last two come with
# ESP-IDF: source tools/esp-env.sh), and the Python packages pyelftools and
# ar (installed by `make setup`).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
[[ $# -gt 0 ]] || { sed -n '2,21p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//' >&2; exit 2; }
archs=("$@")
[[ "${archs[*]}" == all ]] && archs=(armv6m armv7m armv7emsp armv7emdp xtensawin rv32imc)

# mpy_ld.py needs pyelftools and ar: the project's virtualenv has them.
python=python3
if [[ -x "$ROOT/.venv/bin/python" ]] && "$ROOT/.venv/bin/python" -c 'import elftools, ar' 2>/dev/null; then
    python="$ROOT/.venv/bin/python"
fi
"$python" -c 'import elftools, ar' 2>/dev/null || {
    echo "the Python packages pyelftools and ar are needed (make setup)" >&2
    exit 2
}

make -C "$ROOT/micropython/mpy-cross" -j8 >/dev/null

for arch in "${archs[@]}"; do
    cross=()
    case "$arch" in
        x64)
            if [[ "$(uname -s)-$(uname -m)" != Linux-x86_64 ]]; then
                echo "x64 builds on x86-64 Linux only (tools/docker-ci.sh natmod does it from anywhere)" >&2
                exit 2
            fi
            ;;
        armv6m | armv7m | armv7emsp | armv7emdp) ;;
        xtensawin) ;;
        # dynruntime.mk expects riscv64-unknown-elf-: the ESP32 chips have their own.
        rv32imc) command -v riscv32-esp-elf-gcc >/dev/null && cross=(CROSS=riscv32-esp-elf-) ;;
        *) echo "unknown architecture: $arch" >&2; exit 2 ;;
    esac
    out="$ROOT/build/natmod/$arch"
    mkdir -p "$out"
    # dynruntime.mk writes the result and its library cache where it runs.
    rm -f "$ROOT/natmod/msgpackc.mpy"
    make -C "$ROOT/natmod" ARCH="$arch" MPY_DIR="$ROOT/micropython" BUILD="$out/obj" \
        PYTHON="$python" "${cross[@]}"
    mv "$ROOT/natmod/msgpackc.mpy" "$out/msgpackc.mpy"
    rm -rf "$ROOT/natmod/.mpy_ld_cache-$arch"
    echo ">> build/natmod/$arch/msgpackc.mpy ($(wc -c < "$out/msgpackc.mpy" | tr -d ' ') bytes)"
done
