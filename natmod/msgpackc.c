// msgpackc as a native module: the whole module as one translation unit.
//
// One object file also keeps clear of a fault in tools/mpy_ld.py on Xtensa
// (MicroPython issue #19276): the GOT entry of a literal that points into a
// section is named "<section>+<offset>", without the object file, so two
// object files that each reference, say, ".data.rel.ro+0x0" share one entry
// and one of them reads the other's data.
#define MSGPACKC_NATMOD (1)

#include "msgpackc_native.c"
#include "../cmodules/msgpackc/modmsgpackc.c"
