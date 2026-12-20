#include "codegen/types.h"
#include "codegen/types/types.h"
#include "types/info/info.h"
#include "types/info/types.h"
#include "utils/wrappers.h"

#include <assert.h>
#include <llvm-c/Core.h>
#include <llvm-c/Target.h>
#include <llvm-c/Types.h>

static LLVMValueRef codegen_type_info(CodegenCtx *ctx, LLVMTypeRef type, TypeInfo *info);

LLVMValueRef codegen_type_table(CodegenCtx *ctx) {
    // ====== build the slice type ======

    LLVMTypeRef slice_ptr_type = LLVMPointerTypeInContext(ctx->llvm_ctx, 0);
    LLVMTypeRef slice_len_type = LLVMInt64TypeInContext(ctx->llvm_ctx);

    LLVMTypeRef slice_fields[] = { slice_ptr_type, slice_len_type }; 

    LLVMTypeRef slice_type = LLVMStructTypeInContext(ctx->llvm_ctx, slice_fields, 2, 0);

    // ====== build the type info struct =======

    LLVMTypeRef type_info_type = type_to_llvm_type(ctx->ws->builtin_types.type_type_info);

    u32 llvm_size = LLVMABISizeOfType(ctx->llvm_data_target, type_info_type);
    u32 lily_size = sizeof(TypeInfo);
    assert(llvm_size == lily_size);

    // ====== build the values ======
    u32 count = ctx->ws->type_table.entry_count;

    LLVMValueRef *values = lily_alloc(sizeof(LLVMValueRef) * count);

    for (u32 i = 0; i < count; i += 1) {
        Type *entry = &ctx->ws->type_table.entries[i];

        TypeInfo *info = type_info_from_entry(ctx->ws, entry);

        if (info == null) {
            values[i] = LLVMConstNull(type_info_type);
            continue;
        }

        values[i] = codegen_type_info(ctx, type_info_type, info);
    }

    LLVMValueRef array_value = LLVMConstArray2(type_info_type, values, count);

    LLVMValueRef array = LLVMAddGlobal(ctx->llvm_module, LLVMTypeOf(array_value), "type_table.array");

    LLVMSetInitializer(array, array_value);
    LLVMSetGlobalConstant(array, true);
    LLVMSetAlignment(array, 32);

    LLVMValueRef fields[2] = {
        array,
        LLVMConstInt(LLVMInt64TypeInContext(ctx->llvm_ctx), count, 0)
    };

    LLVMValueRef result = LLVMConstNamedStruct(slice_type, fields, 2);

    lily_free(values);

    return result;
}

static LLVMValueRef codegen_type_info(CodegenCtx *ctx, LLVMTypeRef type, TypeInfo *info) {
    LLVMTypeRef i32_type = LLVMInt32TypeInContext(ctx->llvm_ctx);

    // ====== variant ======

    u32 variant_value = 0;

    switch (info->kind) {
        case TYPE_INFO_KIND_INTEGER:
            variant_value = info->variant.integer.is_signed;
            break;

        case TYPE_INFO_KIND_POINTER:
            variant_value = info->variant.pointer.pointee;
            break;

        case TYPE_INFO_KIND_ARRAY:
            variant_value = info->variant.array.element;
            break;

        case TYPE_INFO_KIND_SLICE:
            variant_value = info->variant.slice.element;
            break;

        default:
            break;
    }

    // ====== type info ======

    LLVMValueRef values[] = {
        LLVMConstInt(i32_type, info->size, false),
        LLVMConstInt(i32_type, info->alignment, false),
        LLVMConstInt(i32_type, info->kind, false),

        // TODO: const union thingy for the value, rn we can use this
        // since it's only a u32 , but once we add new fields it will
        // break and this needs to chagne.
        LLVMConstInt(i32_type, variant_value, false)
    };

    return LLVMConstNamedStruct(type, values, 4);
}
