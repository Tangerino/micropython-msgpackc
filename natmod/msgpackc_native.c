/*
 * This file is part of msgpackc, a MessagePack module for MicroPython.
 *
 * The MIT License (MIT)
 *
 * Copyright (c) 2013-2018 Damien P. George
 * Copyright (c) 2014-2018 Paul Sokolovsky
 * Copyright (c) 2026 Matt Trentini
 * Copyright (c) 2026 Carlos Tangerino
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include "msgpackc_native.h"

#if MICROPY_ENABLE_PYSTACK
#error "msgpackc as a native module does not support MICROPY_ENABLE_PYSTACK"
#endif
#if !MICROPY_NLR_SETJMP && !(MICROPY_NLR_X64 && !MICROPY_NLR_OS_WINDOWS) && !MICROPY_NLR_RV32I && !MICROPY_NLR_THUMB
#error "msgpackc as a native module needs the setjmp, Unix x64, RV32 or Thumb NLR"
#endif

#if defined(__riscv)
#include "native_fconv.h"

// The compiler turns casts between float and double into calls to these two
// libgcc functions. libgcc's own cannot be linked into a native module: they
// pull in __clzsi2, which reads a table through an absolute address, a
// relocation that mpy_ld does not handle.
double __extendsfdf2(float f) {
    union {
        float f;
        uint32_t u;
    } in = { .f = f };
    union {
        uint64_t u;
        double d;
    } out = { .u = native_f32_to_f64_bits(in.u) };
    return out.d;
}

// 64-bit shifts by a variable amount are libgcc calls too on RV32. Written on
// the 32-bit halves, so that they do not compile into calls to themselves.
typedef union {
    unsigned long long ll;
    struct {
        uint32_t lo, hi; // little endian
    } w;
} native_dword_t;

unsigned long long __lshrdi3(unsigned long long u, int b) {
    native_dword_t x = { .ll = u };
    if (b >= 32) {
        x.w.lo = x.w.hi >> (b - 32);
        x.w.hi = 0;
    } else if (b > 0) {
        x.w.lo = (x.w.lo >> b) | (x.w.hi << (32 - b));
        x.w.hi >>= b;
    }
    return x.ll;
}

unsigned long long __ashldi3(unsigned long long u, int b) {
    native_dword_t x = { .ll = u };
    if (b >= 32) {
        x.w.hi = x.w.lo << (b - 32);
        x.w.lo = 0;
    } else if (b > 0) {
        x.w.hi = (x.w.hi << b) | (x.w.lo >> (32 - b));
        x.w.lo <<= b;
    }
    return x.ll;
}

float __truncdfsf2(double d) {
    union {
        double d;
        uint64_t u;
    } in = { .d = d };
    union {
        uint32_t u;
        float f;
    } out = { .u = native_f64_to_f32_bits(in.u) };
    return out.f;
}
#endif

// Integers of up to 64 bits, whatever the machine word size.

mp_obj_t native_new_int_from_ull(unsigned long long val) {
    if (val <= (mp_uint_t)-1) {
        return mp_obj_new_int_from_uint((mp_uint_t)val);
    }
    // Only reached on 32-bit targets: (hi << 32) | lo.
    mp_obj_t hi = mp_obj_new_int_from_uint((mp_uint_t)(val >> 32));
    hi = mp_binary_op(MP_BINARY_OP_LSHIFT, hi, MP_OBJ_NEW_SMALL_INT(32));
    return mp_binary_op(MP_BINARY_OP_OR, hi, mp_obj_new_int_from_uint((mp_uint_t)(val & 0xffffffffu)));
}

mp_obj_t native_new_int_from_ll(long long val) {
    if (val == (long long)(mp_int_t)val) {
        return mp_obj_new_int((mp_int_t)val);
    }
    // Only reached on 32-bit targets. The high word carries the sign, and
    // or-ing the unsigned low word into it gives the two's complement value.
    mp_obj_t hi = mp_obj_new_int((mp_int_t)(val >> 32));
    hi = mp_binary_op(MP_BINARY_OP_LSHIFT, hi, MP_OBJ_NEW_SMALL_INT(32));
    return mp_binary_op(MP_BINARY_OP_OR, hi, mp_obj_new_int_from_uint((mp_uint_t)((unsigned long long)val & 0xffffffffu)));
}

bool native_int_to_bits64(mp_obj_t o, uint64_t *bits, bool *negative) {
    // Split in 32-bit halves with arithmetic shifts: what is left above bit 63
    // must be only the sign, 0 or -1.
    const mp_obj_t shift = MP_OBJ_NEW_SMALL_INT(32);
    uint32_t lo = (uint32_t)mp_obj_get_int_truncated(o);
    mp_obj_t high = mp_binary_op(MP_BINARY_OP_RSHIFT, o, shift);
    uint32_t hi = (uint32_t)mp_obj_get_int_truncated(high);
    mp_obj_t top = mp_binary_op(MP_BINARY_OP_RSHIFT, high, shift);
    *bits = ((uint64_t)hi << 32) | lo;
    if (top == MP_OBJ_NEW_SMALL_INT(0)) {
        *negative = false;
        return true;
    }
    *negative = mp_binary_op(MP_BINARY_OP_LESS, o, MP_OBJ_NEW_SMALL_INT(0)) == mp_const_true;
    return top == MP_OBJ_NEW_SMALL_INT(-1) && (hi & 0x80000000u) != 0;
}

struct native_runtime_types native_types;

static const mp_obj_type_t *load_native_type(mp_obj_t module, qstr name) {
    mp_obj_t obj = mp_load_attr(module, name);
    if (mp_obj_is_exact_type(obj, &mp_type_type)) {
        const mp_obj_type_t *type = MP_OBJ_TO_PTR(obj);
        if (mp_obj_is_native_type(type) && type->name == name) {
            return type;
        }
    }
    mp_raise_msg(&mp_type_Exception, MP_ERROR_TEXT("expected a stock MicroPython type"));
}

mp_obj_t msgpackc_sys_modules;

void msgpackc_native_init(void) {
    const mp_obj_t level = MP_OBJ_NEW_SMALL_INT(0);
    mp_obj_t builtins = mp_import_name(MP_QSTR_builtins, mp_const_none, level);
    const mp_obj_type_t *module_type = mp_obj_get_type(builtins);
    if (!mp_obj_is_native_type(module_type) || module_type->name != MP_QSTR_module) {
        mp_raise_msg(&mp_type_Exception, MP_ERROR_TEXT("expected the builtins module"));
    }
    // The u-prefixed alias selects the firmware module even if collections.py
    // exists on sys.path. Don't cache a Python class from a replacement module.
    mp_obj_t collections = mp_import_name(MP_QSTR_ucollections, mp_const_none, level);
    native_types = (struct native_runtime_types) {
        .ordereddict = load_native_type(collections, MP_QSTR_OrderedDict),
        .int_type = mp_obj_get_type(MP_OBJ_NEW_SMALL_INT(0)),
        .bytes = load_native_type(builtins, MP_QSTR_bytes),
        .bytearray = load_native_type(builtins, MP_QSTR_bytearray),
        .float_type = load_native_type(builtins, MP_QSTR_float),
        .tuple = mp_obj_get_type(mp_const_empty_tuple),
        .module = module_type,
        .runtime_error = load_native_type(builtins, MP_QSTR_RuntimeError),
        .type_error = load_native_type(builtins, MP_QSTR_TypeError),
        .value_error = load_native_type(builtins, MP_QSTR_ValueError),
        .not_implemented_error = load_native_type(builtins, MP_QSTR_NotImplementedError),
    };
    // This file is built for one float format. On a firmware with the other
    // one it would load, and then pack and unpack floats in the wrong size.
    union {
        double d;
        uint64_t u;
    } tenth = { .d = mp_obj_get_float_to_d(mp_obj_new_float_from_d(0.1)) };
    bool firmware_double = tenth.u == 0x3fb999999999999aULL;
    #if MICROPY_FLOAT_IMPL == MICROPY_FLOAT_IMPL_DOUBLE
    if (!firmware_double) {
        mp_raise_ValueError(MP_ERROR_TEXT("this msgpackc.mpy needs double precision floats"));
    }
    #else
    if (firmware_double) {
        mp_raise_ValueError(MP_ERROR_TEXT("this msgpackc.mpy needs single precision floats"));
    }
    #endif
    mp_obj_t sys = mp_import_name(MP_QSTR_sys, mp_const_none, level);
    msgpackc_sys_modules = mp_load_attr(sys, MP_QSTR_modules);
    #if defined(__riscv) && MICROPY_FLOAT_IMPL == MICROPY_FLOAT_IMPL_FLOAT
    native_float_init();
    #endif
}

// A module object registered in sys.modules, replacing what is there.
mp_obj_t native_new_module(qstr name) {
    mp_obj_module_t *mod = mp_obj_malloc(mp_obj_module_t, &mp_type_module);
    mp_obj_t globals = mp_obj_new_dict(4);
    mod->globals = MP_OBJ_TO_PTR(globals);
    mp_obj_dict_store(globals, MP_OBJ_NEW_QSTR(MP_QSTR___name__), MP_OBJ_NEW_QSTR(name));
    mp_obj_subscr(msgpackc_sys_modules, MP_OBJ_NEW_QSTR(name), MP_OBJ_FROM_PTR(mod));
    return MP_OBJ_FROM_PTR(mod);
}

#if defined(__riscv) && MICROPY_FLOAT_IMPL == MICROPY_FLOAT_IMPL_FLOAT
// True if a float object of this firmware is { type, single precision value }.
bool native_float_in_place;

static uint32_t *float_value_bits(mp_obj_t o) {
    return (uint32_t *)((byte *)MP_OBJ_TO_PTR(o) + sizeof(mp_obj_base_t));
}

static bool float_probe(double d, uint32_t bits) {
    mp_obj_t o = mp_obj_new_float_from_d(d);
    return mp_obj_is_obj(o) && mp_obj_get_type(o) == &mp_type_float && *float_value_bits(o) == bits;
}

void native_float_init(void) {
    native_float_in_place = float_probe(1.5, 0x3fc00000u) && float_probe(-2.75, 0xc0300000u);
}

mp_obj_t native_new_float_from_f(float f) {
    if (!native_float_in_place) {
        return mp_obj_new_float_from_d((double)f);
    }
    union {
        float f;
        uint32_t u;
    } v = { .f = f };
    mp_obj_t o = mp_obj_new_float_from_d(0.0); // always a new object
    *float_value_bits(o) = v.u;
    return o;
}

float native_get_float_to_f(mp_obj_t o) {
    if (!native_float_in_place || !mp_obj_is_exact_type(o, &mp_type_float)) {
        return (float)mp_obj_get_float_to_d(o);
    }
    union {
        uint32_t u;
        float f;
    } v = { .u = *float_value_bits(o) };
    return v.f;
}
#endif

void native_vstr_init(vstr_t *vstr, size_t alloc) {
    size_t capacity = MAX(alloc, 1);
    *vstr = (vstr_t) {
        .alloc = capacity,
        .buf = m_malloc(capacity),
    };
}

char *native_vstr_add_len(vstr_t *vstr, size_t len) {
    if (len > vstr->alloc - vstr->len) {
        if (vstr->fixed_buf) {
            mp_raise_msg(&mp_type_RuntimeError, NULL);
        }
        if (len > SIZE_MAX - vstr->len) {
            m_malloc_fail(len);
        }
        // Amortize growth for repeated feeds and printing short fragments.
        size_t need = vstr->len + len;
        size_t alloc = vstr->alloc <= SIZE_MAX / 2 ? MAX(vstr->alloc * 2, need) : need;
        vstr->buf = m_realloc(vstr->buf, alloc);
        vstr->alloc = alloc;
    }
    char *out = vstr->buf + vstr->len;
    vstr->len += len;
    return out;
}

void native_vstr_add_strn(vstr_t *vstr, const char *str, size_t len) {
    if (len != 0) {
        char *out = native_vstr_add_len(vstr, len);
        mp_fun_table.memmove_(out, str, len);
    }
}

void native_vstr_clear(vstr_t *vstr) {
    if (!vstr->fixed_buf) {
        m_free(vstr->buf);
    }
    vstr->buf = NULL;
}

static void vstr_print_strn(void *data, const char *str, size_t len) {
    native_vstr_add_strn(data, str, len);
}

void native_vstr_init_print(vstr_t *vstr, size_t alloc, mp_print_t *print) {
    native_vstr_init(vstr, alloc);
    print->data = vstr;
    print->print_strn = vstr_print_strn;
}

mp_obj_t native_new_bytes_from_vstr(vstr_t *vstr) {
    mp_obj_t obj = mp_obj_new_bytes((const byte *)vstr->buf, vstr->len);
    native_vstr_clear(vstr);
    vstr->alloc = 0;
    return obj;
}

mp_obj_t native_new_str_from_vstr(vstr_t *vstr) {
    mp_obj_t obj = mp_obj_new_str(vstr->buf, vstr->len);
    native_vstr_clear(vstr);
    vstr->alloc = 0;
    return obj;
}

void native_obj_print_helper(const mp_print_t *print, mp_obj_t obj, mp_print_kind_t kind) {
    const mp_obj_type_t *type = mp_obj_get_type(obj);
    mp_print_fun_t print_obj = MP_OBJ_TYPE_GET_SLOT_OR_NULL(type, print);
    if (print_obj != NULL) {
        print_obj(print, obj, kind);
    } else {
        mp_printf(print, "<%q>", (qstr)type->name);
    }
}

bool native_obj_is_dict_or_ordereddict(mp_obj_t obj) {
    return mp_obj_is_obj(obj)
           && MP_OBJ_TYPE_GET_SLOT_OR_NULL(((mp_obj_base_t *)MP_OBJ_TO_PTR(obj))->type, make_new)
           == MP_OBJ_TYPE_GET_SLOT(&mp_type_dict, make_new);
}

bool native_obj_is_subclass_fast(mp_const_obj_t object, mp_const_obj_t classinfo) {
    while (object != classinfo) {
        if (!mp_obj_is_exact_type(object, &mp_type_type)) {
            return false;
        }
        const mp_obj_type_t *type = MP_OBJ_TO_PTR(object);
        const mp_obj_base_t *parent = MP_OBJ_TYPE_GET_SLOT_OR_NULL(type, parent);
        if (parent == NULL) {
            return false;
        }
        if (parent->type == &mp_type_tuple) {
            const mp_obj_tuple_t *bases = (const mp_obj_tuple_t *)parent;
            size_t last = bases->len - 1;
            for (size_t i = 0; i < last; ++i) {
                if (native_obj_is_subclass_fast(bases->items[i], classinfo)) {
                    return true;
                }
            }
            object = bases->items[last];
        } else {
            object = MP_OBJ_FROM_PTR(parent);
        }
    }
    return true;
}

mp_obj_t native_obj_cast_to_native_base(mp_obj_t obj, mp_const_obj_t native_type) {
    mp_const_obj_t type = MP_OBJ_FROM_PTR(mp_obj_get_type(obj));
    if (type == native_type) {
        return obj;
    }
    if (!native_obj_is_subclass_fast(type, native_type)) {
        return MP_OBJ_NULL;
    }
    return ((const mp_obj_instance_t *)MP_OBJ_TO_PTR(obj))->subobj[0];
}

#if !MICROPY_NLR_SETJMP
// Tail-jump with the original return address on the stack. Firmware nlr_push
// must save the caller's context, not a C wrapper's already returned frame.
__attribute__((naked)) unsigned int native_nlr_push(nlr_buf_t *buf, unsigned int (*push)(nlr_buf_t *)) {
    #if MICROPY_NLR_X64
    __asm__ volatile ("jmp *%rsi");
    #elif MICROPY_NLR_THUMB
    // Thumb: buf stays in r0 and lr still holds the caller's return address.
    __asm__ volatile ("bx r1");
    #else
    // RV32: buf stays in a0 and ra still holds the caller's return address.
    __asm__ volatile ("jr a1");
    #endif
}
#endif

mp_uint_t native_stream_rw(mp_obj_t stream, void *buf, mp_uint_t size, int *errcode, byte flags) {
    const mp_stream_p_t *protocol = mp_get_stream(stream);
    byte *cursor = buf;
    mp_uint_t done = 0;
    *errcode = 0;
    while (size > 0) {
        mp_uint_t n = (flags & MP_STREAM_RW_WRITE) ? protocol->write(stream, cursor, size, errcode)
                      : protocol->read(stream, cursor, size, errcode);
        if (n == 0) {
            return done;
        }
        if (n == MP_STREAM_ERROR) {
            // Stock Unix enables non-blocking streams even when the dynamic
            // module's generated configuration does not set that flag.
            if (done != 0 && (*errcode == MP_EAGAIN || *errcode == MP_EWOULDBLOCK)) {
                *errcode = 0;
            }
            return done;
        }
        if (flags & MP_STREAM_RW_ONCE) {
            return n;
        }
        cursor += n;
        size -= n;
        done += n;
    }
    return done;
}

bool native_valid_utf8(const byte *data, size_t len) {
    // Match unicode_encoding_check(MP_ENCODING_UTF8), which checks byte
    // structure, not Unicode scalar ranges or shortest encodings.
    unsigned int need = 0;
    for (size_t i = 0; i < len; ++i) {
        byte c = data[i];
        if (need != 0) {
            if ((c & 0xc0) != 0x80) {
                return false;
            }
            --need;
        } else if (c >= 0x80) {
            if (c < 0xc0 || c >= 0xf8) {
                return false;
            }
            need = c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
        }
    }
    return need == 0;
}
