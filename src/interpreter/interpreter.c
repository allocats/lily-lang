#include "interpreter/interpreter.h"
#include "ast/kinds.h"
#include "ast/types.h"
#include "diagnostics/diagnostics.h"
#include "driver/types.h"
#include "ids.h"
#include "interpreter/types.h"
#include "interpreter/value/types.h"
#include "symbols/resolve/expressions/types.h"
#include "tokens/kinds.h"
#include "utils/macros.h"
#include "utils/wrappers.h"
#include "workspace/types.h"
#include <assert.h>
#include <llvm-c/Core.h>
#include <string.h>

extern Driver driver;

// ===== Literal =====
CompileTimeValue eval_literal(Interpreter *interpreter, AstNode *node);

// ===== Identifier =====
CompileTimeValue eval_identifier(Interpreter *interpreter, AstNode *node);

// ===== Unary Operations =====
CompileTimeValue eval_unary_op(Interpreter *interpreter, AstNode *node);

// ===== Binary Operations =====
CompileTimeValue eval_binary_op(Interpreter *interpreter, AstNode *node);
CompileTimeValue eval_binary_op_assignment(Interpreter *interpreter, AstNode *node);
CompileTimeValue eval_binary_op_arithmetic(Interpreter *interpreter, AstNode *node);
CompileTimeValue eval_binary_op_comparison(Interpreter *interpreter, AstNode *node);
CompileTimeValue eval_binary_op_logical(Interpreter *interpreter, AstNode *node);

// ===== Blocks & Statements =====
CompileTimeValue eval_block(Interpreter *interpreter, AstNode *node);
CompileTimeValue eval_variable_declaration(Interpreter *interpreter, AstNode *node);

// ===== LValue (Address) =====
CompileTimeValue *eval_lvalue(Interpreter *interpreter, AstNode *node);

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

// ===== Helper to avoid rewriting the file argument ======
#define EVAL_NODE(interpreter, id) \
    interpreter_eval_node((interpreter), (interpreter->file), id)

/*
 *  ===================================
 *
 *          Entrypoint Function
 *
 *  ===================================
 *
 */

CompileTimeValue interpreter_eval_node(Interpreter *interpreter, File *file, AstNodeId id) {
    interpreter->file = file;

    Workspace *workspace = driver.workspaces[interpreter->workspace_id];

    if (interpreter->map == null) {
        u64 capacity = NEXT_POWER_OF_TWO(workspace->global_symbol_table.symbol_count);

        interpreter->map          = lily_calloc(capacity, sizeof(CompileTimeValue));
        interpreter->map_capacity = capacity;

    } else if (workspace->global_symbol_table.symbol_count >= interpreter->map_capacity) {

        u64 capacity = NEXT_POWER_OF_TWO(workspace->global_symbol_table.symbol_count);
        u64 size     = capacity * sizeof(CompileTimeValue);

        interpreter->map          = lily_realloc(interpreter->map, size);
        interpreter->map_capacity = capacity;
    }

    AstNode *node = get_node(interpreter, id);

    switch (node->kind) {
    case AST_EXECUTE_DIRECTIVE:
        return EVAL_NODE(interpreter, node->as.exec_directive.expr);

    case AST_LITERAL:
        return eval_literal(interpreter, node);

    case AST_IDENTIFIER:
        return eval_identifier(interpreter, node);

    case AST_UNARY_OP:
        return eval_unary_op(interpreter, node);

    case AST_BINARY_OP:
        return eval_binary_op(interpreter, node);

    case AST_BLOCK:
        return eval_block(interpreter, node);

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
        return MAKE_VALUE(COMPILE_TIME_POINTER, GLOBAL_SYMBOL_ID_NONE);
    }
}

/*
 *  ===================================
 *
 *              Identifiers 
 *
 *  ===================================
 */

CompileTimeValue eval_identifier(Interpreter *interpreter, AstNode *node) {
    SymbolId id = node->resolved_symbol_id;

    if (id == GLOBAL_SYMBOL_ID_NONE) {
        return MAKE_ERROR();
    }

    assert(id < interpreter->map_capacity);

    return interpreter->map[id];
}

/*
 *  ===================================
 *
 *              Unary Op
 *
 *  ===================================
 */

CompileTimeValue eval_unary_op(Interpreter *interpreter, AstNode *node) {
    switch (node->as.unary_op.op) {
    case TOK_PLUS: {
        return EVAL_NODE(interpreter, node->as.unary_op.operand);
    }

    case TOK_MINUS: {
        CompileTimeValue value = EVAL_NODE(interpreter, node->as.unary_op.operand);

        if (value.kind == COMPILE_TIME_INTEGER) {
            return MAKE_VALUE(COMPILE_TIME_FLOATING, -value.as.integer);
        } else {
            return MAKE_VALUE(COMPILE_TIME_FLOATING, -value.as.floating);
        }
    }

    case TOK_STAR: {
        AstNode *operand = get_node(interpreter, node->as.unary_op.operand);

        CompileTimeValue *address = eval_lvalue(interpreter, operand);

        if (address == null) {
            return MAKE_ERROR();
        }

        return *address;
    }

    case TOK_AMP: {
        return MAKE_VALUE(COMPILE_TIME_POINTER, node->resolved_symbol_id);
    }

    case TOK_BANG: {
        CompileTimeValue value = EVAL_NODE(interpreter, node->as.unary_op.operand);

        return MAKE_VALUE(COMPILE_TIME_BOOLEAN, !value.as.boolean);
    }

    case TOK_TILDE: {
        CompileTimeValue value = EVAL_NODE(interpreter, node->as.unary_op.operand);

        return MAKE_VALUE(COMPILE_TIME_INTEGER, ~value.as.integer);
    }

    default: {
        UNREACHABLE("Unary op");
    }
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
    switch (binary_op_kind_lut[node->as.binary_op.op]) {
    case BINARY_OP_ASSIGN:
        return eval_binary_op_assignment(interpreter, node);

    case BINARY_OP_ADDITIVE:
    case BINARY_OP_MULTIPLICATIVE:
    case BINARY_OP_BITWISE:
    case BINARY_OP_SHIFT:
        return eval_binary_op_arithmetic(interpreter, node);

    case BINARY_OP_COMPARISON:
        return eval_binary_op_comparison(interpreter, node);

    case BINARY_OP_LOGICAL:
        return eval_binary_op_logical(interpreter, node);

    default:
        UNREACHABLE("Impossible binary operator %s", TOKEN_KIND_STRINGS[node->as.binary_op.op]);
    }
}

CompileTimeValue eval_binary_op_assignment(Interpreter *interpreter, AstNode *node) {
    AstNode *lhs = get_node(interpreter, node->as.binary_op.lhs);

    CompileTimeValue *address = eval_lvalue(interpreter, lhs);

    if (address == null) {
        return MAKE_ERROR();
    }

    CompileTimeValue value = EVAL_NODE(interpreter, node->as.binary_op.rhs);

    switch (node->as.binary_op.op) {
    case TOK_EQ: {
        *address = value;
    } break;

    case TOK_PLUS_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer += value.as.integer;
        } else if (address->kind == COMPILE_TIME_FLOATING) {
            address->as.floating += value.as.floating;
        }

        UNREACHABLE("+=");
    } break;

    case TOK_MINUS_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer -= value.as.integer;
        } else if (address->kind == COMPILE_TIME_FLOATING) {
            address->as.floating -= value.as.floating;
        }
    } break;

    case TOK_STAR_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer *= value.as.integer;
        } else if (address->kind == COMPILE_TIME_FLOATING) {
            address->as.floating *= value.as.floating;
        }

        UNREACHABLE("-=");
    } break;

    case TOK_SLASH_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer /= value.as.integer;
        } else if (address->kind == COMPILE_TIME_FLOATING) {
            address->as.floating /= value.as.floating;
        }

        UNREACHABLE("/=");
    } break;

    case TOK_PERCENT_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer %= value.as.integer;
        }

        UNREACHABLE("%%=");
    } break;

    case TOK_SHL_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer <<= value.as.integer;
        }

        UNREACHABLE("<<=");
    } break;

    case TOK_SHR_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer >>= value.as.integer;
        }

        UNREACHABLE(">>=");
    } break;

    case TOK_AMP_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer &= value.as.integer;
        }

        UNREACHABLE("&=");
    } break;

    case TOK_PIPE_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer |= value.as.integer;
        }

        UNREACHABLE("|=");
    } break;

    case TOK_CARET_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer ^= value.as.integer;
        }

        UNREACHABLE("^=");
    } break;

    default: {
        UNREACHABLE("Invalid assignment operator %s", TOKEN_KIND_STRINGS[node->as.binary_op.op]);
    }
    }

    return *address;
}

CompileTimeValue eval_binary_op_arithmetic(Interpreter *interpreter, AstNode *node) {
    CompileTimeValue lhs = EVAL_NODE(interpreter, node->as.binary_op.lhs);
    CompileTimeValue rhs = EVAL_NODE(interpreter, node->as.binary_op.rhs);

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

    case TOK_PERCENT: {
        return MAKE_VALUE(COMPILE_TIME_INTEGER, lhs.as.integer % rhs.as.integer);
    }

    case TOK_SHL: {
        return MAKE_VALUE(COMPILE_TIME_INTEGER, lhs.as.integer << rhs.as.integer);
    }

    case TOK_SHR: {
        return MAKE_VALUE(COMPILE_TIME_INTEGER, lhs.as.integer >> rhs.as.integer);
    }

    case TOK_AMP: {
        return MAKE_VALUE(COMPILE_TIME_INTEGER, lhs.as.integer & rhs.as.integer);
    }

    case TOK_CARET: {
        return MAKE_VALUE(COMPILE_TIME_INTEGER, lhs.as.integer ^ rhs.as.integer);
    }

    case TOK_PIPE: {
        return MAKE_VALUE(COMPILE_TIME_INTEGER, lhs.as.integer | rhs.as.integer);
    }

    default:
        UNREACHABLE("Impossible arithmetic binary operator %s", TOKEN_KIND_STRINGS[node->as.binary_op.op]);
    }
}

CompileTimeValue eval_binary_op_comparison(Interpreter *interpreter, AstNode *node) {
    CompileTimeValue lhs = EVAL_NODE(interpreter, node->as.binary_op.lhs);
    CompileTimeValue rhs = EVAL_NODE(interpreter, node->as.binary_op.rhs);

    if (lhs.kind == COMPILE_TIME_ERROR || rhs.kind == COMPILE_TIME_ERROR) {
        return MAKE_ERROR();
    }

    switch (node->as.binary_op.op) {
    case TOK_EQ_EQ: {
        return MAKE_VALUE(COMPILE_TIME_BOOLEAN, memcmp(&lhs, &rhs, sizeof(CompileTimeValue)) == 0);
    }

    case TOK_BANG_EQ: {
        return MAKE_VALUE(COMPILE_TIME_BOOLEAN, memcmp(&lhs, &rhs, sizeof(CompileTimeValue)) != 0);
    }

    case TOK_LT: {
        if (lhs.kind == COMPILE_TIME_INTEGER) {
            return MAKE_VALUE(COMPILE_TIME_INTEGER, lhs.as.integer < rhs.as.integer);
        } else if (lhs.kind == COMPILE_TIME_FLOATING) {
            return MAKE_VALUE(COMPILE_TIME_FLOATING, lhs.as.floating < rhs.as.floating);
        }

        UNREACHABLE("Unsupported rn!");
    }

    case TOK_LT_EQ: {
        if (lhs.kind == COMPILE_TIME_INTEGER) {
            return MAKE_VALUE(COMPILE_TIME_INTEGER, lhs.as.integer <= rhs.as.integer);
        } else if (lhs.kind == COMPILE_TIME_FLOATING) {
            return MAKE_VALUE(COMPILE_TIME_FLOATING, lhs.as.floating <= rhs.as.floating);
        }

        UNREACHABLE("Unsupported rn!");
    }

    case TOK_GT: {
        if (lhs.kind == COMPILE_TIME_INTEGER) {
            return MAKE_VALUE(COMPILE_TIME_INTEGER, lhs.as.integer > rhs.as.integer);
        } else if (lhs.kind == COMPILE_TIME_FLOATING) {
            return MAKE_VALUE(COMPILE_TIME_FLOATING, lhs.as.floating > rhs.as.floating);
        }

        UNREACHABLE("Unsupported rn!");
    }

    case TOK_GT_EQ: {
        if (lhs.kind == COMPILE_TIME_INTEGER) {
            return MAKE_VALUE(COMPILE_TIME_INTEGER, lhs.as.integer >= rhs.as.integer);
        } else if (lhs.kind == COMPILE_TIME_FLOATING) {
            return MAKE_VALUE(COMPILE_TIME_FLOATING, lhs.as.floating >= rhs.as.floating);
        }

        UNREACHABLE("Unsupported rn!");
    }

    default: {
        UNREACHABLE("Impossible comparison operator %s", TOKEN_KIND_STRINGS[node->as.binary_op.op]);
    }
    }
}

CompileTimeValue eval_binary_op_logical(Interpreter *interpreter, AstNode *node) {
    CompileTimeValue lhs = EVAL_NODE(interpreter, node->as.binary_op.lhs);
    CompileTimeValue rhs = EVAL_NODE(interpreter, node->as.binary_op.rhs);

    if (lhs.kind == COMPILE_TIME_ERROR || rhs.kind == COMPILE_TIME_ERROR) {
        return MAKE_ERROR();
    }

    if (lhs.kind != COMPILE_TIME_BOOLEAN || rhs.kind != COMPILE_TIME_BOOLEAN) {
        return MAKE_ERROR();
    }

    if (node->as.binary_op.op == TOK_AMP_AMP) {
        return MAKE_VALUE(COMPILE_TIME_BOOLEAN, lhs.as.boolean && rhs.as.boolean);
    } else {
        return MAKE_VALUE(COMPILE_TIME_BOOLEAN, lhs.as.boolean || rhs.as.boolean);
    }
}
/*
 *  ===================================
 *
 *               Blocks
 *
 *  ===================================
 */

CompileTimeValue eval_block(Interpreter *interpreter, AstNode *node) {
    u32 statement_count = node->as.block.statements.count;

    for (u32 i = 0; i < statement_count; i += 1) {
        AstNodeId id  = node->as.block.statements.ids[i];
        AstNode *stmt = get_node(interpreter, id);

        CompileTimeValue value = EVAL_NODE(interpreter, id);

        if (value.kind == COMPILE_TIME_ERROR) {
            return MAKE_ERROR();
        }

        if (stmt->kind == AST_RETURN_STMT) {
            return value;
        }
    }

    return MAKE_VALUE(COMPILE_TIME_POINTER, GLOBAL_SYMBOL_ID_NONE);
}

CompileTimeValue eval_variable_declaration(Interpreter *interpreter, AstNode *node) {
    SymbolId id = node->resolved_symbol_id;

    if (id == GLOBAL_SYMBOL_ID_NONE) {
        return MAKE_ERROR();
    }

    CompileTimeValue value = EVAL_NODE(interpreter, node->as.variable_decl.init_expr);

    if (value.kind == COMPILE_TIME_ERROR) {
        return MAKE_ERROR();
    }

    return interpreter->map[id] = value;
}

/*
 *  ===================================
 *
 *               LValues
 *
 *  ===================================
 */

CompileTimeValue *eval_lvalue(Interpreter *interpreter, AstNode *node) {
    SymbolId id = node->resolved_symbol_id;

    if (id == GLOBAL_SYMBOL_ID_NONE) {
        return null;
    }

    assert(id < interpreter->map_capacity);

    return &interpreter->map[id];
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
