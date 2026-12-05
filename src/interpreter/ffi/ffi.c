#include "interpreter/ffi/ffi.h"
#include "ast/types.h"
#include "interpreter/value/types.h"
#include "interpreter/value/value.h"
#include "types/entries/entries.h"
#include "utils/macros.h"
#include "utils/wrappers.h"
#include "workspace/types.h"

#include <dlfcn.h>
#include <ffi.h>
#include <stdio.h>

static CompileTimeValue ffi_result_to_value(Workspace *workspace, TypeId id, const void *result);

CompileTimeValue call_foreign_function(Workspace *workspace, Symbol *symbol, CompileTimeValue *args, u32 arg_count) {
    str8 name = workspace->global_string_interner.entries[symbol->name_id].str;

    char *copy = lily_alloc(name.len + 1);

    snprintf(copy, name.len + 1, "%.*s", STR8_FMT(name));

    void *handle = dlopen(null, RTLD_NOW);

    if (!handle) {
        lily_free(copy);

        return MAKE_ERROR();
    }

    void *function = dlsym(handle, copy);

    if (!function) {
        dlclose(handle);
        lily_free(copy);

        return MAKE_ERROR();
    }

    TypeId return_type_id = symbol->as.function_symbol.return_type_id;

    ffi_cif cif;
    ffi_type *argument_types[arg_count];
    ffi_type *return_type = type_id_to_ffi(workspace, return_type_id);

    for (u32 i = 0; i < arg_count; i += 1) {
        SymbolId parameter_id    = symbol->as.function_symbol.parameters[i];
        Symbol *parameter_symbol = &workspace->global_symbol_table.symbols[parameter_id];

        argument_types[i] = type_id_to_ffi(workspace, parameter_symbol->as.parameter_symbol.type_id);

        if (!argument_types[i]) {
            dlclose(handle);
            lily_free(copy);

            return MAKE_ERROR();
        }
    }

    ffi_status ok;

    if (symbol->flags & AST_FLAG_VARIADIC) {
        u32 fixed_count = symbol->as.function_symbol.parameter_count - 1;

        ok = ffi_prep_cif_var(&cif, FFI_DEFAULT_ABI, fixed_count, arg_count, return_type, argument_types);
    } else {
        ok = ffi_prep_cif(&cif, FFI_DEFAULT_ABI, arg_count, return_type, argument_types);
    }

    if (ok != FFI_OK) {
        printf("Failed to run function!\n");

        dlclose(handle);
        lily_free(copy);

        return MAKE_ERROR();
    }

    void *argument_values[arg_count];

    for (u32 i = 0; i < arg_count; i += 1) {
        CompileTimeValue arg = args[i];

        switch (arg.kind) {
        case COMPILE_TIME_ERROR: {
            return MAKE_ERROR();
        }

        case COMPILE_TIME_INTEGER: {
            argument_values[i] = &arg.as.integer;
        } break;

        case COMPILE_TIME_FLOATING: {
            argument_values[i] = &arg.as.floating;
        } break;

        case COMPILE_TIME_CHARACTER: {
            argument_values[i] = &arg.as.character;
        } break;

        case COMPILE_TIME_BOOLEAN: {
            argument_values[i] = &arg.as.boolean;
        } break;

        case COMPILE_TIME_STRING: {
            str8 str = workspace->global_string_interner.entries[arg.as.string].str;

            argument_values[i] = strndup(str.ptr, str.len);
        } break;

        default:
            UNREACHABLE("Void || Pointer");
        }
    }

    ffi_arg returned_result;

    ffi_call(&cif, FFI_FN(function), &returned_result, argument_values);

    dlclose(handle);

    lily_free(copy);

    return ffi_result_to_value(workspace, return_type_id, &returned_result);
}

static CompileTimeValue ffi_result_to_value(Workspace *workspace, TypeId id, const void *result) {
    CompileTimeValue value = {0};
    value.kind             = COMPILE_TIME_ERROR;

    if (id == workspace->builtin_types.type_void) {
        return MAKE_VOID();
    }

    if (type_is_kind(&workspace->type_table, id, TYPE_POINTER)) {
        void *pointer = *(void *const *)result;

        value.kind            = COMPILE_TIME_POINTER;
        value.as.pointer.kind = pointer ? CT_POINTER_HOST : CT_POINTER_NULL;

        if (pointer) {
            value.as.pointer.as.host = pointer;
        }

        return value;
    }

    if (id == workspace->builtin_types.type_f32) {
        return MAKE_VALUE(COMPILE_TIME_FLOATING, *(const float *)result);
    }

    if (id == workspace->builtin_types.type_f64) {
        return MAKE_VALUE(COMPILE_TIME_FLOATING, *(const double *)result);
    }

    if (
        id == workspace->builtin_types.type_i64 || id == workspace->builtin_types.type_isize ||
        id == workspace->builtin_types.type_u64 || id == workspace->builtin_types.type_usize
    ) {
        return MAKE_VALUE(COMPILE_TIME_INTEGER, *(const i64 *)result);
    }

    if (id == workspace->builtin_types.type_bool) {
        return MAKE_VALUE(COMPILE_TIME_BOOLEAN, (bool)*(const ffi_arg *)result != 0);

    } else if (id == workspace->builtin_types.type_char) {
        return MAKE_VALUE(COMPILE_TIME_CHARACTER, (char)*(const ffi_arg *)result);

    } else if (id == workspace->builtin_types.type_i8) {
        return MAKE_VALUE(COMPILE_TIME_INTEGER, (i8) * (const ffi_arg *)result);

    } else if (id == workspace->builtin_types.type_i16) {
        return MAKE_VALUE(COMPILE_TIME_INTEGER, (i16) * (const ffi_arg *)result);

    } else if (id == workspace->builtin_types.type_i32) {
        return MAKE_VALUE(COMPILE_TIME_INTEGER, (i32) * (const ffi_arg *)result);

    } else if (id == workspace->builtin_types.type_u8) {
        return MAKE_VALUE(COMPILE_TIME_INTEGER, (u8) * (const ffi_arg *)result);

    } else if (id == workspace->builtin_types.type_u16) {
        return MAKE_VALUE(COMPILE_TIME_INTEGER, (u16) * (const ffi_arg *)result);

    } else if (id == workspace->builtin_types.type_u32) {
        return MAKE_VALUE(COMPILE_TIME_INTEGER, (u32) * (const ffi_arg *)result);
    }

    return value;
}
