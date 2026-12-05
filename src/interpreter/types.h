#ifndef LILY_INTERPRETER_TYPES_H
#define LILY_INTERPRETER_TYPES_H

#include "files/types.h"
#include "interpreter/value/types.h"

/*
 * ===================================
 *
 *             Interpreter
 *
 * ===================================
 */

typedef struct {
    // Owning workspace (shoutout C, cannot use Workspace *)
    WorkspaceId workspace_id;

    // Current file?
    File *file;

    // ===== Compile Time Value Map <SymbolId, CompileTimeValue> =====
    CompileTimeValue *map;
    u32 map_capacity;
} Interpreter;

#endif // !LILY_INTERPRETER_TYPES_H
