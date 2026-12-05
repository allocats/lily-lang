#ifndef LILY_INTERPRETER_H
#define LILY_INTERPRETER_H

#include "interpreter/types.h"
#include "interpreter/value/types.h"

CompileTimeValue interpreter_eval_node(Interpreter *interpreter, File *file, AstNodeId id);

void interpreter_init(Interpreter *interpreter, WorkspaceId id);
void interpreter_destroy(Interpreter *interpreter);

#endif // !LILY_INTERPRETER_H
