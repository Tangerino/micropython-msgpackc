// Conversions between the IEEE 754 single and double formats on their bit
// patterns, with integer arithmetic only. Used where libgcc's soft-float
// conversions cannot be linked into a native module (RISC-V, see
// msgpackc_native.c). No dependency on MicroPython: test_fconv.c checks
// them against the host's own conversions.
#ifndef MSGPACKC_NATIVE_FCONV_H
#define MSGPACKC_NATIVE_FCONV_H

#include <stdint.h>

// Exact.
static inline uint64_t native_f32_to_f64_bits(uint32_t b) {
    uint64_t sign = (uint64_t)(b >> 31) << 63;
    uint32_t exp = (b >> 23) & 0xff;
    uint32_t man = b & 0x7fffff;
    if (exp == 0xff) {
        // Infinity or NaN: the payload keeps its position below the point.
        return sign | 0x7ff0000000000000ULL | ((uint64_t)man << 29);
    }
    if (exp == 0) {
        if (man == 0) {
            return sign;
        }
        // Subnormal: man * 2**-149. Every such value is normal as a double.
        exp = 1;
        do {
            man <<= 1;
            --exp;
        } while (!(man & 0x800000));
        man &= 0x7fffff;
        return sign | ((uint64_t)(exp + 1023 - 127) << 52) | ((uint64_t)man << 29);
    }
    return sign | ((uint64_t)(exp + 1023 - 127) << 52) | ((uint64_t)man << 29);
}

// Rounds to nearest, ties to even, like a cast in the default rounding mode.
static inline uint32_t native_f64_to_f32_bits(uint64_t b) {
    uint32_t sign = (uint32_t)(b >> 63) << 31;
    int exp = (int)((b >> 52) & 0x7ff);
    uint64_t man = b & 0xfffffffffffffULL;
    if (exp == 0x7ff) {
        if (man == 0) {
            return sign | 0x7f800000u;
        }
        return sign | 0x7fc00000u | (uint32_t)(man >> 29); // quiet NaN
    }
    if (exp == 0) {
        // Zero, or a subnormal double: far below half of the smallest single.
        return sign;
    }
    uint64_t sig = man | (1ULL << 52); // 53 bits, the value is sig * 2**(exp - 1075)
    int e = exp - 1023 + 127; // exponent field of the single, if it is normal
    if (e >= 0xff) {
        return sign | 0x7f800000u;
    }
    int shift = 29; // 53 significant bits down to 24
    if (e <= 0) {
        shift += 1 - e; // subnormal result: fewer bits are kept
        if (shift > 54) {
            return sign; // below half of the smallest subnormal
        }
    }
    uint32_t q = (uint32_t)(sig >> shift);
    uint64_t rem = sig & ((1ULL << shift) - 1);
    uint64_t half = 1ULL << (shift - 1);
    if (rem > half || (rem == half && (q & 1))) {
        ++q;
    }
    if (e <= 0) {
        // A carry into bit 23 gives the smallest normal number by itself.
        return sign | q;
    }
    // q includes the implicit bit; a carry into bit 24 moves to the exponent
    // and may reach the infinity pattern, as it should.
    return sign | (((uint32_t)e << 23) + (q - 0x800000u));
}

#endif // MSGPACKC_NATIVE_FCONV_H
