#include "codegen/types.h"
#include "codegen/debug_info/debug.h"
#include "codegen/debug_info/types.h"
#include "codegen/types/types.h"
#include "symbols/symbol/types.h"
#include "types/entries/entries.h"
#include "types/entries/kinds.h"
#include "types/table/types.h"
#include "utils/types.h"

#include <assert.h>
#include <dwarf.h>
#include <llvm-c/DebugInfo.h>
#include <llvm-c/Target.h>
#include <llvm-c/Types.h>

// ===== base types =====
static LLVMMetadataRef base_to_dwarf(CodegenCtx *ctx, Type *type);
static LLVMDWARFTypeEncoding base_get_encoding(CodegenCtx *ctx, TypeId id);

// ===== pointer types =====
static LLVMMetadataRef pointer_to_dwarf(CodegenCtx *ctx, Type *type);

// ===== struct types =====
static LLVMMetadataRef struct_to_dwarf(CodegenCtx *ctx, Type *type);

/* 
 *
 * ===========================================
 *
 *               Type Dispatcher
 *
 * ===========================================
 * 
 */

LLVMMetadataRef type_to_dwarf_type(CodegenCtx *ctx, TypeId id) {
    DebugCtx *dbg_ctx = ctx->debug_ctx;

    if (dbg_ctx->type_map[id]) {
        return dbg_ctx->type_map[id];
    }

    Type *type = &ctx->ws->type_table.entries[id];

    switch (type->kind) {
    case TYPE_BASE:
        return dbg_ctx->type_map[id] = base_to_dwarf(ctx, type);

    case TYPE_POINTER:
        return dbg_ctx->type_map[id] = pointer_to_dwarf(ctx, type);

    case TYPE_STRUCT:
        return dbg_ctx->type_map[id] = struct_to_dwarf(ctx, type);

    default:
        return dbg_ctx->type_map[id] = LLVMDIBuilderCreateUnspecifiedType(dbg_ctx->llvm_debug_builder, null, 0);
    }

    return null;
}

/* 
 *
 * ===========================================
 *
 *                 Base Types
 *
 * ===========================================
 * 
 */

static LLVMMetadataRef base_to_dwarf(CodegenCtx *ctx, Type *type) {
    SymbolId id    = type->symbol_id;
    Symbol *symbol = &ctx->ws->global_symbol_table.symbols[id];

    str8 name = ctx->ws->global_string_interner.entries[symbol->name_id].str;

    LLVMDWARFTypeEncoding encoding = base_get_encoding(ctx, symbol->as.type_symbol.type_id);

    encoding = encoding == U32_MAX ? 0 : encoding;

    return LLVMDIBuilderCreateBasicType(
        ctx->debug_ctx->llvm_debug_builder,
        name.ptr,
        name.len,
        type->size * 8,
        encoding,
        LLVMDIFlagZero
    );
}

static LLVMDWARFTypeEncoding base_get_encoding(CodegenCtx *ctx, TypeId id) {
    if (id == ctx->ws->builtin_types.type_void) {
        return DW_ATE_void;
    }

    if (id == ctx->ws->builtin_types.type_bool) {
        return DW_ATE_boolean;
    }

    if (id == ctx->ws->builtin_types.type_char) {
        return DW_ATE_unsigned_char;
    }

    if (id == ctx->ws->builtin_types.type_va_list) {
        return DW_ATE_unsigned_char;
    }

    if (type_is_unsigned_int(ctx->ws->builtin_types, id)) {
        return DW_ATE_unsigned;
    }

    if (type_is_signed_int(ctx->ws->builtin_types, id)) {
        return DW_ATE_signed;
    }

    if (type_is_float(ctx->ws->builtin_types, id)) {
        return DW_ATE_float;
    }

    return U32_MAX;
}

/* 
 *
 * ===========================================
 *
 *                Pointer Types
 *
 * ===========================================
 * 
 */

static LLVMMetadataRef pointer_to_dwarf(CodegenCtx *ctx, Type *type) {
    LLVMMetadataRef pointee_type = type_to_dwarf_type(ctx, type->as.pointer_type.pointee_id);

    return LLVMDIBuilderCreatePointerType(
        ctx->debug_ctx->llvm_debug_builder,
        pointee_type,
        type->size * 8,
        type->alignment * 8,
        0,
        null,
        0
    );
}

/* 
 *
 * ===========================================
 *
 *                Struct Types
 *
 * ===========================================
 * 
 */

static LLVMMetadataRef struct_to_dwarf(CodegenCtx *ctx, Type *type) {
    DebugCtx *dbg_ctx = ctx->debug_ctx;

    SymbolId id    = type->symbol_id;
    Symbol *symbol = &ctx->ws->global_symbol_table.symbols[id];

    LLVMTypeRef struct_llvm_type = type_to_llvm_type(symbol->as.struct_symbol.resolved_type_id);

    str8 name = ctx->ws->global_string_interner.entries[symbol->name_id].str;

    u32 field_count = type->as.struct_type.field_count;

    LLVMMetadataRef temp_struct_type = LLVMDIBuilderCreateReplaceableCompositeType(
        dbg_ctx->llvm_debug_builder,
        DW_TAG_structure_type,
        name.ptr,
        name.len,
        dbg_ctx->llvm_compile_unit,
        dbg_ctx->llvm_file,
        0,
        0,
        0,
        0,
        LLVMDIFlagFwdDecl,
        "",
        0
    );

    LLVMMetadataRef field_types[field_count];

    for (u32 i = 0; i < field_count; i += 1) {
        SymbolId field_id    = symbol->as.struct_symbol.fields[i];
        Symbol *field_symbol = &ctx->ws->global_symbol_table.symbols[field_id];

        TypeId field_type_id = field_symbol->as.field_symbol.type_id;
        Type *field_type     = &ctx->ws->type_table.entries[field_type_id];

        str8 field_name = ctx->ws->global_string_interner.entries[field_symbol->name_id].str;

        u64 offset = LLVMOffsetOfElement(ctx->llvm_data_target, struct_llvm_type, i);

        field_types[i] = LLVMDIBuilderCreateMemberType(
            dbg_ctx->llvm_debug_builder,
            temp_struct_type,
            field_name.ptr,
            field_name.len,
            dbg_ctx->llvm_file,
            0,
            field_type->size * 8,
            field_type->alignment * 8,
            offset * 8,
            LLVMDIFlagZero,
            type_to_dwarf_type(ctx, field_type_id)
        );
    }

    LLVMMetadataRef struct_type = LLVMDIBuilderCreateStructType(
        dbg_ctx->llvm_debug_builder,
        dbg_ctx->llvm_scope,
        name.ptr,
        name.len,
        dbg_ctx->llvm_file,
        0,
        type->size * 8,
        type->alignment * 8,
        LLVMDIFlagZero,
        null,
        field_types,
        field_count,
        0,
        null,
        "",
        0
    );

    LLVMMetadataReplaceAllUsesWith(temp_struct_type, struct_type);

    return struct_type;
}
