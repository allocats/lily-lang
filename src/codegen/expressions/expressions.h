#ifndef LILY_CODEGEN_EXPRESSIONS_H
#define LILY_CODEGEN_EXPRESSIONS_H

#include "codegen/types.h"

LLVMValueRef codegen_expression(CodegenCtx *ctx, AstNode *node);
LLVMValueRef codegen_implicit_cast(CodegenCtx *ctx, AstNode *node, TypeId from, TypeId to, LLVMValueRef value);

#endif // !LILY_CODEGEN_EXPRESSIONS_H
