#ifndef LILY_CODEGEN_DECLARATIONS_H
#define LILY_CODEGEN_DECLARATIONS_H

#include "codegen/types.h"
#include <llvm-c/Types.h>

LLVMValueRef codegen_function_signature(CodegenCtx *ctx, SymbolId symbol_id);

LLVMValueRef codegen_function(CodegenCtx *ctx, const AstNode *node);
LLVMValueRef codegen_global_variable(CodegenCtx *ctx, const AstNode *node);

#endif // !LILY_CODEGEN_DECLARATIONS_H
