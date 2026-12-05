#ifndef LILY_INTERPRETER_VALUE_TYPES_H
#define LILY_INTERPRETER_VALUE_TYPES_H

#include "ids.h"
#include "utils/types.h"
#include <assert.h>

#define COMPILE_TIME_VALUE_KINDS(X) \
    X(COMPILE_TIME_ERROR)           \
    X(COMPILE_TIME_INTEGER)         \
    X(COMPILE_TIME_FLOATING)        \
    X(COMPILE_TIME_BOOLEAN)         \
    X(COMPILE_TIME_STRING)          \
    X(COMPILE_TIME_CHARACTER)       \
    X(COMPILE_TIME_POINTER)

typedef enum {
    COMPILE_TIME_VALUE_KINDS(GENERATE_ENUM)
} CompileTimeValueKind;

static const char *COMPILE_TIME_VALUE_KIND_STRINGS[] = {
    COMPILE_TIME_VALUE_KINDS(GENERATE_STRING)
};

#undef COMPILE_TIME_VALUE_KINDS

typedef struct {
    CompileTimeValueKind kind;

    union {
        i64 integer;
        f64 floating;
        bool boolean;
        StringId string; // maybe str8 instead
        char character;
        SymbolId pointer; // lifetimeless ID to where it belongs! or maybe make an allocations table qwq
    } as;
} CompileTimeValue;

#endif // !LILY_INTERPRETER_VALUE_TYPES_H
