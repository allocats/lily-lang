#include "types/conversions/conversions.h"
#include "ids.h"
#include "types/conversions/types.h"
#include "types/entries/kinds.h"
#include "types/entries/types.h"

TypeConversion types_implicit_conversion(TypeTable *table, BuiltinTypeIds *builtins, TypeId from, TypeId to) {
    if (from == TYPE_ID_NONE || to == TYPE_ID_NONE) {
        return TYPE_CONVERSION_IMPOSSIBLE;
    }

    if (from == to) {
        return TYPE_CONVERSION_NONE;
    }

    if (to == builtins->type_any) {
        return TYPE_CONVERSION_TO_ANY;
    }

    Type *from_type = &table->entries[from];
    Type *to_type   = &table->entries[to];

    // if (from_type->kind == TYPE_ARRAY && to_type->kind == TYPE_SLICE) {
    //     if (from_type->as.array_type.element_id == to_type->as.slice_type.element_id) {
    //         return TYPE_CONVERSION_ARRAY_TO_SLICE;
    //     }
    //
    //     return TYPE_CONVERSION_IMPOSSIBLE;
    // }

    if (from_type->kind == TYPE_POINTER && to_type->kind ==  TYPE_POINTER) {
        if (from_type->as.pointer_type.pointee_id == builtins->type_void) {
            return TYPE_CONVERSION_POINTER;
        }

        if (to_type->as.pointer_type.pointee_id == builtins->type_void) {
            return TYPE_CONVERSION_POINTER;
        }

        return TYPE_CONVERSION_IMPOSSIBLE;
    }

    if (from_type->flags & TYPE_FLAG_INTEGER && to_type->flags & TYPE_FLAG_INTEGER) {
        bool from_is_signed = from_type->flags & TYPE_FLAG_SIGNED;
        bool to_is_signed   = to_type->flags & TYPE_FLAG_SIGNED;

        if (from_is_signed == to_is_signed) {
            if (from_type->size <= to_type->size) {
                return TYPE_CONVERSION_INTEGER_WIDEN;
            }

            return TYPE_CONVERSION_IMPOSSIBLE;
        }

        if (to_is_signed && !from_is_signed) {
            if (from_type->size < to_type->size) {
                return TYPE_CONVERSION_INTEGER_WIDEN;
            }

            return TYPE_CONVERSION_IMPOSSIBLE;
        }

        return TYPE_CONVERSION_IMPOSSIBLE;
    }

    if (from_type->flags & TYPE_FLAG_FLOATING && to_type->flags & TYPE_FLAG_FLOATING) {
        if (from_type->size <= to_type->size) {
            return TYPE_CONVERSION_FLOAT_WIDEN;
        }

        return TYPE_CONVERSION_IMPOSSIBLE;
    }

    return TYPE_CONVERSION_IMPOSSIBLE;
}
