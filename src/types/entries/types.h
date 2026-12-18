#ifndef LILY_TYPE_SYSTEM_TYPES_TYPES_H
#define LILY_TYPE_SYSTEM_TYPES_TYPES_H

#include "types/entries/kinds.h"
#include <assert.h>

typedef enum : u8 {
    TYPE_FLAG_NONE     = 0 << 0,
    TYPE_FLAG_INTEGER  = 1 << 0, // unsigned integer
    TYPE_FLAG_SIGNED   = 1 << 1, // signed integer
    TYPE_FLAG_FLOATING = 1 << 2,
    TYPE_FLAG_ANY      = 1 << 3,
} TypeFlags;

typedef struct {
    TypeKind kind;

    TypeFlags flags;

    u16 alignment;
    u32 size;

    u32 hash;

    /*
     *
     * GLOBAL_SYMBOL_ID_NONE for structural types!
     *
     */
    SymbolId symbol_id;

    union {
        TypePointer pointer_type;
        TypeArray array_type;
        TypeSlice slice_type;
        TypeStruct struct_type;
        TypeUnion union_type;
        TypeEnum enum_type;
        TypeFunction function_type;
    } as;
} Type;

static_assert(32 == sizeof(Type)); // Size of Type changed!

#endif // !LILY_TYPE_SYSTEM_TYPES_TYPES_H
