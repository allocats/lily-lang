#ifndef LILY_TYPES_BUILTINS_TYPES_H
#define LILY_TYPES_BUILTINS_TYPES_H

#include "ids.h"
#include "types/entries/types.h"

#include <stdarg.h>

typedef enum {
    BUILTIN_ARRAY_LENGTH,

    BUILTIN_SLICE_POINTER,
    BUILTIN_SLICE_LENGTH,

    BUILTIN_ANY_DATA,
    BUILTIN_ANY_TYPE_ID,
} BuiltinKind;

typedef struct {
    ScopeId array_members;
    ScopeId slice_members;
    ScopeId any_members;
} BuiltinScopeIds;

typedef struct {
    char *ptr;
    usize len;
} __string;

typedef struct {
    void *data;
    u32 id;
} __any;

#define BUILTIN_TYPES(X)                                                                    \
    X(void, "void", 0, 0, TYPE_FLAG_NONE)                                                   \
    X(bool, "bool", sizeof(bool), alignof(bool), TYPE_FLAG_INTEGER)                         \
    X(char, "char", sizeof(char), alignof(char), TYPE_FLAG_INTEGER)                         \
                                                                                            \
    X(u8, "u8", sizeof(u8), alignof(u8), TYPE_FLAG_INTEGER)                                 \
    X(u16, "u16", sizeof(u16), alignof(u16), TYPE_FLAG_INTEGER)                             \
    X(u32, "u32", sizeof(u32), alignof(u32), TYPE_FLAG_INTEGER)                             \
    X(u64, "u64", sizeof(u64), alignof(u64), TYPE_FLAG_INTEGER)                             \
    X(usize, "usize", sizeof(usize), alignof(usize), TYPE_FLAG_INTEGER)                     \
                                                                                            \
    X(i8, "i8", sizeof(i8), alignof(i8), TYPE_FLAG_SIGNED | TYPE_FLAG_INTEGER)              \
    X(i16, "i16", sizeof(i16), alignof(i16), TYPE_FLAG_SIGNED | TYPE_FLAG_INTEGER)          \
    X(i32, "i32", sizeof(i32), alignof(i32), TYPE_FLAG_SIGNED | TYPE_FLAG_INTEGER)          \
    X(i64, "i64", sizeof(i64), alignof(i64), TYPE_FLAG_SIGNED | TYPE_FLAG_INTEGER)          \
    X(isize, "isize", sizeof(isize), alignof(isize), TYPE_FLAG_SIGNED | TYPE_FLAG_INTEGER)  \
                                                                                            \
    X(f32, "f32", sizeof(f32), alignof(f32), TYPE_FLAG_FLOATING)                            \
    X(f64, "f64", sizeof(f64), alignof(f64), TYPE_FLAG_FLOATING)                            \
                                                                                            \
    X(va_list, "va_list", sizeof(va_list), alignof(va_list), 0)                             \
    X(any, "any", sizeof(__any), alignof(__any), TYPE_FLAG_ANY)

/*
 *
 * Struct to shorthand to primitives
 *
 */

typedef struct {

#define X(id_, name_, size_, alignment_, flags_) TypeId type_##id_;
    BUILTIN_TYPES(X)
#undef X

    TypeId type_string;
} BuiltinTypeIds;

static_assert(72 == sizeof(BuiltinTypeIds));

/*
 *
 * Builtin type struct for registering symbols/type entries
 *
 */

typedef struct {
    str8 name;
    TypeFlags flags;
    u32 size;
    u16 alignment;
} BuiltinType;

/*
 *
 * Array macro shenanigans, constructs an array of builtins from the above macro
 *
 */

static const BuiltinType builtin_types[] = {

#define X(id, name_, size_, alignment_, flags_) \
                                                \
    {                                           \
        .name = {                               \
            .ptr = name_,                       \
            .len = sizeof(name_) - 1,           \
        },                                      \
        .flags     = flags_,                    \
        .size      = size_,                     \
        .alignment = alignment_,                \
    },

    BUILTIN_TYPES(X)

#undef X

};

static constexpr u32 builtin_type_count = sizeof(builtin_types) / sizeof(BuiltinType);

#endif // !LILY_TYPES_BUILTINS_TYPES_H
