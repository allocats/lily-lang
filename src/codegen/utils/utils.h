#ifndef LILY_CODEGEN_UTILS_H
#define LILY_CODEGEN_UTILS_H

#include "codegen/types.h"
#include <llvm-c/Types.h>

LLVMValueRef codegen_alloca(CodegenCtx *ctx, LLVMTypeRef type, const char *name);

#endif // !LILY_CODEGEN_UTILS_H
