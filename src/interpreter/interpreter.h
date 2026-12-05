#ifndef LILY_INTERPRETER_H
#define LILY_INTERPRETER_H

#include "interpreter/types.h"
#include "interpreter/value/types.h"

CompileTimeValue interpreter_eval_node(Interpreter *interpreter, File *file, AstNodeId id);

#endif // !LILY_INTERPRETER_H
