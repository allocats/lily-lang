#include "symbols/resolve/resolve.h"
#include "ast/kinds.h"
#include "ast/types.h"
#include "diagnostics/diagnostics.h"
#include "diagnostics/types.h"
#include "driver/types.h"
#include "ids.h"
#include "interpreter/interpreter.h"
#include "interpreter/value/types.h"
#include "interpreter/value/value.h"
#include "resolver_stack/stack.h"
#include "resolver_stack/types.h"
#include "string_interner/global/interner.h"
#include "symbols/resolve/errors/errors.h"
#include "symbols/resolve/expressions/expressions.h"
#include "symbols/resolve/statements/statements.h"
#include "symbols/resolve/type_expressions/type_expressions.h"
#include "symbols/resolve/types.h"
#include "symbols/symbol/kinds.h"
#include "symbols/table/global/table.h"
#include "types/builtins/types.h"
#include "types/entries/entries.h"
#include "types/entries/kinds.h"
#include "types/table/table.h"
#include "utils/macros.h"
#include "utils/types.h"
#include "workspace/flags.h"
#include "workspace/types.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

extern Driver driver;

/*
 *
 * StringId for the name "main" used for storing the entrypoint 
 *
 */

static StringId main_string_id = GLOBAL_STRING_ID_NONE;
static StringId type_info_string_id = GLOBAL_STRING_ID_NONE;
static StringId type_table_string_id = GLOBAL_STRING_ID_NONE;

/*
 *
 * Forward declarations
 *
 */

static bool resolve_symbol_body(Workspace *ws, SymbolId id);

static bool resolve_import(Resolver *r, SymbolId id);
static bool resolve_enum(Resolver *r, SymbolId id);
static bool resolve_struct(Resolver *r, SymbolId id);
static bool resolve_union(Resolver *r, SymbolId id);
static bool resolve_function(Resolver *r, SymbolId id);
static bool resolve_global_variable(Resolver *r, SymbolId id);

static bool node_returns(Resolver *r, const AstNodeId id);
static bool check_if_function_returns(Resolver *r, const AstNode *node);

bool resolve_symbols(Workspace *ws) {
    u32 count = ws->global_symbol_table.symbol_count;

    main_string_id = global_string_intern_cstr(&ws->global_string_interner, "main");
    type_info_string_id = global_string_intern_cstr(&ws->global_string_interner, "TypeInfo");
    type_table_string_id = global_string_intern_cstr(&ws->global_string_interner, "type_table");

    assert(main_string_id != GLOBAL_STRING_ID_NONE);

    bool result = true;

    for (SymbolId i = 0; i < count; i += 1) {
        Symbol *symbol = &ws->global_symbol_table.symbols[i];

        if (symbol->file_id != FILE_ID_NONE) {
            File *file               = ws->file_interner.entries[symbol->file_id];
            AstNode *node            = &file->ast.nodes[symbol->ast_node_id];
            node->resolved_symbol_id = i;
        }

        if (!resolve_symbol(ws, i)) {
            result = false;
        }
    }

    if (ws->entry_point_id == GLOBAL_SYMBOL_ID_NONE && !(ws->options.flags & WORKSPACE_FLAG_NO_OUTPUT)) {
        diagnostic_add_generic(
            &driver.global_diagnostic_engine,
            DIAG_ERROR,
            "no entrypoint function (main) found for Workspace %u (\"%.*s\")\n",
            ws->id,
            STR8_FMT(ws->name)
        );

        result = false;
    }

    Resolver r = {
        .current_symbol_id = GLOBAL_SYMBOL_ID_NONE,
        .symbol_table      = &ws->global_symbol_table,
        .type_table        = &ws->type_table,
        .ws                = ws,
        .builtin_types     = &ws->builtin_types,
        .interner          = &ws->global_string_interner
    };

    for (u32 i = 0; i < ws->file_interner.count; i += 1) {
        File *file = ws->file_interner.entries[i];

        r.ast      = &file->ast;
        r.file     = file;
        r.scope_id = file->scope_id;

        for (u32 k = 0; k < file->ast.count; k += 1) {
            AstNode *node = &file->ast.nodes[k];

            if (node->flags & AST_FLAG_TOP_DECL && node->kind == AST_EXECUTE_DIRECTIVE) {
                TypeId type = resolve_expression(&r, node, TYPE_ID_NONE);

                if (type == AST_NODE_ID_NONE) {
                    result = false;
                }
            }
        }
    }

    return result;
}

bool resolve_symbol(Workspace *ws, SymbolId id) {
    assert(id != GLOBAL_SYMBOL_ID_NONE);

    Symbol *symbol = &ws->global_symbol_table.symbols[id];

    if (symbol->state == RESOLVE_RESOLVED) {
        return true;
    }

    if (symbol->state == RESOLVE_ERROR) {
        return false;
    }

    ResolveQuery query = {
        .kind      = QUERY_SYMBOL,
        .as.symbol = id
    };

    if (symbol->state == RESOLVE_RESOLVING) {
        i32 cycle_start = resolver_stack_find(query);

        if (cycle_start == -1) {
            UNREACHABLE("Resolver cycle");
        } else {
            DiagnosticEngine *diagnostic_engine = &driver.global_diagnostic_engine;

            File *file = ws->file_interner.entries[symbol->file_id];

            const AstNode *node = &file->ast.nodes[symbol->ast_node_id];

            str8 name = ws->global_string_interner.entries[symbol->name_id].str;

            str8 msg  = DIAGNOSTIC_ALLOC_MSG(diagnostic_engine);
            str8 help = DIAGNOSTIC_ALLOC_MSG(diagnostic_engine);

            snprintf(msg.ptr, msg.len, "'%.*s' embeds itself recursively", STR8_FMT(name));

            if (symbol->kind == SYMBOL_STRUCT || symbol->kind == SYMBOL_UNION || symbol->kind == SYMBOL_ENUM) {
                snprintf(help.ptr, help.len, "add indirection: *%.*s", STR8_FMT(name));
            } else {
                snprintf(help.ptr, help.len, "invalid declaration value '%.*s'", STR8_FMT(name));
            }

            diagnostic_add_token_span(
                &driver.global_diagnostic_engine,
                file,
                DIAG_ERROR,
                node->tokens,
                msg.ptr,
                help.ptr
            );
        }

        symbol->state = RESOLVE_ERROR;

        return false;
    }

    symbol->state = RESOLVE_RESOLVING;

    if (!resolver_stack_push(query)) {
        DiagnosticEngine *diagnostic_engine = &driver.global_diagnostic_engine;

        File *file = ws->file_interner.entries[symbol->file_id];

        const AstNode *node = &file->ast.nodes[symbol->ast_node_id];

        str8 name = ws->global_string_interner.entries[symbol->name_id].str;

        str8 msg  = DIAGNOSTIC_ALLOC_MSG(diagnostic_engine);
        str8 help = DIAGNOSTIC_ALLOC_MSG(diagnostic_engine);

        snprintf(msg.ptr, msg.len, "'%.*s' embeds itself recursively too much (reached stack limit)", STR8_FMT(name));
        snprintf(help.ptr, help.len, "please stop what you are doing and seek help");

        diagnostic_add_token_span(
            &driver.global_diagnostic_engine,
            file,
            DIAG_ERROR,
            node->tokens,
            msg.ptr,
            help.ptr
        );

        symbol->state = RESOLVE_ERROR;

        return false;
    }

    bool result = resolve_symbol_body(ws, id);

    resolver_stack_pop();

    symbol->state = result ? RESOLVE_RESOLVED : RESOLVE_ERROR;

    return result;
}

static bool resolve_symbol_body(Workspace *ws, SymbolId id) {
    assert(id != GLOBAL_SYMBOL_ID_NONE);

    const Symbol *symbol = &ws->global_symbol_table.symbols[id];

    File *file = ws->file_interner.entries[symbol->file_id];

    Resolver r = {
        .ast               = &file->ast,
        .builtin_types     = &ws->builtin_types,
        .current_symbol_id = id,
        .file              = file,
        .interner          = &ws->global_string_interner,
        .scope_id          = file->scope_id,
        .symbol_table      = &ws->global_symbol_table,
        .type_table        = &ws->type_table,
        .ws                = ws,
    };

    switch (symbol->kind) {
    case SYMBOL_IMPORT:
        return resolve_import(&r, id);

    case SYMBOL_ENUM:
        return resolve_enum(&r, id);

    case SYMBOL_STRUCT:
        return resolve_struct(&r, id);

    case SYMBOL_UNION:
        return resolve_union(&r, id);

    case SYMBOL_FUNCTION:
        return resolve_function(&r, id);

    case SYMBOL_VARIABLE:
        return resolve_global_variable(&r, id);

    case SYMBOL_ERROR:
        return false;

    default:
        UNREACHABLE("Found %s, ID=%u", SYMBOL_KIND_STRINGS[symbol->kind], id);
    }
}

static bool resolve_import(Resolver *r, SymbolId id) {
    Symbol *symbol = &r->symbol_table->symbols[id];

    File *file = r->ws->file_interner.entries[symbol->as.import_symbol.file_id];

    symbol->as.import_symbol.scope_id = file->scope_id;

    return true;
}

static bool resolve_enum(Resolver *r, SymbolId id) {
    Symbol *symbol = resolver_get_symbol(r, id);
    assert(symbol->kind == SYMBOL_ENUM);

    TypeId enum_type_id = type_table_intern_nominal(r->type_table, TYPE_ENUM, id);
    assert(enum_type_id != TYPE_ID_NONE);

    Type *enum_type = &r->type_table->entries[enum_type_id];

    symbol->as.enum_symbol.resolved_type_id = enum_type_id;

    u32 variant_count = symbol->as.enum_symbol.variant_count;

    if (variant_count != 0) {
        u64 variants_size = sizeof(SymbolId) * variant_count;

        symbol->as.enum_symbol.variants = arena_alloc(&r->symbol_table->symbol_data_arena, variants_size);

        memset(symbol->as.enum_symbol.variants, U8_MAX, variants_size);
    }

    /*
     *
     * backup the state
     *
     */
    File *r_file_restore    = r->file;
    ScopeId r_scope_restore = r->scope_id;

    /*
     *
     * set the new state
     *
     */
    File *file = r->ws->file_interner.entries[symbol->file_id];

    AstNode *node = &file->ast.nodes[symbol->ast_node_id];
    assert(node->kind == AST_ENUM_DECL);

    AstNodeId type_expr_id = node->as.enum_decl.type_expr;

    TypeId underlying_type = r->builtin_types->type_i32;

    if (type_expr_id != AST_NODE_ID_NONE) {
        AstNode *type_expr_node = &r->file->ast.nodes[type_expr_id];

        underlying_type = resolve_expression(r, type_expr_node, TYPE_ID_NONE);

        if (underlying_type == TYPE_ID_NONE) {
            return false;
        }

        if (!type_is_int(r->builtin_types, underlying_type)) {
            str8 name = r->interner->entries[symbol->name_id].str;

            str8 msg = DIAGNOSTIC_ALLOC_MSG((&driver.global_diagnostic_engine));

            snprintf(msg.ptr, msg.len, "the underlying type of enum '%.*s' is not an integer", STR8_FMT(name));

            diagnostic_add_token_span(
                &driver.global_diagnostic_engine,
                r->file,
                DIAG_ERROR,
                type_expr_node->tokens,
                msg.ptr,
                "enums must be an integer"
            );

            return false;
        }
    }

    enum_type->as.enum_type.underlying_type_id = underlying_type;

    node->resolved_type_id   = enum_type_id;
    node->resolved_symbol_id = id;

    r->file     = file;
    r->ast      = &file->ast;
    r->scope_id = file->scope_id;

    bool result = true;

    // Enter new scope
    ScopeId enum_scope_id = resolver_enter_scope(r);

    symbol->as.struct_symbol.scope_id = enum_scope_id;

    for (u32 i = 0; i < variant_count; i += 1) {
        AstNodeId variant_id  = node->as.enum_decl.variants.ids[i];
        AstNode *variant_node = &r->file->ast.nodes[variant_id];

        assert(variant_node->kind == AST_VARIANT_DECL);

        StringId variant_name_id           = global_string_from_local_id(variant_node->as.variant_decl.name);
        variant_node->as.variant_decl.name = variant_name_id;

        SymbolId variant_symbol_id = global_scope_lookup(r->symbol_table, enum_scope_id, variant_name_id);

        if (variant_symbol_id != GLOBAL_SYMBOL_ID_NONE) {
            resolver_error_symbol_redefined(r, variant_node, variant_symbol_id, variant_name_id);
            result = false;
            continue;
        }

        AstNodeId variant_value_id = variant_node->as.variant_decl.value_expr;

        i64 value = i;

        if (variant_value_id != AST_NODE_ID_NONE) {
            AstNode *variant_value_node = &r->file->ast.nodes[variant_value_id];

            TypeId type_id = resolve_expression(r, variant_value_node, underlying_type);

            if (type_id == TYPE_ID_NONE) {
                result = false;
                continue;
            }

            if (!types_are_assignable(r->type_table, r->builtin_types, underlying_type, type_id)) {
                resolver_mismatched_types(r, variant_value_node, underlying_type, type_id);
                result = false;
                continue;
            }

            CompileTimeValue comptime_value = interpreter_eval_node(&r->ws->interpreter, r->file, variant_value_id);

            if (comptime_value.kind == COMPILE_TIME_ERROR) {
                resolver_initializer_is_not_constant(r, variant_value_node, variant_name_id);
                result = false;
                continue;
            }

            value = comptime_value.as.integer;

            if (!type_int_can_fit_value(r->builtin_types, underlying_type, value)) {
                resolver_integer_cannot_fit_value(r, variant_value_node, underlying_type, value);
                result = false;
                continue;
            }
        }

        variant_symbol_id = global_scope_intern(r->symbol_table, enum_scope_id, variant_name_id);

        Symbol *variant_symbol = resolver_get_symbol(r, variant_symbol_id);

        variant_symbol->kind        = SYMBOL_VARIANT;
        variant_symbol->state       = RESOLVE_RESOLVED;
        variant_symbol->ast_node_id = variant_name_id;
        variant_symbol->file_id     = r->file->id;
        variant_symbol->flags       = variant_node->flags;

        variant_symbol->as.variant_symbol.value   = value;
        variant_symbol->as.variant_symbol.type_id = underlying_type;
    }

    resolver_exit_scope(r);

    /*
     *
     * restore the state
     *
     */
    r->file     = r_file_restore;
    r->ast      = &r_file_restore->ast;
    r->scope_id = r_scope_restore;

    return result;
}

static bool resolve_struct(Resolver *r, SymbolId id) {
    Symbol *symbol = resolver_get_symbol(r, id);
    assert(symbol->kind == SYMBOL_STRUCT);

    TypeId struct_type_id = type_table_intern_nominal(r->type_table, TYPE_STRUCT, id);
    assert(struct_type_id != TYPE_ID_NONE);

    if (symbol->name_id == type_info_string_id && r->file->library == LIBRARY_LILY) {
        r->builtin_types->type_type_info = struct_type_id;
    }

    Type *struct_type = &r->type_table->entries[struct_type_id];

    symbol->as.struct_symbol.resolved_type_id = struct_type_id;

    u32 field_count = symbol->as.struct_symbol.field_count;

    if (field_count != 0) {
        u64 fields_size = sizeof(SymbolId) * field_count;

        symbol->as.struct_symbol.fields = arena_alloc(&r->symbol_table->symbol_data_arena, fields_size);
        memset(symbol->as.struct_symbol.fields, U8_MAX, fields_size);

        struct_type->as.struct_type.fields      = arena_alloc(&r->type_table->gpa, fields_size);
        struct_type->as.struct_type.field_count = field_count;
        memset(struct_type->as.struct_type.fields, U8_MAX, fields_size);
    }

    bool result = true;

    /*
     *
     * backup the state
     *
     */
    File *r_file_restore    = r->file;
    ScopeId r_scope_restore = r->scope_id;

    /*
     *
     * set the new state
     *
     */
    File *file = r->ws->file_interner.entries[symbol->file_id];

    AstNode *node = &file->ast.nodes[symbol->ast_node_id];

    node->resolved_type_id   = struct_type_id;
    node->resolved_symbol_id = id;

    r->file     = file;
    r->ast      = &file->ast;
    r->scope_id = file->scope_id;

    // Enter new scope
    symbol->as.struct_symbol.scope_id = resolver_enter_scope(r);

    u32 field_biggest_alignment = 1;

    for (u32 i = 0; i < field_count; i += 1) {
        AstNodeId field_id  = node->as.struct_decl.fields.ids[i];
        AstNode *field_node = &file->ast.nodes[field_id];

        StringId field_name_id = global_string_from_local_id(field_node->as.field_decl.name);

        field_node->as.field_decl.name = field_name_id;

        SymbolId field_symbol_id = global_symbol_table_lookup(r->symbol_table, r->scope_id, field_name_id);

        if (field_symbol_id != GLOBAL_SYMBOL_ID_NONE) {
            resolver_error_symbol_redefined(r, field_node, field_symbol_id, field_name_id);
            result = false;
            break;
        }

        TypeId field_type_id = resolve_type_expression(r, field_node->as.field_decl.type_expr);

        if (field_type_id == TYPE_ID_NONE) {
            result = false;
            break;
        }

        const Type *field_type = &r->type_table->entries[field_type_id];

        if (
            field_type->kind == TYPE_UNION  || 
            field_type->kind == TYPE_STRUCT || 
            field_type->kind == TYPE_SLICE  || 
            field_type->kind == TYPE_ARRAY
        ) {
            bool struct_is_a_legal_field = resolve_symbol(r->ws, field_type->symbol_id);

            field_type = &r->type_table->entries[field_type_id];

            symbol = resolver_get_symbol(r, id);

            if (!struct_is_a_legal_field) {
                result = false;
                break;
            }
        }

        field_symbol_id = global_scope_intern(r->symbol_table, r->scope_id, field_name_id);

        Symbol *field_symbol = resolver_get_symbol(r, field_symbol_id);

        field_symbol->kind        = SYMBOL_FIELD;
        field_symbol->state       = RESOLVE_RESOLVED;
        field_symbol->file_id     = r->file->id;
        field_symbol->ast_node_id = field_id;
        field_symbol->flags       = field_node->flags;

        field_symbol->as.field_symbol.type_id = field_type_id;
        field_symbol->as.field_symbol.index   = i;

        /*
         *
         * Type and tag the AST
         *
         */
        field_node->resolved_type_id   = field_type_id;
        field_node->resolved_symbol_id = field_symbol_id;

        symbol = resolver_get_symbol(r, id);

        symbol->as.struct_symbol.fields[i] = field_symbol_id;

        struct_type = &r->type_table->entries[struct_type_id];

        struct_type->as.struct_type.fields[i] = field_type_id;

        struct_type->size += field_type->size;

        field_biggest_alignment = MAX(field_type->alignment, field_biggest_alignment);
    }

    if (node->as.struct_decl.alignment_directive != AST_NODE_ID_NONE) {
        AstNodeId directive_id  = node->as.struct_decl.alignment_directive;
        AstNode *directive_node = &r->file->ast.nodes[directive_id];

        AstNodeId expr_id  = directive_node->as.align_directive.expr;
        AstNode *expr_node = &r->file->ast.nodes[expr_id];

        CompileTimeValue alignment = interpreter_eval_node(&r->ws->interpreter, r->file, expr_id);

        if (alignment.kind == COMPILE_TIME_ERROR) {
            result = false;

            diagnostic_add_token_span(
                &driver.global_diagnostic_engine,
                r->file,
                DIAG_ERROR,
                expr_node->tokens,
                "#align value is not a compile time constant",
                "this value must be known at compile time"
            );
        } else {
            if (alignment.kind != COMPILE_TIME_INTEGER) {
                result = false;

                diagnostic_add_token_span(
                    &driver.global_diagnostic_engine,
                    r->file,
                    DIAG_ERROR,
                    expr_node->tokens,
                    "#align value is not an integer",
                    "this value must be know an integer"
                );
            } else {
                struct_type->alignment = alignment.as.integer;
            }
        }
    } else {
        struct_type->alignment = field_biggest_alignment;

        if (struct_type->size % struct_type->alignment != 0) {
            u32 size = 0;

            while (size < struct_type->size) {
                size += field_biggest_alignment;
            }

            struct_type->size = size;
        }
    }

    resolver_exit_scope(r);

    /*
     *
     * restore the state
     *
     */
    r->file     = r_file_restore;
    r->ast      = &r_file_restore->ast;
    r->scope_id = r_scope_restore;

    return result;
}

static bool resolve_union(Resolver *r, SymbolId id) {
    Symbol *symbol = resolver_get_symbol(r, id);
    assert(symbol->kind == SYMBOL_UNION);

    TypeId union_type_id = type_table_intern_nominal(r->type_table, TYPE_UNION, id);
    assert(union_type_id != TYPE_ID_NONE);

    Type *union_type = &r->type_table->entries[union_type_id];

    symbol->as.union_symbol.resolved_type_id = union_type_id;

    u32 field_count = symbol->as.union_symbol.field_count;

    if (field_count != 0) {
        u64 fields_size = sizeof(SymbolId) * field_count;

        symbol->as.union_symbol.fields = arena_alloc(&r->symbol_table->symbol_data_arena, fields_size);
        memset(symbol->as.union_symbol.fields, U8_MAX, fields_size);

        union_type->as.union_type.fields      = arena_alloc(&r->type_table->gpa, fields_size);
        union_type->as.union_type.field_count = field_count;
        memset(union_type->as.union_type.fields, U8_MAX, fields_size);
    }

    bool result = true;

    /*
     *
     * backup the state
     *
     */
    File *r_file_restore    = r->file;
    ScopeId r_scope_restore = r->scope_id;

    /*
     *
     * set the new state
     *
     */
    File *file = r->ws->file_interner.entries[symbol->file_id];

    AstNode *node = &file->ast.nodes[symbol->ast_node_id];

    node->resolved_type_id   = union_type_id;
    node->resolved_symbol_id = id;

    r->file     = file;
    r->ast      = &file->ast;
    r->scope_id = file->scope_id;

    // Enter new scope
    symbol->as.union_symbol.scope_id = resolver_enter_scope(r);

    u32 field_biggest_size = 0;

    for (u32 i = 0; i < field_count; i += 1) {
        AstNodeId field_id  = node->as.union_decl.fields.ids[i];
        AstNode *field_node = &file->ast.nodes[field_id];

        StringId field_name_id = global_string_from_local_id(field_node->as.field_decl.name);

        field_node->as.field_decl.name = field_name_id;

        SymbolId field_symbol_id = global_symbol_table_lookup(r->symbol_table, r->scope_id, field_name_id);

        symbol = resolver_get_symbol(r, id);

        if (field_symbol_id != GLOBAL_SYMBOL_ID_NONE) {
            resolver_error_symbol_redefined(r, field_node, field_symbol_id, field_name_id);
            result = false;
            break;
        }

        TypeId field_type_id = resolve_type_expression(r, field_node->as.field_decl.type_expr);

        if (field_type_id == TYPE_ID_NONE) {
            result = false;
            break;
        }

        const Type *field_type = &r->type_table->entries[field_type_id];

        if (
            field_type->kind == TYPE_UNION  || 
            field_type->kind == TYPE_STRUCT || 
            field_type->kind == TYPE_SLICE  || 
            field_type->kind == TYPE_ARRAY
        ) {
            bool union_is_a_legal_field = resolve_symbol(r->ws, field_type->symbol_id);

            field_type = &r->type_table->entries[field_type_id];

            symbol = resolver_get_symbol(r, id);

            if (!union_is_a_legal_field) {
                result = false;
                break;
            }
        }

        field_symbol_id = global_scope_intern(r->symbol_table, r->scope_id, field_name_id);

        Symbol *field_symbol = resolver_get_symbol(r, field_symbol_id);

        field_symbol->kind        = SYMBOL_FIELD;
        field_symbol->state       = RESOLVE_RESOLVED;
        field_symbol->file_id     = r->file->id;
        field_symbol->ast_node_id = field_id;
        field_symbol->flags       = field_node->flags;

        field_symbol->as.field_symbol.type_id = field_type_id;
        field_symbol->as.field_symbol.index   = 0;

        /*
         *
         * Type and tag the AST
         *
         */
        field_node->resolved_type_id   = field_type_id;
        field_node->resolved_symbol_id = field_symbol_id;

        symbol = resolver_get_symbol(r, id);

        symbol->as.union_symbol.fields[i] = field_symbol_id;

        union_type = &r->type_table->entries[union_type_id];

        union_type->as.union_type.fields[i] = field_type_id;

        if (field_type->size > field_biggest_size) {
            field_biggest_size = field_type->size;

            union_type->size      = field_biggest_size;
            union_type->alignment = field_type->alignment;
        }
    }

    if (node->as.union_decl.alignment_directive != AST_NODE_ID_NONE) {
        AstNodeId directive_id  = node->as.union_decl.alignment_directive;
        AstNode *directive_node = &r->file->ast.nodes[directive_id];

        AstNodeId expr_id  = directive_node->as.align_directive.expr;
        AstNode *expr_node = &r->file->ast.nodes[expr_id];

        CompileTimeValue alignment = interpreter_eval_node(&r->ws->interpreter, r->file, expr_id);

        if (alignment.kind == COMPILE_TIME_ERROR) {
            result = false;

            diagnostic_add_token_span(
                &driver.global_diagnostic_engine,
                r->file,
                DIAG_ERROR,
                expr_node->tokens,
                "#align value is not a compile time constant",
                "this value must be known at compile time"
            );
        } else {
            if (alignment.kind != COMPILE_TIME_INTEGER) {
                result = false;

                diagnostic_add_token_span(
                    &driver.global_diagnostic_engine,
                    r->file,
                    DIAG_ERROR,
                    expr_node->tokens,
                    "#align value is not an integer",
                    "this value must be know an integer"
                );
            } else {
                union_type->alignment = alignment.as.integer;
            }
        }
    } else {
        if (union_type->size % union_type->alignment != 0) {
            u32 size = 0;

            while (size < union_type->size) {
                size += union_type->alignment;
            }

            union_type->size = size;
        }
    }

    resolver_exit_scope(r);

    /*
     *
     * restore the state
     *
     */
    r->file     = r_file_restore;
    r->ast      = &r_file_restore->ast;
    r->scope_id = r_scope_restore;

    return result;
}

bool resolve_function_signature(Resolver *r, SymbolId id) {
    Symbol *symbol = resolver_get_symbol(r, id);

    if (symbol->as.function_symbol.signature_state == RESOLVE_RESOLVED) {
        return true;
    }

    if (symbol->as.function_symbol.signature_state == RESOLVE_ERROR) {
        return false;
    }

    if (symbol->as.function_symbol.signature_state == RESOLVE_RESOLVING) {
        UNREACHABLE("How the fweak. Please report this one");
    }

    symbol->as.function_symbol.signature_state = RESOLVE_RESOLVING;

    u32 parameter_count = symbol->as.function_symbol.parameter_count;

    if (parameter_count > 0) {
        symbol->as.function_symbol.parameters = arena_alloc(
            &r->symbol_table->symbol_data_arena,
            sizeof(SymbolId) * parameter_count
        );

        memset(symbol->as.function_symbol.parameters, U8_MAX, sizeof(SymbolId) * parameter_count);
    }

    bool result = true;

    /*
     *
     * backup the state
     *
     */
    File *r_file_restore    = r->file;
    ScopeId r_scope_restore = r->scope_id;

    /*
     *
     * set the new state
     *
     */
    File *file          = r->ws->file_interner.entries[symbol->file_id];
    const AstNode *node = &file->ast.nodes[symbol->ast_node_id];

    r->file     = file;
    r->ast      = &file->ast;
    r->scope_id = file->scope_id;

    symbol->as.function_symbol.scope_id = resolver_enter_scope(r);

    for (u32 i = 0; i < parameter_count; i += 1) {
        AstNodeId parameter_id  = node->as.func_decl.parameters.ids[i];
        AstNode *parameter_node = &r->file->ast.nodes[parameter_id];

        assert(parameter_node->kind == AST_PARAMETER_DECL);

        StringId parameter_name_id = global_string_from_local_id(parameter_node->as.param_decl.name);

        parameter_node->as.param_decl.name = parameter_name_id;

        SymbolId parameter_symbol_id = global_symbol_table_lookup(r->symbol_table, r->scope_id, parameter_name_id);

        if (parameter_symbol_id != GLOBAL_SYMBOL_ID_NONE) {
            resolver_error_symbol_redefined(r, parameter_node, parameter_symbol_id, parameter_name_id);

            result = false;
            continue;
        }

        TypeId parameter_type_id = resolve_type_expression(r, parameter_node->as.param_decl.type_expr);

        if (parameter_type_id == TYPE_ID_NONE) {
            result = false;
            continue;
        }

        parameter_symbol_id = global_scope_intern(r->symbol_table, r->scope_id, parameter_name_id);

        Symbol *parameter_symbol = resolver_get_symbol(r, parameter_symbol_id);

        symbol = resolver_get_symbol(r, id);

        parameter_symbol->kind        = SYMBOL_PARAMETER;
        parameter_symbol->state       = RESOLVE_RESOLVED;
        parameter_symbol->file_id     = r->file->id;
        parameter_symbol->ast_node_id = parameter_id;
        parameter_symbol->flags       = parameter_node->flags;

        parameter_symbol->as.parameter_symbol.type_id     = parameter_type_id;
        parameter_symbol->as.parameter_symbol.local_index = symbol->as.function_symbol.local_count++;

        /*
         *
         * Type and tag the AST
         *
         */
        parameter_node->resolved_type_id   = parameter_type_id;
        parameter_node->resolved_symbol_id = parameter_symbol_id;

        symbol->as.function_symbol.parameters[i] = parameter_symbol_id;
    }

    // Just in case refetch
    symbol = resolver_get_symbol(r, id);

    TypeId return_type_id = resolve_type_expression(r, node->as.func_decl.return_type_expr);

    if (return_type_id == TYPE_ID_NONE) {
        result = false;
    }

    symbol->as.function_symbol.return_type_id = return_type_id;

    resolver_exit_scope(r);

    /*
     *
     * restore the state
     *
     */
    r->file     = r_file_restore;
    r->ast      = &r_file_restore->ast;
    r->scope_id = r_scope_restore;

    if (result == true) {
        symbol->as.function_symbol.signature_state = RESOLVE_RESOLVED;
    } else {
        symbol->as.function_symbol.signature_state = RESOLVE_ERROR;
    }

    return result;
}

static bool resolve_function(Resolver *r, SymbolId id) {
    if (!resolve_function_signature(r, id)) {
        return false;
    }

    const Symbol *symbol = &r->symbol_table->symbols[id];
    const AstNode *node  = &r->file->ast.nodes[symbol->ast_node_id];

    TypeId return_type_id = symbol->as.function_symbol.return_type_id;

    /*
     *
     * Early return as `instrinic` and `foreign` functions do not have bodies
     *
     */
    if (symbol->flags & AST_FLAG_INTRINSIC || symbol->flags & AST_FLAG_FOREIGN) {

        /*
         *
         * RULE: main function cannot have any modifiers
         *
         */
        if (symbol->name_id == main_string_id) {
            diagnostic_add_token_span(
                &driver.global_diagnostic_engine,
                r->file,
                DIAG_ERROR,
                node->tokens,
                "'main' cannot have function modifiers",
                "remove all function modifiers"
            );

            return false;
        }

        return true;
    }

    /*
     *
     * RULES:
     *   1. 'main' may not have parameters
     *   2. 'main' may not return a value
     *   3. 'main' may only be present ONCE in a workspace
     *
     */
    if (symbol->name_id == main_string_id) {

        /*
         *
         * Rule 1
         *
         */
        if (symbol->as.function_symbol.parameter_count != 0) {
            AstNodeId param_start_id = node->as.func_decl.parameters.ids[0];
            AstNodeId param_end_id   = node->as.func_decl.parameters.ids[node->as.func_decl.parameters.count - 1];

            AstNode *param_start_node = &r->file->ast.nodes[param_start_id];
            AstNode *param_end_node   = &r->file->ast.nodes[param_end_id];

            SpanU32 span = {
                .start = param_start_node->tokens.start,
                .end   = param_end_node->tokens.end,
            };

            diagnostic_add_token_span(
                &driver.global_diagnostic_engine,
                r->file,
                DIAG_ERROR,
                span,
                "'main' must have no parameters",
                "remove all parameters from 'main'"
            );

            return false;
        }

        /*
         *
         * Rule 2
         *
         */
        if (symbol->as.function_symbol.return_type_id != r->builtin_types->type_void) {
            const AstNode *node = &r->file->ast.nodes[symbol->ast_node_id];

            AstNode return_expr = r->file->ast.nodes[node->as.func_decl.return_type_expr];

            diagnostic_add_token_span(
                &driver.global_diagnostic_engine,
                r->file,
                DIAG_ERROR,
                return_expr.tokens,
                "'main' must return 'void'",
                "remove this return type or make it '-> void'"
            );

            return false;
        }

        /*
         *
         * Rule 3
         *
         */
        if (r->ws->entry_point_id != GLOBAL_SYMBOL_ID_NONE) {
            Symbol *original_declaration = &r->symbol_table->symbols[r->ws->entry_point_id];
            File *original_file          = r->ws->file_interner.entries[original_declaration->file_id];
            AstNode *original_node       = &original_file->ast.nodes[original_declaration->ast_node_id];

            diagnostic_add_token_span(
                &driver.global_diagnostic_engine,
                original_file,
                DIAG_NOTE,
                original_node->tokens,
                "multiple entrypoint 'main' functions found",
                "'main' is defined here"
            );

            diagnostic_add_token_span(
                &driver.global_diagnostic_engine,
                r->file,
                DIAG_ERROR,
                node->tokens,
                "multiple entrypoint 'main' functions found",
                "remove this file/function from the workspace or rename the function"
            );

            return false;
        }

        /*
         *
         * Set the workspace's entrypoint to this function
         *
         */
        r->ws->entry_point_id = id;
    }

    /*
     * 
     * Store the original scope
     *
     */
    ScopeId r_scope_id_restore = r->scope_id;

    r->scope_id = symbol->as.function_symbol.scope_id;

    bool result = resolve_block(r, node->as.func_decl.body, return_type_id) == TYPE_ID_NONE ? false : true;

    /*
     *
     * Restore the original scope state
     *
     */
    r->scope_id = r_scope_id_restore;

    if (result && node->as.func_decl.return_type_expr != AST_NODE_ID_NONE && !check_if_function_returns(r, node)) {
        diagnostic_add_token_span(
            &driver.global_diagnostic_engine,
            r->file,
            DIAG_ERROR,
            node->tokens,
            "function does not return in all control paths",
            null
        );

        result = false;
    }

    return result;
}

static bool resolve_global_variable(Resolver *r, SymbolId id) {
    Symbol *symbol = &r->symbol_table->symbols[id];

    File *file    = r->ws->file_interner.entries[symbol->file_id];
    AstNode *node = &file->ast.nodes[symbol->ast_node_id];

    if (symbol->name_id == type_table_string_id && file->library == LIBRARY_LILY) {
        r->ws->type_table_id = id;

        symbol->flags |= (AST_FLAG_CONSTANT | AST_FLAG_INTRINSIC);
    }

    node->resolved_symbol_id = id;

    /*
     *
     * Backup the state!
     *
     */
    ScopeId r_scope_id = r->scope_id;
    File *r_file       = r->file;

    /*
     *
     * Set the new state
     *
     */
    r->scope_id = file->scope_id;
    r->file     = file;
    r->ast      = &file->ast;

    bool result = true;

    /*
     *
     * Resolve the variable here, as the name has been made global already
     *
     *
     */
    assert(node->kind == AST_VARIABLE_DECL);

    if (node->as.variable_decl.type_expr != AST_NODE_ID_NONE) {
        TypeId type_id = resolve_type_expression(r, node->as.variable_decl.type_expr);

        if (type_id == TYPE_ID_NONE) {
            result = false;
        }

        node->resolved_type_id = type_id;

        if (result && node->as.variable_decl.init_expr != AST_NODE_ID_NONE) {
            AstNodeId init_expr_id  = node->as.variable_decl.init_expr;
            AstNode *init_expr_node = &r->ast->nodes[init_expr_id];

            TypeId init_expr_type_id = resolve_expression(r, init_expr_node, type_id);

            if (init_expr_type_id == TYPE_ID_NONE) {
                result = false;
            }

            if (!types_are_assignable(r->type_table, r->builtin_types, type_id, init_expr_type_id)) {
                result = false;

                resolver_mismatched_types(r, init_expr_node, type_id, init_expr_type_id);
            }
        }
    } else {
        AstNodeId init_expr_id  = node->as.variable_decl.init_expr;
        AstNode *init_expr_node = &r->ast->nodes[init_expr_id];

        TypeId init_expr_type_id = resolve_expression(r, init_expr_node, TYPE_ID_NONE);

        if (init_expr_type_id == TYPE_ID_NONE) {
            result = false;
        }

        node->resolved_type_id = init_expr_type_id;
    }

    if (node->resolved_type_id == r->builtin_types->type_void) {
        str8 msg = DIAGNOSTIC_ALLOC_MSG((&driver.global_diagnostic_engine));

        str8 name_str = r->ws->global_string_interner.entries[node->as.variable_decl.name].str;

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

        result = false;
    }

    if (symbol->flags & AST_FLAG_CONSTANT && !(symbol->flags & AST_FLAG_FOREIGN || symbol->flags & AST_FLAG_INTRINSIC)) {
        assert(node->as.variable_decl.init_expr != AST_NODE_ID_NONE);

        AstNodeId init_expr_id = node->as.variable_decl.init_expr;

        CompileTimeValue value = interpreter_eval_node(&r->ws->interpreter, r->file, init_expr_id);

        r->ws->interpreter.map[id] = value;

        if (value.kind == COMPILE_TIME_ERROR) {
            resolver_initializer_is_not_constant(r, node, symbol->name_id);

            symbol->state = RESOLVE_ERROR;

            result = false;
        }

        if (result) {
            AstNodeId value_id = modify_ast_node_from_compile_time_value(&r->ws->interpreter, value, init_expr_id);

            if (value_id == AST_NODE_ID_NONE) {
                result = false;
            } else {
                node->as.variable_decl.init_expr = value_id;
            }
        }
    }

    symbol->as.variable_symbol.type_id = node->resolved_type_id;

    if (node->as.variable_decl.alignment_directive != AST_NODE_ID_NONE) {
        AstNodeId directive_id  = node->as.variable_decl.alignment_directive;
        AstNode *directive_node = &r->file->ast.nodes[directive_id];

        AstNodeId expr_id  = directive_node->as.align_directive.expr;
        AstNode *expr_node = &r->file->ast.nodes[expr_id];

        CompileTimeValue alignment = interpreter_eval_node(&r->ws->interpreter, r->file, expr_id);

        if (alignment.kind == COMPILE_TIME_ERROR) {
            result = false;

            diagnostic_add_token_span(
                &driver.global_diagnostic_engine,
                r->file,
                DIAG_ERROR,
                expr_node->tokens,
                "#align value is not a compile time constant",
                "this value must be known at compile time"
            );
        } else {
            if (alignment.kind != COMPILE_TIME_INTEGER) {
                result = false;

                diagnostic_add_token_span(
                    &driver.global_diagnostic_engine,
                    r->file,
                    DIAG_ERROR,
                    expr_node->tokens,
                    "#align value is not an integer",
                    "this value must be know an integer"
                );
            } else {
                modify_ast_node_from_compile_time_value(&r->ws->interpreter, alignment, directive_id);
            }
        }
    }

    /*
     *
     * Restore the state
     *
     */
    r->scope_id = r_scope_id;
    r->file     = r_file;
    r->ast      = &r_file->ast;

    return result;
}

TypeId resolve_block(Resolver *r, AstNodeId id, TypeId expected_type) {
    const AstNode *node = &r->file->ast.nodes[id];

    assert(node->kind == AST_BLOCK);

    TypeId block_type_id = expected_type;

    bool result = true;

    for (u32 i = 0; i < node->as.block.statements.count; i += 1) {
        AstNodeId stmt_id = node->as.block.statements.ids[i];
        AstNode *stmt     = &r->file->ast.nodes[stmt_id];

        switch (stmt->kind) {
        case AST_VARIABLE_DECL: {
            if (!resolve_variable_declaration(r, stmt)) {
                result = false;
            }

            break;
        }

        case AST_RETURN_STMT: {
            if (resolve_return_statement(r, stmt, expected_type) == TYPE_ID_NONE) {
                result = false;
            } else {
                if (block_type_id == TYPE_ID_NONE) {
                    block_type_id = stmt->resolved_type_id;
                }
            }

            if (i != node->as.block.statements.count - 1) {
                const u32 remaining_statements = node->as.block.statements.count - i - 1;

                DiagnosticEngine *engine = &driver.global_diagnostic_engine;

                str8 msg = DIAGNOSTIC_ALLOC_MSG(engine);

                const char *fmt = remaining_statements == 1
                                      ? "%u statement is never executed after this 'return'"
                                      : "%u statements are never executed after this 'return'";

                snprintf(msg.ptr, msg.len, fmt, remaining_statements);

                diagnostic_add_token_span(
                    engine,
                    r->file,
                    DIAG_WARNING,
                    stmt->tokens,
                    msg.ptr,
                    null
                );
            }

            break;
        }

        case AST_DEFER_STMT: {
            if (!resolve_defer_statement(r, stmt)) {
                result = false;
            }

            break;
        }

        case AST_IF_STMT: {
            if (resolve_if_statement(r, stmt, expected_type) == TYPE_ID_NONE) {
                result = false;
            }

            break;
        }

        case AST_WHILE_LOOP: {
            if (resolve_while_loop(r, stmt, expected_type) == TYPE_ID_NONE) {
                result = false;
            }

            break;
        }

        case AST_EXECUTE_DIRECTIVE: {
            if (resolve_expression(r, stmt, expected_type) == TYPE_ID_NONE) {
                result = false;
            }

            break;
        }

        case AST_FOR_LOOP: {
            if (resolve_for_loop(r, stmt, expected_type) == TYPE_ID_NONE) {
                result = false;
            }

            break;
        }

        case AST_BLOCK: {
            if (resolve_block(r, stmt_id, expected_type) == TYPE_ID_NONE) {
                result = false;
            }

            break;
        }

        /*
         *
         * Skip these, have nothing to resolve, just avoids the `UNREACHABLE` below
         * will add labels some time in the future, not that high of priority
         *
         */
        case AST_CONTINUE_STMT:
        case AST_BREAK_STMT: {
            break;
        }

        case AST_FUNCTION_CALL: {
            if (resolve_expression(r, stmt, TYPE_ID_NONE) == TYPE_ID_NONE) {
                result = false;
                continue;
            }

            Symbol *symbol = &r->symbol_table->symbols[stmt->resolved_symbol_id];

            if (symbol->flags & AST_FLAG_MUST_USE) {
                str8 name = r->ws->global_string_interner.entries[symbol->name_id].str;

                str8 msg  = DIAGNOSTIC_ALLOC_MSG((&driver.global_diagnostic_engine));
                str8 help = DIAGNOSTIC_ALLOC_MSG((&driver.global_diagnostic_engine));

                snprintf(msg.ptr, msg.len, "return value for '%.*s' cannot be ignored", STR8_FMT(name));
                snprintf(help.ptr, help.len, "'%.*s' is declared with #must_use", STR8_FMT(name));

                diagnostic_add_token_span(
                    &driver.global_diagnostic_engine,
                    r->file,
                    DIAG_ERROR,
                    stmt->tokens,
                    msg.ptr,
                    help.ptr
                );

                result = false;
            }

            break;
        }

        case AST_BINARY_OP: {
            if (resolve_expression(r, stmt, TYPE_ID_NONE) == TYPE_ID_NONE) {
                result = false;
            }

            break;
        }

        /*
         *
         * Unused expressions, these just do nothing if they appear in this array and therefore are a POISON
         * and should be EVICTED AND ERRADICTAED from the source code
         *
         */
        case AST_MEMBER_ACCESS:
        case AST_INDEX:
        case AST_UNARY_OP:
        case AST_IDENTIFIER:
        case AST_LITERAL:
        case AST_STRUCT_LITERAL: {
            /*
             *
             * First resolve the expression, if it has no errors then emit the unused expression 
             * error, to not flood the stdout with a bunch of noise. I am trying to keep errors 
             * minimal and clear
             *
             */
            if (resolve_expression(r, stmt, TYPE_ID_NONE) != TYPE_ID_NONE) {
                diagnostic_add_token_span(
                    &driver.global_diagnostic_engine,
                    r->file,
                    DIAG_ERROR,
                    stmt->tokens,
                    "expression is unused",
                    "remove this expression or assign it to a variable"
                );
            }

            result = false;
            break;
        }

        default:
            UNREACHABLE("Impossible statement %s", AST_KIND_STRINGS[stmt->kind]);
        }
    }

    if (!result) {
        return TYPE_ID_NONE;
    } else {
        return block_type_id != AST_NODE_ID_NONE ? block_type_id : r->builtin_types->type_void;
    }
}

/*
 *
 * Helpers
 *
 */

inline Symbol *resolver_get_symbol(Resolver *r, SymbolId id) {
    return &r->ws->global_symbol_table.symbols[id];
}

ScopeId resolver_enter_scope(Resolver *r) {
    return r->scope_id = global_scope_enter(r->symbol_table, r->scope_id);
}

ScopeId resolver_exit_scope(Resolver *r) {
    return r->scope_id = global_scope_exit(r->symbol_table, r->scope_id);
}

static bool node_returns(Resolver *r, const AstNodeId id) {
    if (id == AST_NODE_ID_NONE) {
        return false;
    }

    const AstNode *node = &r->ast->nodes[id];

    switch (node->kind) {
    case AST_RETURN_STMT: {
        return true;
    }

    case AST_BLOCK: {
        const AstNodeIdList *list = &node->as.block.statements;

        for (u32 i = 0; i < list->count; i += 1) {
            if (node_returns(r, list->ids[i])) {
                return true;
            }
        }

        return false;
    }

    case AST_IF_STMT: {
        const AstIfStatement *if_stmt = &node->as.if_stmt;

        if (if_stmt->else_block == AST_NODE_ID_NONE) {
            return false;
        }

        for (u32 i = 0; i < if_stmt->branches.count; i += 1) {
            if (!node_returns(r, if_stmt->branches.ids[i])) {
                return false;
            }
        }

        return node_returns(r, if_stmt->else_block);
    }

    case AST_BRANCH: {
        return node_returns(r, node->as.branch.body);
    }

    default: {
        return false;
    }
    }
}

static bool check_if_function_returns(Resolver *r, const AstNode *node) {
    if (node->as.func_decl.body == AST_NODE_ID_NONE) {
        return true;
    }

    return node_returns(r, node->as.func_decl.body);
}
