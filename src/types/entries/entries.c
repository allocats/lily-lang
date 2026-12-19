#include "types/entries/entries.h"
#include "ids.h"
#include "symbols/resolve/resolve.h"
#include "symbols/symbol/symbol.h"
#include "types/builtins/types.h"
#include "types/entries/kinds.h"
#include "types/entries/types.h"
#include "utils/types.h"
#include "workspace/types.h"
#include <assert.h>
#include <stdio.h>

#define CHECK(ty, value) \
    (((value) >= ty##_MIN) && ((value) <= ty##_MAX))

bool type_int_can_fit_value(BuiltinTypeIds *builtins, TypeId id, i64 value) {
    if (!type_is_int(builtins, id)) {
        return false;
    }

    if (type_is_unsigned_int(builtins, id) && value < 0) {
        return false;
    }

    // ===== unsigned integers =====

    if (id == builtins->type_u8) {
        return CHECK(U8, value);
    }

    if (id == builtins->type_u16) {
        return CHECK(U16, value);
    }

    if (id == builtins->type_u32) {
        return CHECK(U32, value);
    }

    if (id == builtins->type_u64) {
        return CHECK(U64, (u64)value);
    }

    if (id == builtins->type_usize) {
        return CHECK(USIZE, (usize)value);
    }

    // ===== signed integers =====

    if (id == builtins->type_i8) {
        return CHECK(I8, value);
    }

    if (id == builtins->type_i16) {
        return CHECK(I16, value);
    }

    if (id == builtins->type_i32) {
        return CHECK(I32, value);
    }

    if (id == builtins->type_i64) {
        return CHECK(I64, (i64)value);
    }

    if (id == builtins->type_isize) {
        return CHECK(ISIZE, (isize)value);
    }

    return false;
}

inline bool type_is_kind(TypeTable *table, TypeId id, TypeKind kind) {
    assert(id != TYPE_ID_NONE);
    return table->entries[id].kind == kind;
}

inline bool type_is_int(BuiltinTypeIds *builtins, TypeId id) {
    assert(id != TYPE_ID_NONE);
    return (id >= builtins->type_u8 && id <= builtins->type_isize) || (id == builtins->type_char);
}

inline bool type_is_signed_int(BuiltinTypeIds *builtins, TypeId id) {
    assert(id != TYPE_ID_NONE);
    return (id >= builtins->type_i8 && id <= builtins->type_isize);
}

inline bool type_is_unsigned_int(BuiltinTypeIds *builtins, TypeId id) {
    assert(id != TYPE_ID_NONE);
    return (id >= builtins->type_u8 && id <= builtins->type_usize) || (id == builtins->type_char);
}

inline bool type_is_float(BuiltinTypeIds *builtins, TypeId id) {
    assert(id != TYPE_ID_NONE);
    return (id == builtins->type_f32 || id == builtins->type_f64);
}

inline bool type_is_numeric(BuiltinTypeIds *builtins, TypeId id) {
    assert(id != TYPE_ID_NONE);
    return (id >= builtins->type_u8 && id <= builtins->type_f64);
}

inline bool type_is_structure(TypeTable *table, TypeId id) {
    assert(id != TYPE_ID_NONE);
    return type_is_kind(table, id, TYPE_STRUCT) || type_is_kind(table, id, TYPE_UNION);
}

bool types_are_assignable(TypeTable *table, BuiltinTypeIds *builtins, TypeId lhs, TypeId rhs) {
    if (lhs == TYPE_ID_NONE || rhs == TYPE_ID_NONE) {
        return false;
    }

    if (lhs == rhs) {
        return true;
    }

    if (lhs == builtins->type_any) {
        return true;
    }

    /*
     *
     * check if lhs is a `*void`, aka generic pointer
     *
     */
    if (type_is_kind(table, lhs, TYPE_POINTER) && type_is_kind(table, rhs, TYPE_POINTER)) {
        return table->entries[lhs].as.pointer_type.pointee_id == builtins->type_void || table->entries[rhs].as.pointer_type.pointee_id == builtins->type_void;
    }

    if (type_is_kind(table, lhs, TYPE_POINTER) && rhs == builtins->type_string) {
        Type *pointer = &table->entries[lhs];
        TypeId pointee = pointer->as.pointer_type.pointee_id;

        if (pointee == builtins->type_u8 || pointee == builtins->type_char) {
            return true;
        }

        return false;
    }

    if (type_is_kind(table, rhs, TYPE_POINTER) && lhs == builtins->type_string) {
        Type *pointer = &table->entries[rhs];
        TypeId pointee = pointer->as.pointer_type.pointee_id;

        if (pointee == builtins->type_u8 || pointee == builtins->type_char) {
            return true;
        }

        return false;
    }

    // if (type_is_kind(table, lhs, TYPE_SLICE) && type_is_kind(table, rhs, TYPE_ARRAY)) {
    //     TypeId slice_element = table->entries[lhs].as.slice_type.element_id;
    //     TypeId array_element = table->entries[rhs].as.array_type.element_id;
    //
    //     return slice_element == array_element;
    // }

    u32 lhs_size = table->entries[lhs].size;
    u32 rhs_size = table->entries[rhs].size;

    /*
     *
     * both are signed ints
     *
     */
    if (type_is_signed_int(builtins, lhs) && type_is_signed_int(builtins, rhs)) {
        return lhs_size >= rhs_size;
    }

    /*
     *
     * both are unsigned ints
     *
     */
    if (type_is_unsigned_int(builtins, lhs) && type_is_unsigned_int(builtins, rhs)) {
        return lhs_size >= rhs_size;
    }

    /*
     *
     * both are floats
     *
     */
    if (type_is_float(builtins, lhs) && type_is_float(builtins, rhs)) {
        return lhs_size >= rhs_size;
    }

    /*
     *
     * unsigned -> signed IF the signed type is larger, therefore lossless conversion
     *
     */
    if (type_is_signed_int(builtins, lhs) && type_is_unsigned_int(builtins, rhs)) {
        return lhs_size > rhs_size;
    }

    return false;
}

bool type_can_cast_to(TypeTable *table, BuiltinTypeIds *builtins, TypeId from, TypeId to) {
    if (from == TYPE_ID_NONE || to == TYPE_ID_NONE) {
        return false;
    }

    /*
     *
     * This call will check if `from == to` and for any TYPE_ID_NONE
     *
     */
    if (types_are_assignable(table, builtins, to, from)) {
        return true;
    }

    bool from_is_pointer = type_is_kind(table, from, TYPE_POINTER);
    bool to_is_pointer   = type_is_kind(table, to, TYPE_POINTER);

    if (from_is_pointer && to == builtins->type_usize) {
        return true;
    }

    if (from_is_pointer && to_is_pointer) {
        if (table->entries[from].as.pointer_type.pointee_id == builtins->type_void) {
            return true;
        }

        if (table->entries[to].as.pointer_type.pointee_id == builtins->type_void) {
            return true;
        }

        return false;
    }

    bool from_is_integer = type_is_int(builtins, from);
    bool to_is_integer   = type_is_int(builtins, to);

    if (from_is_integer && to_is_integer) {
        return true;
    }

    bool from_is_float = type_is_float(builtins, from);
    bool to_is_float   = type_is_float(builtins, to);

    if (from_is_float && to_is_float) {
        return true;
    }

    if ((from_is_float || to_is_float) && (from_is_integer || to_is_integer)) {
        return true;
    }

    bool from_is_char = from == builtins->type_char;
    bool to_is_char   = to == builtins->type_char;

    if ((from_is_char || to_is_char) && (from_is_integer || to_is_integer)) {
        return true;
    }

    return false;
}

bool types_are_arithmeticable(TypeTable *table, BuiltinTypeIds *builtins, TypeId lhs, TypeId rhs) {
    constexpr bool lut[] = {
        [TYPE_BASE] = true,
        [TYPE_ENUM] = true,
        [TYPE_POINTER] = true,
    };

    if (lhs == TYPE_ID_NONE || rhs == TYPE_ID_NONE) {
        return false;
    }

    Type *lhs_type = &table->entries[lhs];
    Type *rhs_type = &table->entries[rhs];

    if (!lut[lhs_type->kind] || !lut[rhs_type->kind]) {
        return false;
    }

    if (lhs == rhs) {
        return true;
    }

    u32 lhs_size = lhs_type->size;
    u32 rhs_size = rhs_type->size;

    /*
     *
     * both are signed ints
     *
     */
    if (type_is_signed_int(builtins, lhs) && type_is_signed_int(builtins, rhs)) {
        return lhs_size >= rhs_size;
    }

    /*
     *
     * both are unsigned ints
     *
     */
    if (type_is_unsigned_int(builtins, lhs) && type_is_unsigned_int(builtins, rhs)) {
        return lhs_size >= rhs_size;
    }

    /*
     *
     * both are floats
     *
     */
    if (type_is_float(builtins, lhs) && type_is_float(builtins, rhs)) {
        return lhs_size >= rhs_size;
    }

    /*
     *
     * unsigned -> signed IF the signed type is larger, therefore lossless conversion
     *
     */
    if (type_is_signed_int(builtins, lhs) && type_is_unsigned_int(builtins, rhs)) {
        return lhs_size > rhs_size;
    }

    return false;
}

bool types_are_comparable(TypeTable *table, BuiltinTypeIds *builtins, TypeId lhs, TypeId rhs) {
    constexpr bool lut[] = {
        [TYPE_BASE] = true,
        [TYPE_ENUM] = true,
        [TYPE_POINTER] = true,
    };

    if (lhs == TYPE_ID_NONE || rhs == TYPE_ID_NONE) {
        return false;
    }

    Type *lhs_type = &table->entries[lhs];
    Type *rhs_type = &table->entries[rhs];

    if (!lut[lhs_type->kind] || !lut[rhs_type->kind]) {
        return false;
    }

    if (lhs == rhs) {
        return true;
    }

    if (type_is_kind(table, lhs, TYPE_ENUM)) {
        return rhs = table->entries[lhs].as.enum_type.underlying_type_id;
    }

    if (type_is_kind(table, rhs, TYPE_ENUM)) {
        return lhs = table->entries[rhs].as.enum_type.underlying_type_id;
    }

    if (type_is_unsigned_int(builtins, lhs) && type_is_unsigned_int(builtins, rhs)) {
        return true;
    }

    if (type_is_signed_int(builtins, lhs) && type_is_signed_int(builtins, rhs)) {
        return true;
    }

    if (type_is_float(builtins, lhs) && type_is_float(builtins, rhs)) {
        return true;
    }

    return false;
}

ScopeId type_get_scope_id(Workspace *ws, const Type *type) {
    switch (type->kind) {
    case TYPE_ARRAY:
        return ws->builtin_scopes.array_members;

    case TYPE_SLICE:
        return ws->builtin_scopes.slice_members;

    default: {
        if (type->flags & TYPE_FLAG_ANY) {
            return ws->builtin_scopes.any_members;
        }

        SymbolId id = type->symbol_id;

        if (id == GLOBAL_SYMBOL_ID_NONE) {
            return GLOBAL_SCOPE_ID_NONE;
        }

        if (!resolve_symbol(ws, id)) {
            return GLOBAL_SCOPE_ID_NONE;
        }

        return symbol_get_members_scope(&ws->global_symbol_table.symbols[id]);
    }
    }
}
