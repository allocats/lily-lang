#include "types/info/info.h"
#include "ast/types.h"
#include "types/entries/entries.h"
#include "types/entries/kinds.h"
#include "types/entries/types.h"
#include "types/info/types.h"
#include "types/table/table.h"
#include "utils/macros.h"
#include "utils/types.h"
#include "workspace/types.h"

static TypeInfo *base_to_info(Workspace *ws, Type *type);
static TypeInfo *pointer_to_info(Workspace *ws, Type *type);
static TypeInfo *array_to_info(Workspace *ws, Type *type);
static TypeInfo *slice_to_info(Workspace *ws, Type *type);

static TypeInfoKind get_kind(Workspace *ws, Type *type);

TypeInfo *type_info_from_entry(Workspace *ws, Type *type) {
    switch (type->kind) {
    case TYPE_BASE: {
        return base_to_info(ws, type);
    }

    case TYPE_POINTER: {
        return pointer_to_info(ws, type);
    }

    case TYPE_ARRAY: {
        return array_to_info(ws, type);
    }

    case TYPE_SLICE: {
        return slice_to_info(ws, type);
    }

    default: {
        printf("TypeInfo: Not yet supported %s\n", TYPE_KIND_STRINGS[type->kind]);
        return null;
    }
    }
}

static TypeInfo *base_to_info(Workspace *ws, Type *type) {
    TypeInfo *info = arena_alloc(&ws->type_table.gpa, sizeof(TypeInfo));

    info->kind = get_kind(ws, type);
    info->size = type->size;
    info->alignment = type->alignment;

    Symbol *symbol = &ws->global_symbol_table.symbols[type->symbol_id];

    info->name = ws->global_string_interner.entries[symbol->name_id].str;

    switch (info->kind) {
    case TYPE_INFO_KIND_INTEGER: {
        if (type->flags & TYPE_FLAG_SIGNED) {
            info->variant.integer.is_signed = true; 
        }

        break;
    } 

    default:
        break;
    }

    return info;
}

static TypeInfo *pointer_to_info(Workspace *ws, Type *type) {
    TypeInfo *info = arena_alloc(&ws->type_table.gpa, sizeof(TypeInfo));

    info->kind = TYPE_INFO_KIND_POINTER;
    info->name = STR8_FROM_CSTR("type.pointer");
    info->size = type->size;
    info->alignment = type->alignment;
    info->variant.pointer.pointee = type->as.pointer_type.pointee_id;

    return info;
}

static TypeInfo *array_to_info(Workspace *ws, Type *type) {
    TypeInfo *info = arena_alloc(&ws->type_table.gpa, sizeof(TypeInfo));

    info->kind = TYPE_INFO_KIND_ARRAY;
    info->name = STR8_FROM_CSTR("type.array");
    info->size = type->size;
    info->alignment = type->alignment;
    info->variant.array.element = type->as.array_type.element_id;

    return info;
}

static TypeInfo *slice_to_info(Workspace *ws, Type *type) {
    TypeInfo *info = arena_alloc(&ws->type_table.gpa, sizeof(TypeInfo));

    info->kind = TYPE_INFO_KIND_SLICE;
    info->name = STR8_FROM_CSTR("type.slice");
    info->size = type->size;
    info->alignment = type->alignment;
    info->variant.slice.element = type->as.slice_type.element_id;

    return info;
}

/*
 *  ====================================================
 *
 *              Enum (TypeInfoKind) Helper
 *
 *  ====================================================
 */

static TypeInfoKind get_kind(Workspace *ws, Type *type) {
    TypeKind kind = type->kind;

    switch (kind) {
    case TYPE_BASE: {
        TypeId id = type_get_id(&ws->type_table, type); 

        if (type_is_int(&ws->builtin_types, id)) {
            return TYPE_INFO_KIND_INTEGER;
        }

        if (type_is_float(&ws->builtin_types, id)) {
            return TYPE_INFO_KIND_FLOATING;
        }

        if (id == ws->builtin_types.type_bool) {
            return TYPE_INFO_KIND_BOOL;
        }

        if (id == ws->builtin_types.type_void) {
            return TYPE_INFO_KIND_VOID;
        }

        return TYPE_INFO_KIND_VOID;
    }

    case TYPE_ARRAY: {
        return TYPE_INFO_KIND_ARRAY;
    }

    case TYPE_SLICE: {
        return TYPE_INFO_KIND_SLICE;
    }

    case TYPE_POINTER: {
        return TYPE_INFO_KIND_POINTER;
    }

    default: {
        UNREACHABLE("Not yet supported %s", TYPE_KIND_STRINGS[type->kind]);
    }
    }
}
