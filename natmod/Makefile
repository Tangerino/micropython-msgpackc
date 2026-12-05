# msgpackc as a native module: msgpackc.mpy, loaded from the filesystem by a
# firmware that was built without the module. Usually run through
# tools/build-natmod.sh, which also picks the compiler of each architecture.
#
#   make ARCH=x64 MPY_DIR=../micropython
#
# ARCH is one of x64, armv6m, armv7m, armv7emsp, armv7emdp, xtensawin, rv32imc
# (see py/dynruntime.mk). Needs that architecture's GCC, plus the Python packages
# pyelftools and ar.

MPY_DIR ?= ../micropython
ARCH ?= x64
MOD = msgpackc

# The C module (msgpackc.c includes its sources) and ALoader, which becomes
# part of the same .mpy file.
SRC = msgpackc.c msgpackc_aio.py
vpath %.py ../python

ifeq ($(ARCH),xtensawin)
# The ESP32 firmware uses the setjmp NLR: nlr_buf_t must have the same layout.
CFLAGS_EXTRA += -DMICROPY_NLR_SETJMP=1
# 64-bit integer and double helpers come from libgcc on 32-bit targets.
LINK_RUNTIME = 1
endif

ifeq ($(ARCH),$(filter $(ARCH),armv6m armv7m armv7emsp armv7emdp))
LINK_RUNTIME = 1
endif

ifeq ($(ARCH),rv32imc)
# ESP32-C3/C6/P4: their firmware has single precision floats. Nothing is
# linked from libgcc: its soft-float conversions need a relocation mpy_ld does
# not handle. The few helpers needed are in msgpackc_native.c.
MICROPY_FLOAT_IMPL = float
endif

include $(MPY_DIR)/py/dynruntime.mk

# The qstrs are collected from the text of the sources, which msgpackc.c only
# includes.
MODULE_SRC = msgpackc_native.c msgpackc_native.h native_fconv.h ../cmodules/msgpackc/modmsgpackc.c
$(CONFIG_H): $(MODULE_SRC)
$(SRC_O): $(MODULE_SRC)
