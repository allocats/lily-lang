#include "interpreter/interpreter.h"
#include "ast/kinds.h"
#include "ast/types.h"
#include "diagnostics/diagnostics.h"
#include "driver/types.h"
#include "interpreter/types.h"
#include "interpreter/value/types.h"
#include "tokens/kinds.h"
#include "utils/macros.h"

extern Driver driver;

// ===== Eval Functions =====
CompileTimeValue eval_literal(Interpreter *interpreter, AstNode *node);
CompileTimeValue eval_binary_op(Interpreter *interpreter, AstNode *node);

// ===== Helper Functions ======
static AstNode *get_node(Interpreter *interpreter, AstNodeId id);

// ===== Helper Macro to create Values =====
#define CTV_FIELD_COMPILE_TIME_AST_NODE ast_node
#define CTV_FIELD_COMPILE_TIME_INTEGER integer
#define CTV_FIELD_COMPILE_TIME_FLOATING floating
#define CTV_FIELD_COMPILE_TIME_BOOLEAN boolean
#define CTV_FIELD_COMPILE_TIME_STRING string
#define CTV_FIELD_COMPILE_TIME_CHARACTER character
#define CTV_FIELD_COMPILE_TIME_POINTER pointer

#define MAKE_VALUE(k, v) \
    ((CompileTimeValue){.kind = (k), .as.CTV_FIELD_##k = (v)})

#define MAKE_ERROR() \
    ((CompileTimeValue){.kind = COMPILE_TIME_ERROR})

/*
 *  ===================================
 *
 *          Entrypoint Function
 *
 *  ===================================
 *
 */

CompileTimeValue interpreter_eval_node(Interpreter *interpreter, AstNodeId id) {
    AstNode *node = get_node(interpreter, id);

    switch (node->kind) {
    case AST_LITERAL:
        return eval_literal(interpreter, node);

    case AST_BINARY_OP:
        return eval_binary_op(interpreter, node);

    default:
        UNREACHABLE("Unsupported node kind in interpreter %s", AST_KIND_STRINGS[node->kind]);
    }
}

/*
 *  =================================
 *
 *              Literals 
 *
 *  =================================
 */

CompileTimeValue eval_literal(Interpreter *interpreter, AstNode *node) {
    UNUSED(interpreter);

    switch (node->as.literal.kind) {
    case LITERAL_BOOL:
        return MAKE_VALUE(COMPILE_TIME_BOOLEAN, node->as.literal.as.boolean);

    case LITERAL_CHAR:
        return MAKE_VALUE(COMPILE_TIME_CHARACTER, node->as.literal.as.character);

    case LITERAL_INTEGER:
        return MAKE_VALUE(COMPILE_TIME_INTEGER, node->as.literal.as.integer);

    case LITERAL_FLOATING:
        return MAKE_VALUE(COMPILE_TIME_FLOATING, node->as.literal.as.floating);

    case LITERAL_STRING:
        return MAKE_VALUE(COMPILE_TIME_STRING, node->as.literal.as.string);

    case LITERAL_NULL:
        return MAKE_VALUE(COMPILE_TIME_POINTER, null);
    }
}

/*
 *  ===================================
 *
 *              Binary Op
 *
 *  ===================================
 */

CompileTimeValue eval_binary_op(Interpreter *interpreter, AstNode *node) {
    CompileTimeValue lhs = interpreter_eval_node(interpreter, node->as.binary_op.lhs);
    CompileTimeValue rhs = interpreter_eval_node(interpreter, node->as.binary_op.rhs);

    if (lhs.kind == COMPILE_TIME_ERROR || rhs.kind == COMPILE_TIME_ERROR) {
        return MAKE_ERROR();
    }

    switch (node->as.binary_op.op) {
    case TOK_PLUS: {
        if (lhs.kind == COMPILE_TIME_INTEGER && rhs.kind == COMPILE_TIME_INTEGER) {
            return MAKE_VALUE(COMPILE_TIME_INTEGER, lhs.as.integer + rhs.as.integer);
        }

        if (lhs.kind == COMPILE_TIME_FLOATING && rhs.kind == COMPILE_TIME_FLOATING) {
            return MAKE_VALUE(COMPILE_TIME_FLOATING, lhs.as.floating + rhs.as.floating);
        }

        return MAKE_ERROR();
    }

    case TOK_MINUS: {
        if (lhs.kind == COMPILE_TIME_INTEGER && rhs.kind == COMPILE_TIME_INTEGER) {
            return MAKE_VALUE(COMPILE_TIME_INTEGER, lhs.as.integer - rhs.as.integer);
        }

        if (lhs.kind == COMPILE_TIME_FLOATING && rhs.kind == COMPILE_TIME_FLOATING) {
            return MAKE_VALUE(COMPILE_TIME_FLOATING, lhs.as.floating - rhs.as.floating);
        }

        return MAKE_ERROR();
    }

    case TOK_STAR: {
        if (lhs.kind == COMPILE_TIME_INTEGER && rhs.kind == COMPILE_TIME_INTEGER) {
            return MAKE_VALUE(COMPILE_TIME_INTEGER, lhs.as.integer * rhs.as.integer);
        }

        if (lhs.kind == COMPILE_TIME_FLOATING && rhs.kind == COMPILE_TIME_FLOATING) {
            return MAKE_VALUE(COMPILE_TIME_FLOATING, lhs.as.floating * rhs.as.floating);
        }

        return MAKE_ERROR();
    }

    case TOK_SLASH: {
        if (lhs.kind == COMPILE_TIME_INTEGER && rhs.kind == COMPILE_TIME_INTEGER) {
            if (rhs.as.integer == 0) {
                diagnostic_add_token_span(
                    &driver.global_diagnostic_engine,
                    interpreter->file,
                    DIAG_ERROR,
                    node->tokens,
                    "division by zero",
                    "this is illegal"
                );

                return MAKE_ERROR();
            }

            return MAKE_VALUE(COMPILE_TIME_INTEGER, lhs.as.integer / rhs.as.integer);
        }

        if (lhs.kind == COMPILE_TIME_FLOATING && rhs.kind == COMPILE_TIME_FLOATING) {
            if (rhs.as.floating == 0.0) {
                diagnostic_add_token_span(
                    &driver.global_diagnostic_engine,
                    interpreter->file,
                    DIAG_ERROR,
                    node->tokens,
                    "division by zero",
                    "this is illegal"
                );

                return MAKE_ERROR();
            }

            return MAKE_VALUE(COMPILE_TIME_FLOATING, lhs.as.floating / rhs.as.floating);
        }

        return MAKE_ERROR();
    }

    default:
        UNREACHABLE("Impossible binary operator %s", TOKEN_KIND_STRINGS[node->as.binary_op.op]);
    }
}

/*
 *  =================================
 *
 *          Helper Functions
 *
 *  =================================
 */

static inline AstNode *get_node(Interpreter *interpreter, AstNodeId id) {
    return &interpreter->file->ast.nodes[id];
}
