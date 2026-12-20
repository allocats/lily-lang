#include "codegen/types/types.h"
#include "ast/types.h"
#include "codegen/types.h"
#include "symbols/symbol/types.h"
#include "threadpool/types.h"
#include "types/builtins/types.h"
#include "types/entries/kinds.h"
#include "types/entries/types.h"
#include "utils/macros.h"
#include "utils/wrappers.h"

#include <assert.h>
#include <llvm-c/Core.h>
#include <llvm-c/Target.h>
#include <llvm-c/Types.h>
#include <string.h>

extern thread_local ThreadContext thread_context;

static LLVMTypeRef base_type_to_llvm_type(const TypeId id) {
    CodegenCtx *ctx = thread_context.codegen_ctx;

    const BuiltinTypeIds *builtins = &ctx->ws->builtin_types;

    if (builtins->type_void == id) {
        return LLVMVoidTypeInContext(ctx->llvm_ctx);
    }

    if (builtins->type_bool == id) {
        return LLVMInt1TypeInContext(ctx->llvm_ctx);
    }

    if (builtins->type_i8 == id || builtins->type_u8 == id || builtins->type_char == id) {
        return LLVMInt8TypeInContext(ctx->llvm_ctx);
    }

    if (builtins->type_i16 == id || builtins->type_u16 == id) {
        return LLVMInt16TypeInContext(ctx->llvm_ctx);
    }

    if (builtins->type_i32 == id || builtins->type_u32 == id) {
        return LLVMInt32TypeInContext(ctx->llvm_ctx);
    }

    if (builtins->type_i64 == id || builtins->type_u64 == id) {
        return LLVMInt64TypeInContext(ctx->llvm_ctx);
    }

    if (builtins->type_isize == id || builtins->type_usize == id) {
        u64 pointer_size = LLVMPointerSize(ctx->llvm_data_target) * 8;

        return LLVMIntTypeInContext(ctx->llvm_ctx, pointer_size);
    }

    if (builtins->type_f32 == id) {
        return LLVMFloatTypeInContext(ctx->llvm_ctx);
    }

    if (builtins->type_f64 == id) {
        return LLVMDoubleTypeInContext(ctx->llvm_ctx);
    }

    if (builtins->type_va_list == id) {
        return LLVMPointerTypeInContext(ctx->llvm_ctx, 0);
    }

    if (builtins->type_any == id) {
        LLVMTypeRef ptr_type = LLVMPointerTypeInContext(ctx->llvm_ctx, 0);
        LLVMTypeRef len_type = LLVMInt32TypeInContext(ctx->llvm_ctx);

        LLVMTypeRef fields[] = { ptr_type, len_type }; 

        return LLVMStructTypeInContext(ctx->llvm_ctx, fields, 2, 0);
    }

    UNREACHABLE("Invalid base type");
}

static LLVMTypeRef struct_type_to_llvm_type(TypeId id) {
    CodegenCtx *ctx = thread_context.codegen_ctx;

    const Type *type     = &ctx->ws->type_table.entries[id];
    const Symbol *symbol = &ctx->ws->global_symbol_table.symbols[type->symbol_id];

    // get the name
    str8 str = ctx->ws->global_string_interner.entries[symbol->name_id].str;
    char *name = strndup(str.ptr, str.len);

    LLVMTypeRef llvm_type = LLVMStructCreateNamed(ctx->llvm_ctx, name);

    // set this incase the field uses it (*foo)
    ctx->type_map[id] = llvm_type;

    const bool is_packed = symbol->flags & AST_FLAG_PACKED;

    u32 field_count = type->as.struct_type.field_count;

    LLVMTypeRef *llvm_field_types = lily_alloc(sizeof(LLVMTypeRef) * field_count);

    for (u32 i = 0; i < field_count; i += 1) {
        const TypeId field_type_id = type->as.struct_type.fields[i];

        LLVMTypeRef llvm_field_type = type_to_llvm_type(field_type_id);
        assert(llvm_field_type != null);

        llvm_field_types[i] = llvm_field_type;
    }

    LLVMStructSetBody(llvm_type, llvm_field_types, field_count, is_packed);

    lily_free(llvm_field_types);
    lily_free(name);

    return llvm_type;
}

static LLVMTypeRef union_type_to_llvm_type(TypeId id) {
    CodegenCtx *ctx = thread_context.codegen_ctx;

    const Type *type     = &ctx->ws->type_table.entries[id];
    const Symbol *symbol = &ctx->ws->global_symbol_table.symbols[type->symbol_id];

    // get the name
    str8 str = ctx->ws->global_string_interner.entries[symbol->name_id].str;
    char *name = strndup(str.ptr, str.len);

    LLVMTypeRef llvm_type = LLVMStructCreateNamed(ctx->llvm_ctx, name);

    // set this incase the field uses it (*foo)
    ctx->type_map[id] = llvm_type;

    const bool is_packed = symbol->flags & AST_FLAG_PACKED;

    u32 element_bytes      = type->alignment > 8 ? 8 : type->alignment;
    LLVMTypeRef element    = LLVMIntTypeInContext(ctx->llvm_ctx, element_bytes * 8);
    LLVMTypeRef byte_array = LLVMArrayType2(element, type->size / element_bytes);

    LLVMStructSetBody(llvm_type, &byte_array, 1, is_packed);

    lily_free(name);

    return llvm_type;
}

static LLVMTypeRef slice_type_to_llvm_type(void) {
    CodegenCtx *ctx = thread_context.codegen_ctx;

    LLVMTypeRef ptr_type = LLVMPointerTypeInContext(ctx->llvm_ctx, 0);
    LLVMTypeRef len_type = LLVMInt64TypeInContext(ctx->llvm_ctx);

    LLVMTypeRef fields[] = { ptr_type, len_type }; 

    return LLVMStructTypeInContext(ctx->llvm_ctx, fields, 2, 0);
}

LLVMTypeRef type_to_llvm_type(TypeId id) {
    CodegenCtx *ctx = thread_context.codegen_ctx;

    if (ctx->type_map[id] != null) {
        return ctx->type_map[id];
    }

    const TypeTable *table = &ctx->ws->type_table;
    const Type *type       = &table->entries[id];

    switch (type->kind) {
    case TYPE_BASE:
        return ctx->type_map[id] = base_type_to_llvm_type(id);

    case TYPE_ARRAY:
        return ctx->type_map[id] = LLVMArrayType2(type_to_llvm_type(type->as.array_type.element_id), type->as.array_type.size);

    case TYPE_POINTER:
        return ctx->type_map[id] = LLVMPointerType(type_to_llvm_type(type->as.pointer_type.pointee_id), 0);

    case TYPE_ENUM:
        return ctx->type_map[id] = type_to_llvm_type(type->as.enum_type.underlying_type_id);

    case TYPE_STRUCT:
        return ctx->type_map[id] = struct_type_to_llvm_type(id);

    case TYPE_UNION:
        return ctx->type_map[id] = union_type_to_llvm_type(id);

    case TYPE_SLICE:
        return ctx->type_map[id] = slice_type_to_llvm_type();

    default:
        UNREACHABLE("Invalid type %s", TYPE_KIND_STRINGS[type->kind]);
    }
}

inline bool type_is_slice(CodegenCtx *ctx, TypeId id) {
    return ctx->ws->type_table.entries[id].kind == TYPE_SLICE;
}

bool type_is_large(CodegenCtx *ctx, LLVMTypeRef type) {
    LLVMTypeKind kind = LLVMGetTypeKind(type);

    if (kind != LLVMArrayTypeKind && kind != LLVMStructTypeKind) {
        return false;
    }

    u64 size = LLVMABISizeOfType(ctx->llvm_data_target, type);

    return size >= 128;
}
