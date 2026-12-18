#include "ids.h"
#include "resolver_stack/types.h"
#include "string_interner/global/interner.h"
#include "symbols/symbol/kinds.h"
#include "symbols/table/global/table.h"
#include "symbols/table/global/types.h"
#include "types/builtins/types.h"
#include "types/table/table.h"
#include "types/table/types.h"
#include "workspace/types.h"

#include <assert.h>

// ================ Helper ================
static void add_builtin_member(Workspace *ws, ScopeId scope, char *name, BuiltinKind kind, TypeId type_id);

/*
 *  ========================================
 *
 *          Register builtin types
 *
 *  ========================================
 */

void type_table_register_builtin_types(Workspace *ws) {
    GlobalStringInterner *interner     = &ws->global_string_interner;
    GlobalSymbolTable    *symbol_table = &ws->global_symbol_table;
    BuiltinTypeIds       *builtin_ids  = &ws->builtin_types;
    TypeTable            *table        = &ws->type_table;

    for (u32 i = 0; i < builtin_type_count; i += 1) {
        BuiltinType type = builtin_types[i];

        StringId name_id = global_string_lookup_str8(interner, type.name);

        SymbolId symbol_id = global_scope_lookup(symbol_table, COMPILER_SCOPE_ID, name_id);

        assert(symbol_id != GLOBAL_SYMBOL_ID_NONE);

        TypeId id = type_table_intern_nominal(table, TYPE_BASE, symbol_id);

        table->entries[id].flags     = type.flags;
        table->entries[id].size      = type.size;
        table->entries[id].alignment = type.alignment;

        Symbol *symbol = &symbol_table->symbols[symbol_id];

        symbol->state = RESOLVE_RESOLVED;
        symbol->as.type_symbol.type_id = id;

        TypeId *pointer_hack = (TypeId *)builtin_ids;

        pointer_hack[i] = id;
    }

    /*
     *
     * 'string' type
     *
     * They are simple a u8 slice `{ pointer + length }` under the hood
     *
     */
    {
        TypeId type_id = type_table_intern_slice(table, builtin_ids->type_u8);

        StringId name_id = global_string_intern_cstr(interner, "string");
        SymbolId symbol_id = global_scope_intern(symbol_table, COMPILER_SCOPE_ID, name_id);
        assert(symbol_id != GLOBAL_SYMBOL_ID_NONE);

        Symbol *symbol = &symbol_table->symbols[symbol_id];

        symbol->kind                   = SYMBOL_TYPE;
        symbol->state                  = RESOLVE_RESOLVED;
        symbol->as.type_symbol.type_id = type_id;

        builtin_ids->type_string = type_id;
    }
}

void builtin_scopes_init(Workspace *ws) {
    ScopeId array_scope = global_symbol_table_create_scope(&ws->global_symbol_table);
    ScopeId slice_scope = global_symbol_table_create_scope(&ws->global_symbol_table);
    ScopeId any_scope   = global_symbol_table_create_scope(&ws->global_symbol_table);

    ws->builtin_scopes.array_members = array_scope;
    ws->builtin_scopes.slice_members = slice_scope;
    ws->builtin_scopes.any_members   = any_scope;

    // ===== Array members =====

    add_builtin_member(ws, array_scope, "length", BUILTIN_ARRAY_LENGTH, ws->builtin_types.type_usize);

    // ===== Slice members =====

    TypeId void_pointer_type_id = type_table_intern_pointer(&ws->type_table, ws->builtin_types.type_void);

    add_builtin_member(ws, slice_scope, "pointer", BUILTIN_SLICE_POINTER, void_pointer_type_id);
    add_builtin_member(ws, slice_scope, "length", BUILTIN_SLICE_LENGTH, ws->builtin_types.type_usize);

    // ===== Any members =====

    add_builtin_member(ws, any_scope, "data", BUILTIN_ANY_DATA, void_pointer_type_id);
    add_builtin_member(ws, any_scope, "type_id", BUILTIN_ANY_TYPE_ID, ws->builtin_types.type_u32);
}

static void add_builtin_member(Workspace *ws, ScopeId scope, char *name, BuiltinKind kind, TypeId type_id) {
    StringId name_id = global_string_intern_cstr(&ws->global_string_interner, name);  
    assert(name_id != GLOBAL_STRING_ID_NONE);

    SymbolId symbol_id = global_scope_intern(&ws->global_symbol_table, scope, name_id);
    assert(symbol_id != GLOBAL_SYMBOL_ID_NONE);

    Symbol *symbol = &ws->global_symbol_table.symbols[symbol_id];

    symbol->kind                       = SYMBOL_BUILTIN;
    symbol->state                      = RESOLVE_RESOLVED;
    symbol->as.builtin_symbol.kind     = kind;
    symbol->as.builtin_symbol.type_id  = type_id;
}
