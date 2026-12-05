#ifndef LILY_INTERPRETER_TYPES_H
#define LILY_INTERPRETER_TYPES_H

#include "files/types.h"
#include "interpreter/value/types.h"
#include <assert.h>

/*
 * ===================================
 *
 *             Call Stack
 *
 * ===================================
 */

typedef struct {
    SymbolId function;

    AstNodeId call_site;
    File *caller_file;

    u32 stack_base;
} CallFrame;

typedef struct {
    CompileTimeValue *stack;
    u32 stack_top;
    u32 stack_capacity;

    CallFrame *frames;
    u32 frame_top;
    u32 frame_capacity;
} CallStack;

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

    // Current file
    File *file;

    // Compile Time Value Map <SymbolId, CompileTimeValue>
    CompileTimeValue *map;
    u32 map_capacity;

    CallStack call_stack;
} Interpreter;

static_assert(sizeof(Interpreter) == 64);

#endif // !LILY_INTERPRETER_TYPES_H
