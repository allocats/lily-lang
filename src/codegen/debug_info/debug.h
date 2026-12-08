#ifndef LILY_CODEGEN_DEBUG_INFO_H
#define LILY_CODEGEN_DEBUG_INFO_H

#include "codegen/debug_info/types.h"
#include "codegen/types.h"
#include <llvm-c/Types.h>

// init: call this once per file, before compiling the file
void debug_context_init(DebugCtx *ctx, CodegenCtx *codegen_ctx, File *file);

// destroys: call this once per file, after compiling the file
void debug_context_finalize(DebugCtx *ctx);

void debug_context_enter_function(DebugCtx *ctx, Symbol *symbol);

// enter a new lexical scope: use the return value to exit the scope
// (let the stack be our linked list lol)
LLVMMetadataRef debug_context_enter_scope(DebugCtx *ctx, u32 token_index);

// exit a lexical scope
void debug_context_exit_scope(DebugCtx *ctx, LLVMMetadataRef previous);

// positions the context (line, column) to the token in source
void debug_context_set_position(DebugCtx *ctx, u32 token_index);

// create a debug function
void debug_context_create_function(
    CodegenCtx *ctx,
    TypeId *params,
    u32 param_count,
    TypeId return_type,
    str8 name,
    str8 mangled_name,
    LLVMValueRef fn
);

// finalize the debug function: call this after the block
void debug_context_finalize_function(CodegenCtx *ctx);

void debug_context_create_variable(CodegenCtx *ctx, AstNode *node, LLVMValueRef address, u32 alignment);

void debug_context_create_statement(CodegenCtx *ctx, AstNode *node);

// types
LLVMMetadataRef type_to_dwarf_type(CodegenCtx *ctx, TypeId id);

#endif // !LILY_CODEGEN_DEBUG_INFO_H
