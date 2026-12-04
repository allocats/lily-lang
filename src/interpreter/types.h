#ifndef LILY_INTERPRETER_TYPES_H
#define LILY_INTERPRETER_TYPES_H

#include "workspace/types.h"

typedef struct {
    Workspace *workspace;
    File *file;
} Interpreter;

#endif // !LILY_INTERPRETER_TYPES_H
