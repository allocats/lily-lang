#include "codegen/utils/utils.h"

#include <assert.h>
#include <llvm-c/Core.h>

LLVMValueRef codegen_alloca(CodegenCtx *ctx, LLVMTypeRef type, const char *name) {
    assert(ctx->declarations_block != null);
    assert(ctx->current_block != null);
    assert(name != null);

    // ==== allocate slot for temp ====
    LLVMPositionBuilderAtEnd(ctx->llvm_builder, ctx->declarations_block);

    LLVMValueRef address = LLVMBuildAlloca(ctx->llvm_builder, type, name);

    u32 alignment = LLVMABIAlignmentOfType(ctx->llvm_data_target, type);
    LLVMSetAlignment(address, alignment);

    // ==== return the block back ====
    LLVMPositionBuilderAtEnd(ctx->llvm_builder, ctx->current_block);

    return address;
}
