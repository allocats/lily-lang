#include "symbols/resolve/statements/statements.h"
#include "ast/kinds.h"
#include "ast/types.h"
#include "diagnostics/diagnostics.h"
#include "driver/types.h"
#include "ids.h"
#include "interpreter/interpreter.h"
#include "interpreter/value/types.h"
#include "interpreter/value/value.h"
#include "resolver_stack/types.h"
#include "string_interner/global/interner.h"
#include "symbols/resolve/errors/errors.h"
#include "symbols/resolve/expressions/expressions.h"
#include "symbols/resolve/resolve.h"
#include "symbols/resolve/type_expressions/type_expressions.h"
#include "symbols/symbol/kinds.h"
#include "symbols/table/global/table.h"
#include "types/conversions/conversions.h"
#include "types/conversions/types.h"
#include "types/entries/entries.h"
#include "utils/macros.h"

#include <assert.h>

extern Driver driver;

/*
 *  ==============================
 *
 *      Variable Declarations
 *
 *  ==============================
 */

bool resolve_variable_declaration(Resolver *r, AstNode *node) {
    assert(node->kind == AST_VARIABLE_DECL);

    StringId global_string_id = node->as.variable_decl.name;

    if (node->as.variable_decl.name_converted_to_global == false) {
        global_string_id = global_string_from_local_id(node->as.variable_decl.name);

        node->as.variable_decl.name                     = global_string_id;
        node->as.variable_decl.name_converted_to_global = true;
    }

    SymbolId symbol_id = global_symbol_table_lookup(r->symbol_table, r->scope_id, global_string_id);

    if (symbol_id != GLOBAL_SYMBOL_ID_NONE) {
        resolver_error_symbol_redefined(r, node, symbol_id, global_string_id);
        return false;
    }

    symbol_id = global_scope_intern(r->symbol_table, r->scope_id, global_string_id);

    Symbol *symbol = resolver_get_symbol(r, symbol_id);

    symbol->kind        = SYMBOL_VARIABLE;
    symbol->state       = RESOLVE_RESOLVING;
    symbol->flags       = node->flags;
    symbol->file_id     = r->file->id;
    symbol->ast_node_id = node->id;

    node->resolved_symbol_id = symbol_id;

    Symbol *function_symbol = resolver_get_symbol(r, r->current_symbol_id);

    symbol = resolver_get_symbol(r, symbol_id);

    symbol->as.variable_symbol.local_index = function_symbol->as.function_symbol.local_count++;

    if (node->as.variable_decl.type_expr != AST_NODE_ID_NONE) {
        TypeId type_id = resolve_type_expression(r, node->as.variable_decl.type_expr);

        node->resolved_type_id = type_id;

        symbol->as.variable_symbol.type_id = type_id;

        if (type_id == TYPE_ID_NONE) {
            symbol->state = RESOLVE_ERROR;
            return false;
        }

        if (node->as.variable_decl.init_expr != AST_NODE_ID_NONE) {
            AstNode *init_expr_node = &r->ast->nodes[node->as.variable_decl.init_expr];

            TypeId expr_type_id = resolve_expression(r, init_expr_node, type_id);

            if (expr_type_id == TYPE_ID_NONE) {
                symbol->state = RESOLVE_ERROR;
                return false;
            }

            if (!types_are_assignable(r->type_table, r->builtin_types, type_id, expr_type_id)) {
                resolver_mismatched_types(r, init_expr_node, type_id, expr_type_id);
                symbol->state = RESOLVE_ERROR;
                return false;
            }

            TypeConversion conversion = types_implicit_conversion(r->type_table, r->builtin_types, expr_type_id, type_id);

            init_expr_node->resolved_type_conversion = conversion;
        }
    } else {
        AstNode *init_expr_node = &r->ast->nodes[node->as.variable_decl.init_expr];

        TypeId type_id = resolve_expression(r, init_expr_node, TYPE_ID_NONE);

        if (type_id == TYPE_ID_NONE) {
            symbol->state = RESOLVE_ERROR;
            return false;
        }

        node->resolved_type_id = type_id;

        symbol->as.variable_symbol.type_id = type_id;
    }

    if (node->resolved_type_id == r->builtin_types->type_void) {
        str8 msg = DIAGNOSTIC_ALLOC_MSG((&driver.global_diagnostic_engine));

        str8 name_str = r->ws->global_string_interner.entries[global_string_id].str;

        snprintf(msg.ptr, msg.len, "'%.*s' cannot be of type 'void'", STR8_FMT(name_str));

        diagnostic_add_token_span(
            &driver.global_diagnostic_engine,
            r->file,
            DIAG_ERROR,
            node->tokens,
            msg.ptr,
            "add indirection '*void' or use a different type"
        );

        symbol->state = RESOLVE_ERROR;
        return false;
    }

    if (symbol->flags & AST_FLAG_CONSTANT && !(symbol->flags & AST_FLAG_FOREIGN)) {
        assert(node->as.variable_decl.init_expr != AST_NODE_ID_NONE);

        AstNodeId init_expr_id = node->as.variable_decl.init_expr;

        CompileTimeValue value = interpreter_eval_node(&r->ws->interpreter, r->file, init_expr_id);

        if (value.kind == COMPILE_TIME_ERROR) {
            resolver_initializer_is_not_constant(r, node, global_string_id);

            symbol->state = RESOLVE_ERROR;

            return false;
        }

        AstNodeId value_id = modify_ast_node_from_compile_time_value(&r->ws->interpreter, value, init_expr_id);

        if (value_id == AST_NODE_ID_NONE) {
            return false;
        } else {
            node->as.variable_decl.init_expr = value_id;
        }
    }

    if (node->as.variable_decl.alignment_directive != AST_NODE_ID_NONE) {
        AstNodeId directive_id  = node->as.variable_decl.alignment_directive;
        AstNode *directive_node = &r->file->ast.nodes[directive_id];

        AstNodeId expr_id  = directive_node->as.align_directive.expr;
        AstNode *expr_node = &r->file->ast.nodes[expr_id];

        CompileTimeValue alignment = interpreter_eval_node(&r->ws->interpreter, r->file, expr_id);

        if (alignment.kind == COMPILE_TIME_ERROR) {
            diagnostic_add_token_span(
                &driver.global_diagnostic_engine,
                r->file,
                DIAG_ERROR,
                expr_node->tokens,
                "#align value is not a compile time constant",
                "this value must be known at compile time"
            );

            return false;
        } else {
            if (alignment.kind != COMPILE_TIME_INTEGER) {
                diagnostic_add_token_span(
                    &driver.global_diagnostic_engine,
                    r->file,
                    DIAG_ERROR,
                    expr_node->tokens,
                    "#align value is not an integer",
                    "this value must be know an integer"
                );

                return false;
            } else {
                modify_ast_node_from_compile_time_value(&r->ws->interpreter, alignment, directive_id);
            }
        }
    }

    symbol->state = RESOLVE_RESOLVED;

    return true;
}
/*
 *  =========================
 *
 *      Defer statements      
 *
 *  =========================
 */

bool resolve_defer_statement(Resolver *r, AstNode *node) {
    assert(node->kind == AST_DEFER_STMT);

    AstNode *expression = &r->ast->nodes[node->as.defer_stmt.expr];

    TypeId expression_type_id = resolve_expression(r, expression, TYPE_ID_NONE);

    if (expression_type_id == TYPE_ID_NONE) {
        return false;
    }

    node->resolved_type_id = expression_type_id;

    return true;
}

/*
 *  ==============================
 *
 *      Return statements      
 *
 *  ==============================
 */

TypeId resolve_return_statement(Resolver *r, AstNode *node, TypeId expected_type) {
    assert(node->kind == AST_RETURN_STMT);

    if (node->as.return_stmt.expr == AST_NODE_ID_NONE) {
        if (expected_type == r->builtin_types->type_void) {
            return expected_type;
        } else {
            AstNode *expression = &r->ast->nodes[node->as.return_stmt.expr];

            TypeId expression_type_id = resolve_expression(r, expression, expected_type);

            if (expression_type_id == TYPE_ID_NONE) {
                return TYPE_ID_NONE;
            }

            resolver_mismatched_types(r, node, expected_type, expression_type_id);

            return TYPE_ID_NONE;
        }
    }

    AstNode *expression = &r->ast->nodes[node->as.return_stmt.expr];

    TypeId expression_type_id = resolve_expression(r, expression, expected_type);

    if (expression_type_id == TYPE_ID_NONE) {
        return TYPE_ID_NONE;
    }

    node->resolved_type_id = expression_type_id;

    if (expected_type != TYPE_ID_NONE) {
        if (!types_are_assignable(r->type_table, r->builtin_types, expected_type, expression_type_id)) {
            resolver_mismatched_types(r, node, expected_type, expression_type_id);
            return TYPE_ID_NONE;
        }

        return expected_type;
    }

    return expression_type_id;
}

/*
 *  ==============================
 *
 *          If statements      
 *
 *  ==============================
 */

TypeId resolve_if_statement(Resolver *r, AstNode *node, TypeId expected_type) {
    assert(node->kind == AST_IF_STMT);

    TypeId bool_type = r->builtin_types->type_bool;

    u32 branch_count = node->as.if_stmt.branches.count;

    for (u32 i = 0; i < branch_count; i += 1) {
        AstNodeId branch_id  = node->as.if_stmt.branches.ids[i];
        AstNode *branch_node = &r->file->ast.nodes[branch_id];

        AstNodeId condition_id  = branch_node->as.branch.condition;
        AstNode *condition_node = &r->file->ast.nodes[condition_id];

        TypeId condition_type = resolve_expression(r, condition_node, bool_type);

        if (condition_type == TYPE_ID_NONE) {
            return TYPE_ID_NONE;
        }

        if (condition_type != bool_type) {
            resolver_mismatched_types(r, condition_node, bool_type, condition_type);
            return TYPE_ID_NONE;
        }

        resolver_enter_scope(r);

        TypeId block_type = resolve_block(r, branch_node->as.branch.body, expected_type);

        resolver_exit_scope(r);

        if (block_type == TYPE_ID_NONE) {
            return TYPE_ID_NONE;
        }
    }

    const AstNodeId else_block_id = node->as.if_stmt.else_block;

    if (else_block_id != AST_NODE_ID_NONE) {
        resolver_enter_scope(r);

        TypeId block_type = resolve_block(r, else_block_id, expected_type);

        resolver_exit_scope(r);

        if (block_type == TYPE_ID_NONE) {
            return TYPE_ID_NONE;
        }
    }

    return expected_type;
}

/*
 *  ==============================
 *
 *          While Loop
 *
 *  ==============================
 */

TypeId resolve_while_loop(Resolver *r, AstNode *node, TypeId expected_type) {
    assert(node->kind == AST_WHILE_LOOP);

    TypeId bool_type = r->builtin_types->type_bool;

    AstNodeId condition_id  = node->as.while_loop.condition;
    AstNode *condition_node = &r->ast->nodes[condition_id];

    TypeId condition_type = resolve_expression(r, condition_node, bool_type);

    if (condition_type == TYPE_ID_NONE) {
        return TYPE_ID_NONE;
    }

    if (condition_type != bool_type) {
        resolver_mismatched_types(r, condition_node, bool_type, condition_type);
        return TYPE_ID_NONE;
    }

    resolver_enter_scope(r);

    TypeId block_type = resolve_block(r, node->as.while_loop.body, expected_type);

    resolver_exit_scope(r);

    return block_type;
}

/*
 *  ==============================
 *
 *            For Loop
 *
 *  ==============================
 */

TypeId resolve_for_loop(Resolver *r, AstNode *node, TypeId expected_type) {
    assert(node->kind == AST_FOR_LOOP);

    AstNodeId init_id = node->as.for_loop.init;
    AstNodeId cond_id = node->as.for_loop.cond;
    AstNodeId step_id = node->as.for_loop.step;

    if (init_id == AST_NODE_ID_NONE || cond_id == AST_NODE_ID_NONE || step_id == AST_NODE_ID_NONE) {
        return TYPE_ID_NONE;
    }

    AstNode *init_node = &r->file->ast.nodes[init_id];
    AstNode *cond_node = &r->file->ast.nodes[cond_id];
    AstNode *step_node = &r->file->ast.nodes[step_id];

    resolver_enter_scope(r);

    if (!resolve_variable_declaration(r, init_node)) {
        return TYPE_ID_NONE;
    }

    TypeId type_hint = init_node->resolved_type_id;

    if (type_hint == TYPE_ID_NONE) {
        return TYPE_ID_NONE;
    }

    TypeId cond_type = resolve_expression(r, cond_node, type_hint);

    if (cond_type == TYPE_ID_NONE) {
        return TYPE_ID_NONE;
    }

    if (cond_type != r->builtin_types->type_bool) {
        resolver_mismatched_types(r, cond_node, r->builtin_types->type_bool, cond_type);

        return TYPE_ID_NONE;
    }

    TypeId step_type = resolve_expression(r, step_node, type_hint);

    if (step_type == TYPE_ID_NONE) {
        return TYPE_ID_NONE;
    }

    if (step_type != type_hint) {
        resolver_mismatched_types(r, step_node, type_hint, step_type);

        return TYPE_ID_NONE;
    }

    TypeId block_type = resolve_block(r, node->as.for_loop.body, expected_type);

    resolver_exit_scope(r);

    return block_type;
}
