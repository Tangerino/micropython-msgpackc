# What the two test firmwares (manifest_test.py, manifest_natmod.py) share.

# The port's manifest (ports/esp32/boards/manifest.py), minus its _boot.py.
freeze(
    "$(PORT_DIR)/modules", ("apa106.py", "espnow.py", "flashbdev.py", "inisetup.py", "machine.py")
)
include("$(MPY_DIR)/extmod/asyncio")
require("bundle-networking")
require("aioespnow")
require("dht")
require("ds18x20")
require("neopixel")
require("onewire")
require("umqtt.robust")
require("umqtt.simple")
require("upysh")


module("_boot.py", base_path="testboot")
package("umsgpack", base_path="../third_party/micropython-msgpack")
