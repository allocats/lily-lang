#ifndef LILY_CODEGEN_DEBUG_INFO_TYPES_H
#define LILY_CODEGEN_DEBUG_INFO_TYPES_H

#include "files/types.h"
#include <llvm-c/Types.h>

typedef struct {
    bool is_debug_enabled;

    LLVMDIBuilderRef llvm_debug_builder;
    LLVMMetadataRef llvm_file;
    LLVMMetadataRef llvm_compile_unit;
    LLVMMetadataRef llvm_scope;

    LLVMMetadataRef current_function;

    LLVMMetadataRef *type_map;

    File *file; // current file

    char *buffer_cursor; // Cursor into file->buffer.ptr

    u32 line;   // current line
    u32 column; // current column

} __attribute__((aligned(64))) DebugCtx;

#endif // !LILY_CODEGEN_DEBUG_INFO_TYPES_H
