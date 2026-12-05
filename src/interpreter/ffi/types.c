#include "driver/types.h"
#include "types/entries/entries.h"
#include "types/table/types.h"
#include "utils/macros.h"
#include "workspace/types.h"

#include <ffi.h>

extern Driver driver;

static ffi_type *base_type_to_ffi(Workspace *workspace, TypeId id);
static ffi_type *struct_type_to_ffi(Workspace *workspace, Type *type);

ffi_type *type_id_to_ffi(Workspace *workspace, TypeId id) {
    Type *type = &workspace->type_table.entries[id];

    switch (type->kind) {
    case TYPE_BASE:
        return base_type_to_ffi(workspace, id);

    case TYPE_STRUCT:
        return struct_type_to_ffi(workspace, type);

    default:
        UNREACHABLE("libffi type");
    }
}

static ffi_type *base_type_to_ffi(Workspace *workspace, TypeId id) {
    if (type_is_kind(&workspace->type_table, id, TYPE_POINTER)) {
        return &ffi_type_pointer;
    }

    // ===== void =====

    if (id == workspace->builtin_types.type_void) {
        return &ffi_type_sint8;
    }

    // ===== signed integers =====

    if (id == workspace->builtin_types.type_i8 || id == workspace->builtin_types.type_bool) {
        return &ffi_type_sint8;
    }

    if (id == workspace->builtin_types.type_i16) {
        return &ffi_type_sint16;
    }

    if (id == workspace->builtin_types.type_i32) {
        return &ffi_type_sint32;
    }

    if (id == workspace->builtin_types.type_i64 || id == workspace->builtin_types.type_isize) {
        return &ffi_type_sint64;
    }

    // ===== unsigned integers =====

    if (id == workspace->builtin_types.type_u8 || id == workspace->builtin_types.type_char) {
        return &ffi_type_uint8;
    }

    if (id == workspace->builtin_types.type_u16) {
        return &ffi_type_uint16;
    }

    if (id == workspace->builtin_types.type_u32) {
        return &ffi_type_uint32;
    }

    if (id == workspace->builtin_types.type_u64 || id == workspace->builtin_types.type_usize) {
        return &ffi_type_uint64;
    }

    // ===== floating =====

    if (id == workspace->builtin_types.type_f32) {
        return &ffi_type_float;
    }

    if (id == workspace->builtin_types.type_f64) {
        return &ffi_type_double;
    }

    return null;
}

static ffi_type *struct_type_to_ffi(Workspace *workspace, Type *type) {
    u32 count = type->as.struct_type.field_count;

    ffi_type *result  = arena_alloc(&driver.scratch_arena, sizeof(*result));
    ffi_type **fields = arena_alloc(&driver.scratch_arena, sizeof(*fields) * (count + 1));

    for (u32 i = 0; i < count; i += 1) {
        fields[i] = type_id_to_ffi(workspace, type->as.struct_type.fields[i]);

        if (!fields[i]) {
            return null;
        }
    }

    fields[count] = null;

    result->size      = 0;
    result->alignment = 0;
    result->type      = FFI_TYPE_STRUCT;
    result->elements  = fields;

    return result;
}
