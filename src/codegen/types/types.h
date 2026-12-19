#ifndef LILY_CODEGEN_TYPES_TYPES_H
#define LILY_CODEGEN_TYPES_TYPES_H

#include "codegen/types.h"
#include "ids.h"

#include <llvm-c/Types.h>

LLVMValueRef codegen_type_table(CodegenCtx *ctx);

LLVMTypeRef type_to_llvm_type(TypeId id);

bool type_is_slice(CodegenCtx *ctx, TypeId id);
bool type_is_large(CodegenCtx *ctx, LLVMTypeRef type);

#endif // !LILY_CODEGEN_TYPES_TYPES_H
