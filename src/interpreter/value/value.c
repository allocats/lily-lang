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

    node->kind = AST_LITERAL;

    switch (value.kind) {
    case COMPILE_TIME_INTEGER: {
        node->as.literal.kind       = LITERAL_INTEGER;
        node->as.literal.as.integer = value.as.integer;
        return id;
    }

    case COMPILE_TIME_FLOATING: {
        node->as.literal.kind        = LITERAL_FLOATING;
        node->as.literal.as.floating = value.as.floating;
        return id;
    }

    case COMPILE_TIME_BOOLEAN: {
        node->as.literal.kind       = LITERAL_BOOL;
        node->as.literal.as.boolean = value.as.boolean;
        return id;
    }

    case COMPILE_TIME_CHARACTER: {
        node->as.literal.kind         = LITERAL_CHAR;
        node->as.literal.as.character = value.as.character;
        return id;
    }

    case COMPILE_TIME_STRING: {
        node->as.literal.kind      = LITERAL_STRING;
        node->as.literal.as.string = value.as.string;
        return id;
    }

    case COMPILE_TIME_POINTER: {
        UNREACHABLE("not yet implemented qwq");
    }

    case COMPILE_TIME_ERROR: {
        return AST_NODE_ID_NONE;
    }
    }
}
