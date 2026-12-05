#ifndef LILY_INTERPRETER_VALUE_TYPES_H
#define LILY_INTERPRETER_VALUE_TYPES_H

#include "ids.h"
#include "utils/types.h"
#include <assert.h>

typedef enum {
    COMPILE_TIME_ERROR,
    COMPILE_TIME_VOID,
    COMPILE_TIME_INTEGER,
    COMPILE_TIME_FLOATING,
    COMPILE_TIME_BOOLEAN,
    COMPILE_TIME_STRING,
    COMPILE_TIME_CHARACTER,
    COMPILE_TIME_POINTER,
} CompileTimeValueKind;

typedef enum {
    CT_POINTER_NULL,
    CT_POINTER_HOST,
    CT_POINTER_SLOT,
    CT_POINTER_STACK,
    CT_POINTER_WORKSPACE,
} CompileTimePointerKind;

typedef struct {
    CompileTimePointerKind kind;

    union {
        SymbolId slot;
        void *host;
        u32 stack;
        WorkspaceId workspace;
    } as;
} CompileTimePointer;

typedef struct {
    CompileTimeValueKind kind;

    union {
        i64 integer;
        f64 floating;
        bool boolean;
        StringId string; // maybe str8 instead
        char character;
        CompileTimePointer pointer;
    } as;
} CompileTimeValue;

#endif // !LILY_INTERPRETER_VALUE_TYPES_H
