# MicroPython qemu port for testing the native module (tools/test-qemu.sh):
# no msgpackc inside, which comes from msgpackc.mpy in the ROM filesystem.
# Peter Hinch's umsgpack is the reference of the differential test. (asyncio
# does not run on this port, so the ALoader test is skipped there.)
package("umsgpack", base_path="../third_party/micropython-msgpack")
