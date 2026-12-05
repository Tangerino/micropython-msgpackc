// Host check of native_fconv.h against the compiler's own conversions:
//   cc -O2 -o /tmp/test_fconv natmod/test_fconv.c && /tmp/test_fconv
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "native_fconv.h"

static uint64_t rng = 0x9e3779b97f4a7c15ULL;
static uint64_t next(void) {
    rng ^= rng << 13;
    rng ^= rng >> 7;
    rng ^= rng << 17;
    return rng;
}

static int bad;

static void check64(uint64_t b) {
    double d;
    memcpy(&d, &b, 8);
    float f = (float)d;
    uint32_t want, got = native_f64_to_f32_bits(b);
    memcpy(&want, &f, 4);
    if (isnan(d) ? (got & 0x7fc00000u) != 0x7fc00000u || (got >> 31) != (uint32_t)(b >> 63) : got != want) {
        if (bad++ < 10) {
            printf("f64->f32 %016llx: want %08x got %08x\n", (unsigned long long)b, want, got);
        }
    }
}

static void check32(uint32_t b) {
    float f;
    memcpy(&f, &b, 4);
    double d = (double)f;
    uint64_t want, got = native_f32_to_f64_bits(b);
    memcpy(&want, &d, 8);
    if (isnan(f) ? (got >> 52 & 0x7ff) != 0x7ff || !(got & 0xfffffffffffffULL) : got != want) {
        if (bad++ < 10) {
            printf("f32->f64 %08x: want %016llx got %016llx\n", b, (unsigned long long)want, (unsigned long long)got);
        }
    }
}

int main(void) {
    unsigned long n32 = 0, n64 = 0;
    // Every single precision value.
    for (uint64_t b = 0; b <= 0xffffffffULL; ++b, ++n32) {
        check32((uint32_t)b);
    }
    // Doubles: every single widened, its neighbours and the halfway points
    // (sampled), every exponent with edge mantissas, and random patterns.
    for (uint64_t b = 0; b <= 0xffffffffULL; b += 97) {
        uint64_t w = native_f32_to_f64_bits((uint32_t)b);
        for (int k = -2; k <= 2; ++k, ++n64) {
            check64(w + (uint64_t)k);
            check64(w + (1ULL << 28) + (uint64_t)k);
        }
    }
    static const uint64_t mans[] = {0, 1, 2, 0x0000000010000000ULL, 0x000000000fffffffULL,
                                    0x0000000010000001ULL, 0x0000000030000000ULL, 0x000fffffe0000000ULL, 0x000fffffefffffffULL,
                                    0x000ffffff0000000ULL, 0x000ffffff0000001ULL, 0x000fffffffffffffULL, 0x0008000000000000ULL};
    for (uint64_t e = 0; e <= 0x7ff; ++e) {
        for (unsigned i = 0; i < sizeof(mans) / sizeof(mans[0]); ++i) {
            for (uint64_t s = 0; s < 2; ++s, ++n64) {
                check64(s << 63 | e << 52 | mans[i]);
            }
        }
    }
    for (long i = 0; i < 200000000L; ++i, ++n64) {
        uint64_t b = next();
        check64(b);
        // Concentrate on the exponents around the single precision range.
        uint64_t e = 1023 - 160 + (next() % 320);
        check64((b & 0x800fffffffffffffULL) | e << 52);
    }
    printf("%s: %lu singles, %lu+ doubles, %d mismatches\n", bad ? "FAIL" : "OK", n32, n64, bad);
    return bad != 0;
}
