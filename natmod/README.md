# msgpackc as a native module

`msgpackc.mpy` is the same module, built as a
[native module](https://docs.micropython.org/en/latest/develop/natmod.html):
one file that you copy to the board's filesystem. The firmware does not have
to be built with msgpackc; the release firmware from micropython.org is enough.

## Which file

Each [release](https://github.com/Tangerino/micropython-msgpackc/releases/latest)
has one file per architecture. They need MicroPython v1.29 (`.mpy` version
6.3): another version refuses the file at import with
`ValueError: incompatible .mpy file`, and needs a
[build](#build-it) against its own sources, or the firmware build.

| Your board | File |
|---|---|
| ESP32, ESP32-S2, ESP32-S3 | `msgpackc-xtensawin.mpy` |
| ESP32-C3, ESP32-C6, ESP32-P4 | `msgpackc-rv32imc.mpy` |
| Raspberry Pi Pico and other RP2040 boards, other Cortex-M0/M0+ | `msgpackc-armv6m.mpy` |
| Cortex-M3 | `msgpackc-armv7m.mpy` |
| Cortex-M4 and M7 boards whose firmware has single precision floats: STM32F4, STM32L4, Pico 2... | `msgpackc-armv7emsp.mpy` |
| Cortex-M7 boards whose firmware has double precision floats: STM32F7, STM32H7... | `msgpackc-armv7emdp.mpy` |

The two Cortex-M4/M7 files differ in the float format of the firmware, not in
the chip. `print(1 / 3)` on the board tells which one it has: about 8 digits
(`0.33333334`) is single precision, 16 digits (`0.3333333333333333`) is
double. The module checks this when it is imported and raises `ValueError` if
the file is the wrong one.

Not sure which file? This command asks the board, and prints the architecture
to use in the file name:

```bash
mpremote exec "import sys; a = sys.implementation._mpy >> 10 & 15; print(('armv7emdp' if a == 8 else None) if 1 + 1e-10 > 1 else {4: 'armv6m', 5: 'armv7m', 6: 'armv7m', 7: 'armv7emsp', 8: 'armv7emsp', 10: 'xtensawin', 11: 'rv32imc'}.get(a))"
```

`None` means that no file of the release fits: an ESP8266 (`xtensa`), a
64-bit or x86 port, or a firmware with double precision floats on anything
but a Cortex-M7 with a double precision FPU. There, msgpackc has to be
[built into the firmware](../docs/INSTALL.md#6-add-msgpackc-to-your-own-micropython-build).

A file that is not for the board does no harm: `import msgpackc` raises
`ValueError`, and installing the right file replaces it.

## Install

With [mpremote](https://docs.micropython.org/en/latest/reference/mpremote.html),
from your computer (replace `xtensawin` with your architecture):

```bash
mpremote mip install https://github.com/Tangerino/micropython-msgpackc/releases/latest/download/msgpackc-xtensawin.json
```

Or download the `.mpy` file from the release and copy it under the name
`msgpackc.mpy`:

```bash
mpremote cp msgpackc-xtensawin.mpy :msgpackc.mpy
```

A board with a network connection can install it by itself:

```python
import mip
mip.install("https://github.com/Tangerino/micropython-msgpackc/releases/latest/download/msgpackc-xtensawin.json")
```

Then `import msgpackc` as usual. `msgpackc.ALoader` is part of the same file.

## What is different from the firmware build

The API, the output and the exceptions are the same: both builds come from
[`../cmodules/msgpackc/modmsgpackc.c`](../cmodules/msgpackc/modmsgpackc.c) and
run the same tests. A native module reaches the firmware only through a fixed
table of functions, which costs some speed and one safeguard:

- Decoding strings is slower: the only way to create a `str` looks every
  string up among the interned ones.
- Decoding a map does two lookups per key instead of one.
- On 32-bit chips, packing ints of 2**30 and above (timestamps, for example)
  goes through Python-level shifts.
- `dumps` copies its output once more.
- The firmware's C stack check cannot be reached. The nesting limit of 32
  levels (`MSGPACKC_MAX_DEPTH`) still applies.
- The code is loaded into RAM: 11 to 15 KiB, depending on the architecture.

On an ESP32-P4, twenty telemetry records take 0.8 ms to pack and 1.5 ms to
unpack with the native module, against 0.3 ms and 0.8 ms with the firmware
build: 38 and 14 times faster than umsgpack, instead of 76 and 22. The
figures of every payload are in
[docs/BENCHMARKS.md](../docs/BENCHMARKS.md#esp32-p4-native-module). When you
build your own firmware anyway, the firmware build is the better one.

## Build it

```bash
make setup                          # once: submodules, Python tools, mpy-cross
tools/build-natmod.sh armv6m        # -> build/natmod/armv6m/msgpackc.mpy
tools/build-natmod.sh all
```

The compiler of the architecture must be in `PATH`: `arm-none-eabi-gcc` for
the ARM ones, and the ESP-IDF toolchains (`source tools/esp-env.sh`) for
`xtensawin` and `rv32imc`; `rv32imc` also builds with `riscv64-unknown-elf-gcc`
and picolibc.

Files here:

- `msgpackc.c`: the translation unit, which includes the two below.
- `msgpackc_native.h`, `msgpackc_native.c`: the firmware functions and types
  the module uses that a native module cannot call, written on top of the ones
  it can.
- `native_fconv.h`: float/double conversions on integers, for RISC-V, where
  libgcc cannot be linked in. `test_fconv.c` checks them on the host.
- `Makefile`: for MicroPython's `py/dynruntime.mk`.

## Tests

The native module runs the tests of the firmware build
([docs/TESTING.md](../docs/TESTING.md)):

- `tools/build-unix.sh natmod` and `MSGPACKC_FLAVOURS=natmod pytest`: every
  host test, on the x86-64 unix port importing `msgpackc.mpy` (x86-64 Linux;
  `tools/docker-ci.sh natmod` elsewhere).
- `tools/test-qemu.sh ARCH`: the device tests (suite, differential test
  against umsgpack, conformance, fuzzer) on MicroPython's qemu port, for
  `armv6m`, `armv7m`, `armv7emsp`, `armv7emdp` and `rv32imc`.
- `tools/build-esp32.sh BOARD --natmod`, then `tools/flash-app.sh` and
  `tools/test-device.sh`: the device tests on an ESP32 board, see
  [docs/HARDWARE_TESTING.md](../docs/HARDWARE_TESTING.md).

The first two run in CI on every push. Where each file of version 1.1.0 ran:

| File | Tested on |
|---|---|
| `x64` (not in the releases) | unix port on x86-64 Linux: all the host tests |
| `armv6m`, `armv7m` | emulated Cortex-M3 (qemu mps2-an385, soft floats) |
| `armv7emsp`, `armv7emdp` | emulated Cortex-M7 (qemu mps2-an500), with single and double precision firmware |
| `rv32imc` | emulated RISC-V 32 (qemu virt, the float ABI of the ESP32-C3 and C6), and an ESP32-P4 board |
| `xtensawin` | an ESP32 board (ESP32-PICO-V3-02); MicroPython has no emulated Xtensa board, so CI only builds this file |

The release itself was checked on an ESP32 running the v1.29.0 firmware
from micropython.org: the `mip` command above installed
`msgpackc-xtensawin.mpy` of release 1.1.0, and the example of the main
README ran with the output shown there.

Before the two builds shared one source, the native port passed the device
tests on four boards: ESP32 (ESP32-PICO-V3-02), ESP32-P4, Raspberry Pi Pico
and STM32L496G-DISCO, the last two running the firmware from micropython.org.
That code is not the code of 1.1.0, so of those results only the ESP32 and
ESP32-P4 ones, repeated with 1.1.0, are claimed here.

## Credits

The native build started as
[micropython-msgpackc-native](https://github.com/mattytrentini/micropython-msgpackc-native)
by Matt Trentini, a port of msgpackc 1.0.0 to the native module API for the
unix port, after Jon Nordby asked for a module that needs no firmware build.
The adapters in `msgpackc_native.c` come from it.
