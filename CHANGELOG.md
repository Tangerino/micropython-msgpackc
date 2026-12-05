# Changelog

All notable changes to this project. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project
uses [Semantic Versioning](https://semver.org/).

## [Unreleased]

## [1.1.0] - 2026-12-05

- Native module: `msgpackc.mpy`, the same module as one file for a board
  whose firmware was built without it, such as the firmware from
  micropython.org. Built from the same source as the firmware module
  (`natmod/`, `tools/build-natmod.sh`) for `xtensawin` (ESP32, S2, S3),
  `rv32imc` (ESP32-C3, C6, P4), `armv6m` (RP2040), `armv7m`, `armv7emsp` and
  `armv7emdp` (Cortex-M), and for `x64` (unix port, for the tests). Each
  release has the files, installable with `mip`. Started from Matt
  Trentini's micropython-msgpackc-native, after a request by Jon Nordby.
- Tests of the native module: the host tests on the x86-64 unix port
  (`natmod` flavour), and the device tests on emulated ARM and RISC-V
  microcontrollers (`tools/test-qemu.sh`), both in CI.
  `tools/build-esp32.sh BOARD --natmod` builds a test firmware for boards.
- The fuzzer skips an iteration that runs out of memory instead of failing,
  so that it runs on small heaps.
- Tests: JSON corpora (JSONTestSuite and nativejson-benchmark) as round-trip
  data against msgpack-python, `tests/host/test_json_corpus.py`.

## [1.0.0] - 2026-10-18

First release.

- C module `msgpackc` for MicroPython v1.29: `dumps`, `dump`, `loads`,
  `load`, with umsgpack's options and exceptions and byte-identical output.
- `ext_serializable` decorator for user classes and built-in types,
  compatible with umsgpack's extension modules.
- `Unpacker`: incremental decoding with `feed()`, `next_raw()`, `reset()`
  and `max_buffer_size`.
- `ALoader` (Python, `python/msgpackc_aio.py`): asyncio decoding.
- `umsgpack` compatibility package (`python/umsgpack/`).
- Nesting limited to 32 levels (`MSGPACKC_MAX_DEPTH`).
- Build, flash, test and benchmark tooling for the unix port and ESP32
  boards, with a repo-local ESP-IDF v5.5.2.
- Ready-made firmware in each GitHub release, built by CI
  (`.github/workflows/release.yml`).
