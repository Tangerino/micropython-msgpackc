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

// What cmodules/msgpackc/modmsgpackc.c needs to build as a native module
// (MSGPACKC_NATMOD): a native module reaches the firmware only through
// mp_fun_table, so the other functions and types the module uses are supplied
// here, under the names they have inside the firmware. The adapters started as
// Matt Trentini's micropython-msgpackc-native and follow MicroPython v1.29.
#ifndef MSGPACKC_NATIVE_H
#define MSGPACKC_NATIVE_H

#include "py/runtime.h"
#include "py/objlist.h"
#include "py/objtuple.h"
#include "py/dynruntime.h"

// Only firmware type pointers live in native module storage.
extern struct native_runtime_types {
    const mp_obj_type_t *ordereddict;
    const mp_obj_type_t *int_type;
    const mp_obj_type_t *bytes;
    const mp_obj_type_t *bytearray;
    const mp_obj_type_t *float_type;
    const mp_obj_type_t *tuple;
    const mp_obj_type_t *module;
    const mp_obj_type_t *runtime_error;
    const mp_obj_type_t *type_error;
    const mp_obj_type_t *value_error;
    const mp_obj_type_t *not_implemented_error;
} native_types;

// To be called first thing when the module is imported.
void msgpackc_native_init(void);

// sys.modules, which the firmware owns for as long as the module is loaded.
extern mp_obj_t msgpackc_sys_modules;

// The firmware has these, whatever the configuration this file is built with.
#if !MICROPY_PY_BUILTINS_FLOAT
#error "msgpackc needs MICROPY_FLOAT_IMPL set to float or double"
#endif
#undef MICROPY_PY_COLLECTIONS_ORDEREDDICT
#define MICROPY_PY_COLLECTIONS_ORDEREDDICT (1)
#undef MICROPY_PY_BUILTINS_BYTEARRAY
#define MICROPY_PY_BUILTINS_BYTEARRAY (1)
#undef MICROPY_PY_BUILTINS_STR_UNICODE
#define MICROPY_PY_BUILTINS_STR_UNICODE (1)
#undef MICROPY_PY_BUILTINS_STR_UNICODE_CHECK
#define MICROPY_PY_BUILTINS_STR_UNICODE_CHECK (1)

#undef mp_type_int
#undef mp_type_bytes
#undef mp_type_bytearray
#undef mp_type_tuple
#undef mp_type_RuntimeError
#undef mp_type_TypeError
#undef mp_type_ValueError
#undef mp_type_NotImplementedError
#define mp_type_dict (*mp_fun_table.type_dict)
#define mp_type_ordereddict (*native_types.ordereddict)
#define mp_type_int (*native_types.int_type)
#define mp_type_bytes (*native_types.bytes)
#define mp_type_bytearray (*native_types.bytearray)
#define mp_type_float (*native_types.float_type)
#define mp_type_tuple (*native_types.tuple)
#define mp_type_module (*native_types.module)
#define mp_type_RuntimeError (*native_types.runtime_error)
#define mp_type_TypeError (*native_types.type_error)
#define mp_type_ValueError (*native_types.value_error)
#define mp_type_NotImplementedError (*native_types.not_implemented_error)

void native_vstr_init(vstr_t *vstr, size_t alloc);
char *native_vstr_add_len(vstr_t *vstr, size_t len);
void native_vstr_add_strn(vstr_t *vstr, const char *str, size_t len);
void native_vstr_clear(vstr_t *vstr);
void native_vstr_init_print(vstr_t *vstr, size_t alloc, mp_print_t *print);
mp_obj_t native_new_bytes_from_vstr(vstr_t *vstr);
mp_obj_t native_new_str_from_vstr(vstr_t *vstr);

#define vstr_init native_vstr_init
#define vstr_add_len native_vstr_add_len
#define vstr_add_strn native_vstr_add_strn
#define vstr_clear native_vstr_clear
#define vstr_init_print native_vstr_init_print
#define mp_obj_new_bytes_from_vstr native_new_bytes_from_vstr
#define mp_obj_new_str_from_vstr native_new_str_from_vstr

void native_obj_print_helper(const mp_print_t *print, mp_obj_t obj, mp_print_kind_t kind);
#define mp_obj_print_helper native_obj_print_helper
#define mp_print_str(print, str) mp_printf((print), "%s", (str))
#define mp_call_method_n_kw(n_args, n_kw, args) (mp_fun_table.call_method_n_kw((n_args), (n_kw), (args)))

static inline bool native_obj_equal(mp_obj_t lhs, mp_obj_t rhs) {
    if (lhs == rhs && (mp_obj_is_small_int(lhs) || mp_obj_is_qstr(lhs)
                       || !(mp_obj_get_type(lhs)->flags & MP_TYPE_FLAG_EQ_NOT_REFLEXIVE))) {
        return true;
    }
    return mp_fun_table.obj_is_true(mp_binary_op(MP_BINARY_OP_EQUAL, lhs, rhs));
}

#define mp_obj_equal native_obj_equal
// mp_obj_dict_get_map is already inline in obj.h.
bool native_obj_is_dict_or_ordereddict(mp_obj_t obj);
bool native_obj_is_subclass_fast(mp_const_obj_t object, mp_const_obj_t classinfo);
mp_obj_t native_obj_cast_to_native_base(mp_obj_t obj, mp_const_obj_t native_type);
#define mp_obj_is_dict_or_ordereddict native_obj_is_dict_or_ordereddict
#define mp_obj_is_subclass_fast native_obj_is_subclass_fast
#undef mp_obj_cast_to_native_base
#define mp_obj_cast_to_native_base native_obj_cast_to_native_base

#define mp_obj_float_get(obj) mp_obj_get_float(obj)
#if defined(__riscv) && MICROPY_FLOAT_IMPL == MICROPY_FLOAT_IMPL_FLOAT
// The ESP32-P4 firmware uses the hard-float ABI (ilp32f) and the other RV32
// chips the soft-float one (ilp32): a float argument or result travels in a
// different register. Both pass a double in integer registers, so only the
// double entry points are called, and one .mpy serves all of them. Where the
// firmware keeps a float object as { type, single precision value }, which is
// checked when the module is loaded, the value is read and written in place:
// no conversion, and the bits of a NaN are kept, as umsgpack does.
#undef mp_obj_new_float_from_f
#undef mp_obj_get_float_to_f
#undef mp_obj_new_float
#undef mp_obj_get_float
void native_float_init(void);
mp_obj_t native_new_float_from_f(float f);
float native_get_float_to_f(mp_obj_t o);
#define mp_obj_new_float_from_f(f) native_new_float_from_f(f)
#define mp_obj_get_float_to_f(o) native_get_float_to_f(o)
#define mp_obj_new_float(f) mp_obj_new_float_from_f(f)
#define mp_obj_get_float(o) mp_obj_get_float_to_f(o)
#endif

// The native API converts integers one machine word at a time. These work on
// 32-bit targets too, where a 64-bit value takes Python-level shifts.
mp_obj_t native_new_int_from_ll(long long val);
mp_obj_t native_new_int_from_ull(unsigned long long val);
// The low 64 bits of an int object (two's complement). Returns false if the
// value is outside -2**63 .. 2**64-1; *negative tells the sign.
bool native_int_to_bits64(mp_obj_t o, uint64_t *bits, bool *negative);
#define mp_obj_new_int_from_ll(val) native_new_int_from_ll(val)
#define mp_obj_new_int_from_ull(val) native_new_int_from_ull(val)

#undef nlr_push
#if MICROPY_NLR_SETJMP
// Firmware built with the setjmp NLR (ESP32 Xtensa): the table's nlr_push
// entry is nlr_push_tail and setjmp_ is setjmp, as in py/nlr.h. setjmp must
// be called from the frame that stays alive, so this cannot be a function.
#define nlr_push(buf) (mp_fun_table.nlr_push(buf), \
    ((int (*)(jmp_buf))mp_fun_table.setjmp_)((buf)->jmpbuf))
#else
__attribute__((returns_twice)) unsigned int native_nlr_push(nlr_buf_t *buf, unsigned int (*push)(nlr_buf_t *));
#define nlr_push(buf) native_nlr_push((buf), mp_fun_table.nlr_push)
#endif
#define nlr_pop() (mp_fun_table.nlr_pop())
// Stock Unix NLR only jumps to report a concrete exception.
#define nlr_jump(val) nlr_raise(MP_OBJ_FROM_PTR(val))

mp_uint_t native_stream_rw(mp_obj_t stream, void *buf, mp_uint_t size, int *errcode, byte flags);
#define mp_stream_rw native_stream_rw

bool native_valid_utf8(const byte *data, size_t len);
#define unicode_encoding_check(encoding, data, len) native_valid_utf8((data), (len))

// Strings: the only constructor looks the string up among the qstrs first.
#define mp_obj_new_str_copy(type, data, len) mp_obj_new_str((const char *)(data), (len))
// qstr_data(MP_OBJ_QSTR_VALUE(o), &len): the qstr stays inside its object.
#define MP_OBJ_QSTR_VALUE(o) (o)
#define qstr_data(qstr_obj, len) ((const byte *)mp_obj_str_get_data((qstr_obj), (len)))
#undef GET_STR_DATA_LEN
#define GET_STR_DATA_LEN(str_obj, data, len) \
    size_t len; \
    const byte *data = (const byte *)mp_obj_str_get_data((str_obj), &len)

// Modules, dicts, tuples, closures.
mp_obj_t native_new_module(qstr name);
#define mp_obj_new_module(name) native_new_module(name)
#define mp_obj_module_get_globals(mod) (((mp_obj_module_t *)MP_OBJ_TO_PTR(mod))->globals)
#define mp_obj_dict_get(d, key) mp_obj_subscr((d), (key), MP_OBJ_SENTINEL)
#define mp_obj_tuple_get(o, len, items) mp_obj_get_array((o), (len), (items))
#define mp_obj_new_closure(fun, n_closed, closed) (mp_fun_table.new_closure((fun), (n_closed), (closed)))

// The firmware's C stack check cannot be reached: only MSGPACKC_MAX_DEPTH
// limits the recursion.
#undef MP_STACK_CHECK
#define MP_STACK_CHECK()

#endif // MSGPACKC_NATIVE_H
