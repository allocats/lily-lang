#ifndef LILY_INTERPRETER_VALUE_H
#define LILY_INTERPRETER_VALUE_H

#include "interpreter/types.h"
#include "interpreter/value/types.h"

AstNodeId modify_ast_node_from_compile_time_value(Interpreter *interpreter, CompileTimeValue value, AstNodeId id);

#endif // !LILY_INTERPRETER_VALUE_H
