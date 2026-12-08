#include "codegen/debug_info/debug.h"
#include "codegen/debug_info/types.h"
#include "codegen/types.h"
#include "utils/types.h"

#include <llvm-c/Core.h>
#include <llvm-c/DebugInfo.h>
#include <llvm-c/Types.h>
#include <string.h>

/*
 *  ====================================
 *
 *              Creation
 *
 *  ====================================
 */

void debug_context_init(DebugCtx *ctx, CodegenCtx *codegen_ctx, File *file) {
    ctx->is_debug_enabled = !codegen_ctx->is_release_mode;

    if (!ctx->is_debug_enabled) {
        return;
    }

    if (ctx->type_map == null) {
        ctx->type_map = lily_calloc(codegen_ctx->ws->type_table.entry_count, sizeof(LLVMMetadataRef));
    } else {
        memset(ctx->type_map, 0, codegen_ctx->ws->type_table.entry_count * sizeof(LLVMMetadataRef));
    }

    LLVMModuleRef module = codegen_ctx->llvm_module;

    ctx->file          = file;
    ctx->buffer_cursor = file->buffer.ptr;

    ctx->line   = 1;
    ctx->column = 1;

    char *path_end   = file->path.ptr + file->path.len;
    char *last_slash = path_end;

    while (last_slash > file->path.ptr && *(last_slash - 1) != '/') {
        last_slash -= 1;
    }

    str8 file_name = {
        .ptr = last_slash,
        .len = path_end - last_slash
    };

    str8 file_path = {
        .ptr = file->path.ptr,
        .len = last_slash - file->path.ptr
    };

    ctx->llvm_debug_builder = LLVMCreateDIBuilder(module);

    ctx->llvm_file = LLVMDIBuilderCreateFile(
        ctx->llvm_debug_builder,
        file_name.ptr,
        file_name.len,
        file_path.ptr,
        file_path.len
    );

    ctx->llvm_compile_unit = LLVMDIBuilderCreateCompileUnit(
        ctx->llvm_debug_builder,
        LLVMDWARFSourceLanguageC,
        ctx->llvm_file,
        "lily",
        4,
        false,
        "",
        0,
        0,
        "",
        0,
        LLVMDWARFEmissionFull,
        0,
        0,
        0,
        "",
        0,
        "",
        0
    );

    ctx->llvm_scope = ctx->llvm_compile_unit;

    LLVMTypeRef i32_type = LLVMInt32TypeInContext(codegen_ctx->llvm_ctx);

    LLVMMetadataRef debug_info_version = LLVMValueAsMetadata(LLVMConstInt(i32_type, LLVMDebugMetadataVersion(), 0));
    LLVMAddModuleFlag(module, LLVMModuleFlagBehaviorWarning, "Debug Info Version", 18, debug_info_version);

    LLVMMetadataRef dwarf_version = LLVMValueAsMetadata(LLVMConstInt(i32_type, 5, 0));
    LLVMAddModuleFlag(module, LLVMModuleFlagBehaviorWarning, "Dwarf Version", 15, dwarf_version);
}

/*
 *  ====================================
 *
 *              Finalization
 *
 *  ====================================
 */

void debug_context_finalize(DebugCtx *ctx) {
    if (!ctx->is_debug_enabled) {
        return;
    }

    LLVMDIBuilderFinalize(ctx->llvm_debug_builder);
    LLVMDisposeDIBuilder(ctx->llvm_debug_builder);
}

/*
 *  ====================================
 *
 *               Functions
 *
 *  ====================================
 */

void debug_context_create_function(
    CodegenCtx *ctx,
    TypeId *params,
    u32 param_count,
    TypeId return_type,
    str8 name,
    str8 mangled_name,
    LLVMValueRef fn
) {
    DebugCtx *dbg_ctx = ctx->debug_ctx;

    u32 types_count = param_count + 1;

    LLVMMetadataRef types[types_count];

    types[0] = type_to_dwarf_type(ctx, return_type);

    for (u32 i = 0; i < param_count; i += 1) {
        types[i + 1] = type_to_dwarf_type(ctx, params[i]);
    }

    LLVMMetadataRef fn_type = LLVMDIBuilderCreateSubroutineType(
        dbg_ctx->llvm_debug_builder,
        dbg_ctx->llvm_file,
        types,
        types_count,
        LLVMDIFlagZero
    );

    LLVMMetadataRef subprogram = LLVMDIBuilderCreateFunction(
        dbg_ctx->llvm_debug_builder,
        dbg_ctx->llvm_scope,
        name.ptr,
        name.len,
        mangled_name.ptr,
        mangled_name.len,
        dbg_ctx->llvm_file,
        dbg_ctx->line,
        fn_type,
        0,
        1,
        dbg_ctx->line,
        LLVMDIFlagZero,
        false
    );

    LLVMSetSubprogram(fn, subprogram);
    dbg_ctx->llvm_scope       = subprogram;
    dbg_ctx->current_function = subprogram;
}

void debug_context_finalize_function(CodegenCtx *ctx) {
    LLVMDIBuilderFinalizeSubprogram(ctx->debug_ctx->llvm_debug_builder, ctx->debug_ctx->current_function);
    ctx->debug_ctx->llvm_scope = ctx->debug_ctx->llvm_compile_unit;
}

/*
 *  ====================================
 *
 *               Variables
 *
 *  ====================================
 */

void debug_context_create_variable(CodegenCtx *ctx, AstNode *node, LLVMValueRef address, u32 alignment) {
    DebugCtx *dbg_ctx = ctx->debug_ctx;

    debug_context_set_position(dbg_ctx, node->tokens.start);

    str8 name = ctx->ws->global_string_interner.entries[node->as.variable_decl.name].str;

    LLVMMetadataRef variable = LLVMDIBuilderCreateAutoVariable(
        dbg_ctx->llvm_debug_builder,
        dbg_ctx->llvm_scope,
        name.ptr,
        name.len,
        dbg_ctx->llvm_file,
        dbg_ctx->line,
        type_to_dwarf_type(ctx, node->resolved_type_id),
        true,
        LLVMDIFlagZero,
        alignment * 8
    );

    LLVMMetadataRef location = LLVMDIBuilderCreateDebugLocation(
        ctx->llvm_ctx,
        dbg_ctx->line,
        dbg_ctx->column,
        dbg_ctx->llvm_scope,
        null
    );

    LLVMDIBuilderInsertDeclareRecordAtEnd(
        dbg_ctx->llvm_debug_builder,
        address,
        variable,
        LLVMDIBuilderCreateExpression(dbg_ctx->llvm_debug_builder, null, 0),
        location,
        ctx->declarations_block
    );
}

/*
 *  ====================================
 *
 *               Statements
 *
 *  ====================================
 */

void debug_context_create_statement(CodegenCtx *ctx, AstNode *node) {
    debug_context_set_position(ctx->debug_ctx, node->tokens.start);

    LLVMMetadataRef location = LLVMDIBuilderCreateDebugLocation(
        ctx->llvm_ctx,
        ctx->debug_ctx->line,
        ctx->debug_ctx->column,
        ctx->debug_ctx->llvm_scope,
        null
    );

    LLVMSetCurrentDebugLocation2(ctx->llvm_builder, location);
}

/*
 *  ====================================
 *
 *               Scopes
 *
 *  ====================================
 */

LLVMMetadataRef debug_context_enter_scope(DebugCtx *ctx, u32 token_index) {
    if (!ctx->is_debug_enabled) {
        return null;
    }

    debug_context_set_position(ctx, token_index);

    LLVMMetadataRef scope = ctx->llvm_scope;

    ctx->llvm_scope = LLVMDIBuilderCreateLexicalBlock(
        ctx->llvm_debug_builder,
        scope,
        ctx->llvm_file,
        ctx->line,
        ctx->column
    );

    return scope;
}

void debug_context_exit_scope(DebugCtx *ctx, LLVMMetadataRef previous) {
    if (!ctx->is_debug_enabled) {
        return;
    }

    ctx->llvm_scope = previous;
}

/*
 *  ====================================
 *
 *               Helpers
 *
 *  ====================================
 */

void debug_context_set_position(DebugCtx *ctx, u32 token_index) {
    if (!ctx->is_debug_enabled) {
        return;
    }

    Token token = ctx->file->tokens.items[token_index];

    char *buffer_start = ctx->file->buffer.ptr;
    char *token_start  = buffer_start + token.start;

    if (ctx->buffer_cursor < token_start) {
        while (ctx->buffer_cursor < token_start) {
            if (*ctx->buffer_cursor == '\n') {
                ctx->line += 1;
                ctx->column = 1;
            } else {
                ctx->column += 1;
            }

            ctx->buffer_cursor += 1;
        }
    } else {
        while (ctx->buffer_cursor > token_start) {
            ctx->buffer_cursor -= 1;

            if (*ctx->buffer_cursor == '\n') {
                ctx->line -= 1;
            }
        }

        char *line_start = ctx->buffer_cursor;

        while (line_start > buffer_start && *(line_start - 1) != '\n') {
            line_start -= 1;
        }

        ctx->column = (u32)(ctx->buffer_cursor - line_start) + 1;
    }
}
