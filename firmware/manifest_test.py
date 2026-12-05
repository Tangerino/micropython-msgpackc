# Test and benchmark firmware for msgpackc. It differs from manifest.py in:
#
#  - _boot.py mounts a small RAM filesystem at "/" instead of the flash
#    filesystem. The firmware never reads or writes the flash data partitions,
#    so it can be tried on a board whose flash holds another application:
#    that application's files stay intact and its boot.py/main.py do not run.
#  - Peter Hinch's umsgpack is frozen in, as the reference for the
#    differential tests and the benchmarks.
#
# Only for testing: a normal application wants manifest.py.

include("manifest_test_base.py")
module("msgpackc_aio.py", base_path="../python")
