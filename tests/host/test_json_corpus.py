"""JSON corpora as MessagePack data. The documents that JSON parsers are tested
with (awkward strings, numbers at the limits, odd structures) and large real
files are parsed by CPython, packed by msgpack-python, and must then survive
msgpackc: unpacked and packed again on MicroPython, they give the same object
and, where the order of map keys cannot differ, the same bytes.

Only documents are used, not JSON syntax errors: those test a text parser,
which msgpackc does not have."""

import json
import math
import struct

import msgpack
import pytest

from conftest import ROOT, run_mp
from test_interop import read_records, same, write_records

MAX_DEPTH = 32  # MSGPACKC_MAX_DEPTH
ERROR = b"\xc1"  # never the first byte of MessagePack data: marks an exception

THIRD_PARTY = ROOT / "third_party"
CORPORA = {
    # "Parsing JSON is a Minefield": y_ must be accepted by any parser, i_ may
    # be. The n_ files (must be rejected) are not in the repository.
    "JSONTestSuite": (THIRD_PARTY / "JSONTestSuite/test_parsing", ["y_*.json", "i_*.json"]),
    # Real files (tweets, GeoJSON coordinates, a catalogue), number round-trip
    # cases and the valid documents of json.org's JSON_checker.
    "nativejson-benchmark": (
        THIRD_PARTY / "nativejson-benchmark/data",
        ["*.json", "roundtrip/*.json", "jsonchecker/pass*.json"],
    ),
}

SCRIPT = """
import sys
import msgpackc
with open(sys.argv[1], "rb") as f, open(sys.argv[2], "wb") as out:
    while True:
        n = f.read(4)
        if not n:
            break
        raw = f.read(int.from_bytes(n, "big"))
        try:
            data = msgpackc.dumps(msgpackc.loads(raw))
        except Exception as e:
            data = b"\\xc1" + type(e).__name__.encode()
        out.write(len(data).to_bytes(4, "big"))
        out.write(data)
"""


def load_corpus(name):
    """[(file name, object, MessagePack bytes)] of the documents that CPython
    and msgpack-python accept, and the names of the others."""
    base, patterns = CORPORA[name]
    if not base.is_dir():
        pytest.skip(f"{base.relative_to(ROOT)} is missing: run `make setup`")
    cases, unusable = [], []
    for path in sorted(p for pattern in patterns for p in base.glob(pattern)):
        try:
            obj = json.loads(path.read_bytes())
            packed = msgpack.packb(obj, use_bin_type=True)
        except (ValueError, OverflowError):
            # Not UTF-8, a lone surrogate, or an int that does not fit 64 bits.
            unusable.append(path.name)
            continue
        cases.append((path.name, obj, packed))
    return cases, unusable


def depth(obj):
    if isinstance(obj, list):
        return 1 + max(map(depth, obj), default=0)
    if isinstance(obj, dict):
        return 1 + max(map(depth, obj.values()), default=0)
    return 0


def to_single(obj):
    """obj as a build with single precision floats reads it."""
    if isinstance(obj, float):
        try:
            return struct.unpack(">f", struct.pack(">f", obj))[0]
        except OverflowError:
            return math.copysign(math.inf, obj)
    if isinstance(obj, list):
        return [to_single(x) for x in obj]
    if isinstance(obj, dict):
        return {k: to_single(v) for k, v in obj.items()}
    return obj


def key_order_is_fixed(obj):
    """No map with more than one key: msgpackc does not keep their order."""
    if isinstance(obj, list):
        return all(map(key_order_is_fixed, obj))
    if isinstance(obj, dict):
        return len(obj) <= 1 and all(map(key_order_is_fixed, obj.values()))
    return True


def test_every_valid_document_is_used():
    cases, unusable = load_corpus("JSONTestSuite")
    assert not [name for name in unusable if name.startswith("y_")]
    assert sum(name.startswith("y_") for name, _, _ in cases) >= 95


@pytest.mark.parametrize("corpus", sorted(CORPORA))
def test_json_corpus_round_trip(flavour, corpus, tmp_path):
    single = flavour == "float32"
    cases, _ = load_corpus(corpus)
    assert cases
    src = tmp_path / "in.bin"
    dst = tmp_path / "out.bin"
    write_records(src, [packed for _, _, packed in cases])
    script = tmp_path / "corpus.py"
    script.write_text(SCRIPT)
    run_mp(flavour, script, src, dst)
    back = read_records(dst)
    assert len(back) == len(cases)

    failures = []
    for (name, obj, _), data in zip(cases, back):
        if depth(obj) > MAX_DEPTH:
            if data != ERROR + b"RuntimeError":
                failures.append(f"{name}: nesting beyond the limit was not refused")
            continue
        if data.startswith(ERROR):
            failures.append(f"{name}: {data[1:].decode()}")
            continue
        want = to_single(obj) if single else obj
        if not same(msgpack.unpackb(data, raw=False, strict_map_key=False), want):
            failures.append(f"{name}: different object")
        elif key_order_is_fixed(want) and data != msgpack.packb(
            want, use_bin_type=True, use_single_float=single
        ):
            failures.append(f"{name}: different encoding")
    assert not failures, "\n".join(failures)
