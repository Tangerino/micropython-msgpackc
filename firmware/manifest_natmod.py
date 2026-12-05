# Test firmware for the native module (tools/build-esp32.sh BOARD --natmod):
# the test firmware of manifest_test.py without msgpackc. The module comes
# from msgpackc.mpy, which _boot.py writes to the RAM filesystem at every
# boot from a copy kept in the firmware as bytes (the build generates
# _msgpackc_mpy.py). It is then imported from the filesystem, as it would be
# on any firmware.

include("manifest_test_base.py")
module("_msgpackc_mpy.py", base_path="../build/natmod/test-firmware")
