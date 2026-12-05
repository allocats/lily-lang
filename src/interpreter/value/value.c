#include "interpreter/value/value.h"
#include "ast/kinds.h"
#include "ids.h"
#include "interpreter/value/types.h"
#include "utils/macros.h"

AstNodeId modify_ast_node_from_compile_time_value(Interpreter *interpreter, CompileTimeValue value, AstNodeId id) {
    if (value.kind == COMPILE_TIME_ERROR) {
        return AST_NODE_ID_NONE;
    }

    AstNode *node = &interpreter->file->ast.nodes[id];

    AstLiteral literal = {0};

    switch (value.kind) {
    case COMPILE_TIME_INTEGER: {
        literal.kind       = LITERAL_INTEGER;
        literal.as.integer = value.as.integer;
    } break;

    case COMPILE_TIME_FLOATING: {
        literal.kind        = LITERAL_FLOATING;
        literal.as.floating = value.as.floating;
    } break;

    case COMPILE_TIME_BOOLEAN: {
        literal.kind       = LITERAL_BOOL;
        literal.as.boolean = value.as.boolean;
    } break;

    case COMPILE_TIME_CHARACTER: {
        literal.kind         = LITERAL_CHAR;
        literal.as.character = value.as.character;
    } break;

    case COMPILE_TIME_STRING: {
        literal.kind      = LITERAL_STRING;
        literal.as.string = value.as.string;
    } break;

    case COMPILE_TIME_POINTER: {
        if (value.as.pointer.kind != CT_POINTER_NULL) {
            return AST_NODE_ID_NONE;
        }

        literal.kind = LITERAL_NULL;
    } break;

    case COMPILE_TIME_ERROR: {
        return AST_NODE_ID_NONE;
    } break;

    default: {
        UNREACHABLE("");
    } break;
    }

    node->kind       = AST_LITERAL;
    node->as.literal = literal;

    return id;
}
