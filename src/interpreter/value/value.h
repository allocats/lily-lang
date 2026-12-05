#ifndef LILY_INTERPRETER_VALUE_H
#define LILY_INTERPRETER_VALUE_H

#include "interpreter/types.h"
#include "interpreter/value/types.h"

// ===== Helper Macro to create Values =====
#define CTV_FIELD_COMPILE_TIME_AST_NODE ast_node
#define CTV_FIELD_COMPILE_TIME_INTEGER integer
#define CTV_FIELD_COMPILE_TIME_FLOATING floating
#define CTV_FIELD_COMPILE_TIME_BOOLEAN boolean
#define CTV_FIELD_COMPILE_TIME_STRING string
#define CTV_FIELD_COMPILE_TIME_CHARACTER character
#define CTV_FIELD_COMPILE_TIME_POINTER pointer

#define CTP_FIELD_CT_POINTER_SLOT slot
#define CTP_FIELD_CT_POINTER_STACK stack
#define CTP_FIELD_CT_POINTER_WORKSPACE workspace

#define MAKE_VALUE(k, v) \
    ((CompileTimeValue){.kind = (k), .as.CTV_FIELD_##k = (v)})

#define MAKE_POINTER(k, v) \
    ((CompileTimePointer){.kind = (k), .as.CTP_FIELD_##k = (v)})

#define MAKE_NULL_POINTER() \
    ((CompileTimePointer){.kind = CT_POINTER_NULL})

#define MAKE_VOID() \
    ((CompileTimeValue){.kind = COMPILE_TIME_VOID})

#define MAKE_ERROR() \
    ((CompileTimeValue){.kind = COMPILE_TIME_ERROR})

AstNodeId modify_ast_node_from_compile_time_value(Interpreter *interpreter, CompileTimeValue value, AstNodeId id);

#endif // !LILY_INTERPRETER_VALUE_H
