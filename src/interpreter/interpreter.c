#include "interpreter/interpreter.h"
#include "ast/kinds.h"
#include "ast/types.h"
#include "diagnostics/diagnostics.h"
#include "driver/types.h"
#include "ids.h"
#include "interpreter/ffi/ffi.h"
#include "interpreter/types.h"
#include "interpreter/value/types.h"
#include "interpreter/value/value.h"
#include "symbols/resolve/expressions/types.h"
#include "symbols/resolve/resolve.h"
#include "symbols/symbol/kinds.h"
#include "tokens/kinds.h"
#include "utils/macros.h"
#include "utils/wrappers.h"
#include "workspace/types.h"

#include <assert.h>
#include <llvm-c/Core.h>
#include <stdio.h>
#include <string.h>

extern Driver driver;

static constexpr u32 MAX_CALL_ARGUMENTS = 32;

// ===== Literal =====
static CompileTimeValue eval_literal(Interpreter *interpreter, AstNode *node);

// ===== Identifier =====
static CompileTimeValue eval_identifier(Interpreter *interpreter, AstNode *node);

// ===== Member Access =====
static CompileTimeValue eval_member_access(Interpreter *interpreter, AstNode *node);

// ===== Function Call =====
static CompileTimeValue eval_function_call(Interpreter *interpreter, AstNode *node);

// ===== Unary Operations =====
static CompileTimeValue eval_unary_op(Interpreter *interpreter, AstNode *node);

// ===== Binary Operations =====
static CompileTimeValue eval_binary_op(Interpreter *interpreter, AstNode *node);
static CompileTimeValue eval_binary_op_assignment(Interpreter *interpreter, AstNode *node);
static CompileTimeValue eval_binary_op_arithmetic(Interpreter *interpreter, AstNode *node);
static CompileTimeValue eval_binary_op_comparison(Interpreter *interpreter, AstNode *node);
static CompileTimeValue eval_binary_op_logical(Interpreter *interpreter, AstNode *node);

// ===== Blocks & Statements =====
static CompileTimeValue eval_block(Interpreter *interpreter, AstNode *node);
static CompileTimeValue eval_variable_declaration(Interpreter *interpreter, AstNode *node);

// ===== LValue (Address) =====
static CompileTimeValue *eval_lvalue(Interpreter *interpreter, AstNode *node);

static CompileTimeValue *load_slot(Interpreter *interpreter, CompileTimePointer p);
static CompileTimePointer slot_of(Interpreter *interpreter, SymbolId id);

// ===== Helper Functions ======
static AstNode *get_node(Interpreter *interpreter, AstNodeId id);

// ===== Stack Functions ======
static CompileTimeValue *stack_get_slot(Interpreter *interpreter, u32 local_index);
static CallFrame *stack_enter_frame(Interpreter *interpreter, SymbolId id, AstNodeId call_site);
static void stack_exit_frame(Interpreter *interpreter);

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

    if (workspace->global_symbol_table.symbol_count >= interpreter->map_capacity) {
        u32 capacity = NEXT_POWER_OF_TWO(workspace->global_symbol_table.symbol_count);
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

    case AST_MEMBER_ACCESS:
        return eval_member_access(interpreter, node);

    case AST_FUNCTION_CALL:
        return eval_function_call(interpreter, node);

    case AST_UNARY_OP:
        return eval_unary_op(interpreter, node);

    case AST_BINARY_OP:
        return eval_binary_op(interpreter, node);

    case AST_BLOCK:
        return eval_block(interpreter, node);

    case AST_VARIABLE_DECL:
        return eval_variable_declaration(interpreter, node);

    case AST_RETURN_STMT:
        return EVAL_NODE(interpreter, node->as.return_stmt.expr);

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

static CompileTimeValue eval_literal(Interpreter *interpreter, AstNode *node) {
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
        return MAKE_VALUE(COMPILE_TIME_POINTER, MAKE_NULL_POINTER());
    }
}

/*
 *  ===================================
 *
 *              Identifiers 
 *
 *  ===================================
 */

static CompileTimeValue eval_identifier(Interpreter *interpreter, AstNode *node) {
    SymbolId id = node->resolved_symbol_id;

    if (id == GLOBAL_SYMBOL_ID_NONE) {
        return MAKE_ERROR();
    }

    CompileTimeValue *slot = load_slot(interpreter, slot_of(interpreter, id));

    return slot ? *slot : MAKE_ERROR();
}

/*
 *  ===================================
 *
 *            Member Access
 *
 *  ===================================
 */

static CompileTimeValue eval_member_access(Interpreter *interpreter, AstNode *node) {
    SymbolId id = node->resolved_symbol_id;

    if (id == GLOBAL_SYMBOL_ID_NONE) {
        return MAKE_ERROR();
    }

    CompileTimeValue *slot = load_slot(interpreter, slot_of(interpreter, id));

    return slot ? *slot : MAKE_ERROR();
}

/*
 *  ===================================
 *
 *             Function Call
 *
 *  ===================================
 */

static CompileTimeValue eval_function_call(Interpreter *interpreter, AstNode *node) {
    Workspace *workspace = driver.workspaces[interpreter->workspace_id];

    SymbolId symbol_id = node->resolved_symbol_id;
    Symbol *symbol     = &workspace->global_symbol_table.symbols[symbol_id];

    if (!resolve_symbol(workspace, symbol_id)) {
        return MAKE_ERROR();
    }

    File *file = workspace->file_interner.entries[symbol->file_id];

    AstNodeId function_node_id = symbol->ast_node_id;
    AstNode *function_node     = &file->ast.nodes[function_node_id];

    u32 count = node->as.func_call.arguments.count;

    if (count > MAX_CALL_ARGUMENTS) {
        diagnostic_add_token_span(
            &driver.global_diagnostic_engine,
            interpreter->file,
            DIAG_ERROR,
            node->tokens,
            "compile time execution supports a max of 32 arguments for a function",
            null
        );

        return MAKE_ERROR();
    }

    CompileTimeValue arguments[MAX_CALL_ARGUMENTS];

    for (u32 i = 0; i < count; i += 1) {
        CompileTimeValue value = EVAL_NODE(interpreter, node->as.func_call.arguments.ids[i]);

        if (value.kind == COMPILE_TIME_ERROR) {
            return MAKE_ERROR();
        }

        arguments[i] = value;
    }

    if (!stack_enter_frame(interpreter, symbol_id, node->id)) {
        return MAKE_ERROR();
    }

    for (u32 i = 0; i < count; i += 1) {
        CompileTimeValue *slot = stack_get_slot(interpreter, i);

        *slot = arguments[i];
    }

    CompileTimeValue result = {0};

    if (function_node->flags & AST_FLAG_FOREIGN || function_node->flags & AST_FLAG_INTRINSIC) {
        result = call_foreign_function(workspace, symbol, arguments, count);
    } else {
        result = EVAL_NODE(interpreter, function_node->as.func_decl.body);
    }

    stack_exit_frame(interpreter);

    return result;
}

/*
 *  ===================================
 *
 *              Unary Op
 *
 *  ===================================
 */

static CompileTimeValue eval_unary_op(Interpreter *interpreter, AstNode *node) {
    switch (node->as.unary_op.op) {
    case TOK_PLUS: {
        return EVAL_NODE(interpreter, node->as.unary_op.operand);
    }

    case TOK_MINUS: {
        CompileTimeValue value = EVAL_NODE(interpreter, node->as.unary_op.operand);

        if (value.kind == COMPILE_TIME_INTEGER) {
            return MAKE_VALUE(COMPILE_TIME_INTEGER, -value.as.integer);
        } else {
            return MAKE_VALUE(COMPILE_TIME_FLOATING, -value.as.floating);
        }
    }

    case TOK_STAR: {
        CompileTimeValue *address = eval_lvalue(interpreter, node);
        return address ? *address : MAKE_ERROR();
    }

    case TOK_AMP: {
        AstNode *operand = get_node(interpreter, node->as.unary_op.operand);

        if (operand->resolved_symbol_id == GLOBAL_SYMBOL_ID_NONE) {
            return MAKE_ERROR();
        }

        if (operand->kind == AST_UNARY_OP && operand->as.unary_op.op == TOK_STAR) {
            return EVAL_NODE(interpreter, operand->as.unary_op.operand);
        }

        return MAKE_VALUE(COMPILE_TIME_POINTER, slot_of(interpreter, operand->resolved_symbol_id));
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

static CompileTimeValue eval_binary_op(Interpreter *interpreter, AstNode *node) {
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

static CompileTimeValue eval_binary_op_assignment(Interpreter *interpreter, AstNode *node) {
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
        } else {
            UNREACHABLE("+=");
        }
    } break;

    case TOK_MINUS_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer -= value.as.integer;
        } else if (address->kind == COMPILE_TIME_FLOATING) {
            address->as.floating -= value.as.floating;
        } else {
            UNREACHABLE("-=");
        }
    } break;

    case TOK_STAR_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer *= value.as.integer;
        } else if (address->kind == COMPILE_TIME_FLOATING) {
            address->as.floating *= value.as.floating;
        } else {
            UNREACHABLE("*=");
        }
    } break;

    case TOK_SLASH_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer /= value.as.integer;
        } else if (address->kind == COMPILE_TIME_FLOATING) {
            address->as.floating /= value.as.floating;
        } else {
            UNREACHABLE("/=");
        }
    } break;

    case TOK_PERCENT_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer %= value.as.integer;
        } else {
            UNREACHABLE("%%=");
        }
    } break;

    case TOK_SHL_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer <<= value.as.integer;
        } else {
            UNREACHABLE("<<=");
        }
    } break;

    case TOK_SHR_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer >>= value.as.integer;
        } else {
            UNREACHABLE(">>=");
        }
    } break;

    case TOK_AMP_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer &= value.as.integer;
        } else {
            UNREACHABLE("&=");
        }
    } break;

    case TOK_PIPE_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer |= value.as.integer;
        } else {
            UNREACHABLE("|=");
        }
    } break;

    case TOK_CARET_EQ: {
        if (address->kind == COMPILE_TIME_INTEGER) {
            address->as.integer ^= value.as.integer;
        } else {
            UNREACHABLE("^=");
        }
    } break;

    default: {
        UNREACHABLE("Invalid assignment operator %s", TOKEN_KIND_STRINGS[node->as.binary_op.op]);
    }
    }

    return *address;
}

static CompileTimeValue eval_binary_op_arithmetic(Interpreter *interpreter, AstNode *node) {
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

static CompileTimeValue eval_binary_op_comparison(Interpreter *interpreter, AstNode *node) {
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
            return MAKE_VALUE(COMPILE_TIME_BOOLEAN, lhs.as.integer < rhs.as.integer);
        } else if (lhs.kind == COMPILE_TIME_FLOATING) {
            return MAKE_VALUE(COMPILE_TIME_BOOLEAN, lhs.as.floating < rhs.as.floating);
        }

        UNREACHABLE("Unsupported rn!");
    }

    case TOK_LT_EQ: {
        if (lhs.kind == COMPILE_TIME_INTEGER) {
            return MAKE_VALUE(COMPILE_TIME_BOOLEAN, lhs.as.integer <= rhs.as.integer);
        } else if (lhs.kind == COMPILE_TIME_FLOATING) {
            return MAKE_VALUE(COMPILE_TIME_BOOLEAN, lhs.as.floating <= rhs.as.floating);
        }

        UNREACHABLE("Unsupported rn!");
    }

    case TOK_GT: {
        if (lhs.kind == COMPILE_TIME_INTEGER) {
            return MAKE_VALUE(COMPILE_TIME_BOOLEAN, lhs.as.integer > rhs.as.integer);
        } else if (lhs.kind == COMPILE_TIME_FLOATING) {
            return MAKE_VALUE(COMPILE_TIME_BOOLEAN, lhs.as.floating > rhs.as.floating);
        }

        UNREACHABLE("Unsupported rn!");
    }

    case TOK_GT_EQ: {
        if (lhs.kind == COMPILE_TIME_INTEGER) {
            return MAKE_VALUE(COMPILE_TIME_BOOLEAN, lhs.as.integer >= rhs.as.integer);
        } else if (lhs.kind == COMPILE_TIME_FLOATING) {
            return MAKE_VALUE(COMPILE_TIME_BOOLEAN, lhs.as.floating >= rhs.as.floating);
        }

        UNREACHABLE("Unsupported rn!");
    }

    default: {
        UNREACHABLE("Impossible comparison operator %s", TOKEN_KIND_STRINGS[node->as.binary_op.op]);
    }
    }
}

static CompileTimeValue eval_binary_op_logical(Interpreter *interpreter, AstNode *node) {
    CompileTimeValue lhs = EVAL_NODE(interpreter, node->as.binary_op.lhs);

    if (lhs.kind != COMPILE_TIME_BOOLEAN) {
        return MAKE_ERROR();
    }

    if (node->as.binary_op.op == TOK_AMP_AMP) {
        if (!lhs.as.boolean) {
            return MAKE_VALUE(COMPILE_TIME_BOOLEAN, false);
        } else {
            CompileTimeValue rhs = EVAL_NODE(interpreter, node->as.binary_op.rhs);
            return MAKE_VALUE(COMPILE_TIME_BOOLEAN, rhs.as.boolean);
        }
    } else {
        if (lhs.as.boolean) {
            return MAKE_VALUE(COMPILE_TIME_BOOLEAN, true);
        } else {
            CompileTimeValue rhs = EVAL_NODE(interpreter, node->as.binary_op.rhs);
            return MAKE_VALUE(COMPILE_TIME_BOOLEAN, rhs.as.boolean);
        }
    }
}
/*
 *  ===================================
 *
 *               Blocks
 *
 *  ===================================
 */

static CompileTimeValue eval_block(Interpreter *interpreter, AstNode *node) {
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

    return MAKE_VOID();
}

static CompileTimeValue eval_variable_declaration(Interpreter *interpreter, AstNode *node) {
    SymbolId id = node->resolved_symbol_id;

    if (id == GLOBAL_SYMBOL_ID_NONE) {
        return MAKE_ERROR();
    }

    CompileTimeValue value = EVAL_NODE(interpreter, node->as.variable_decl.init_expr);

    if (value.kind == COMPILE_TIME_ERROR) {
        return MAKE_ERROR();
    }

    CompileTimeValue *slot = load_slot(interpreter, slot_of(interpreter, id));

    if (slot == null) {
        return MAKE_ERROR();
    }

    return *slot = value;
}

/*
 *  ===================================
 *
 *               LValues
 *
 *  ===================================
 */

static CompileTimeValue *eval_lvalue(Interpreter *interpreter, AstNode *node) {

    if (node->kind == AST_UNARY_OP && node->as.unary_op.op == TOK_STAR) {
        CompileTimeValue value = EVAL_NODE(interpreter, node->as.unary_op.operand);

        if (value.kind != COMPILE_TIME_POINTER || value.as.pointer.kind != CT_POINTER_SLOT) {
            return null;
        }

        return load_slot(interpreter, value.as.pointer);
    }

    SymbolId id = node->resolved_symbol_id;

    assert(id < interpreter->map_capacity);

    return load_slot(interpreter, slot_of(interpreter, id));
    ;
}

static CompileTimePointer slot_of(Interpreter *interpreter, SymbolId id) {
    Workspace *workspace = driver.workspaces[interpreter->workspace_id];
    Symbol *symbol       = &workspace->global_symbol_table.symbols[id];

    if (symbol->flags & AST_FLAG_TOP_DECL) {
        return MAKE_POINTER(CT_POINTER_SLOT, id);
    }

    u32 local_index = symbol->kind == SYMBOL_PARAMETER
                          ? symbol->as.parameter_symbol.local_index
                          : symbol->as.variable_symbol.local_index;

    CompileTimeValue *slot = stack_get_slot(interpreter, local_index);

    return MAKE_POINTER(CT_POINTER_STACK, (u32)(slot - interpreter->call_stack.stack));
}

static CompileTimeValue *load_slot(Interpreter *interpreter, CompileTimePointer p) {
    switch (p.kind) {
    case CT_POINTER_SLOT: {
        assert(p.as.slot < interpreter->map_capacity);

        return &interpreter->map[p.as.slot];
    }

    case CT_POINTER_STACK: {
        if (p.as.stack >= interpreter->call_stack.stack_top) {
            return null;
        }

        return &interpreter->call_stack.stack[p.as.stack];
    }

    default: {
        return null;
    }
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

/*
 *  =================================
 *
 *           Stack Functions
 *
 *  =================================
 */

static inline CompileTimeValue *stack_get_slot(Interpreter *interpreter, u32 local_index) {
    CallStack *call_stack = &interpreter->call_stack;

    if (call_stack->frame_top <= 0) {
        return null;
    }

    u32 index = call_stack->frames[call_stack->frame_top - 1].stack_base + local_index;
    assert(index < call_stack->stack_top);

    return &call_stack->stack[index];
}

static CallFrame *stack_enter_frame(Interpreter *interpreter, SymbolId id, AstNodeId call_site) {
    CallStack *call_stack = &interpreter->call_stack;
    Workspace *workspace  = driver.workspaces[interpreter->workspace_id];
    Symbol *symbol        = &workspace->global_symbol_table.symbols[id];

    u32 local_count = symbol->as.function_symbol.local_count;

    if (
        call_stack->frame_top >= call_stack->frame_capacity ||
        local_count > call_stack->stack_capacity - call_stack->stack_top
    ) {
        AstNode *caller = &interpreter->file->ast.nodes[call_site];

        str8 msg = DIAGNOSTIC_ALLOC_MSG((&driver.global_diagnostic_engine));

        snprintf(msg.ptr, msg.len, "stack overflow during compile time execution [%u frames]", call_stack->frame_top);

        diagnostic_add_token_span(
            &driver.global_diagnostic_engine,
            interpreter->file,
            DIAG_ERROR,
            caller->tokens,
            msg.ptr,
            "this call exceeds the compile time stack limit"
        );

        return null;
    }

    CallFrame *frame = &call_stack->frames[call_stack->frame_top++];

    frame->function    = id;
    frame->call_site   = call_site;
    frame->caller_file = interpreter->file;
    frame->stack_base  = call_stack->stack_top;

    memset(&call_stack->stack[call_stack->stack_top], 0, local_count * sizeof(CompileTimeValue));

    call_stack->stack_top += local_count;

    interpreter->file = workspace->file_interner.entries[symbol->file_id];

    return frame;
}

static void stack_exit_frame(Interpreter *interpreter) {
    assert(interpreter->call_stack.frame_top > 0);

    CallFrame *frame = &interpreter->call_stack.frames[--interpreter->call_stack.frame_top];

    interpreter->call_stack.stack_top = frame->stack_base;
    interpreter->file                 = frame->caller_file;
}

/*
 *  =================================
 *
 *         Creation/Destruction
 *
 *  =================================
 */

void interpreter_init(Interpreter *interpreter, WorkspaceId id) {
    Workspace *workspace = driver.workspaces[id];

    interpreter->file         = null;
    interpreter->workspace_id = id;

    u32 capacity = NEXT_POWER_OF_TWO(workspace->global_symbol_table.symbol_count);

    interpreter->map          = lily_calloc(capacity, sizeof(CompileTimeValue));
    interpreter->map_capacity = capacity;

    constexpr u64 MAX_STACK_SIZE = KB(32);
    constexpr u64 MAX_FRAME_SIZE = KB(32);

    constexpr u32 STACK_CAPACITY = MAX_STACK_SIZE / sizeof(CompileTimeValue);
    constexpr u32 FRAME_CAPACITY = MAX_FRAME_SIZE / sizeof(CallFrame);

    interpreter->call_stack.stack          = lily_calloc(STACK_CAPACITY, sizeof(CompileTimeValue));
    interpreter->call_stack.stack_top      = 0;
    interpreter->call_stack.stack_capacity = STACK_CAPACITY;

    interpreter->call_stack.frames         = lily_calloc(FRAME_CAPACITY, sizeof(CallFrame));
    interpreter->call_stack.frame_top      = 0;
    interpreter->call_stack.frame_capacity = FRAME_CAPACITY;
}

void interpreter_destroy(Interpreter *interpreter) {
    lily_free(interpreter->map);
    lily_free(interpreter->call_stack.stack);
    lily_free(interpreter->call_stack.frames);
}
