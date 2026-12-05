#ifndef LILY_INTERPRETER_FFI_H
#define LILY_INTERPRETER_FFI_H

#include "workspace/types.h"

#include <ffi.h>

CompileTimeValue call_foreign_function(Workspace *workspace, Symbol *symbol, CompileTimeValue *args, u32 arg_count);
ffi_type *type_id_to_ffi(Workspace *workspace, TypeId id);

#endif // !LILY_INTERPRETER_FFI_H
