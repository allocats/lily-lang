#include "parser/directives/directives.h"
#include "ast/kinds.h"
#include "ast/types.h"
#include "diagnostics/diagnostics.h"
#include "diagnostics/types.h"
#include "driver/types.h"
#include "files/files.h"
#include "ids.h"
#include "parser/expressions/expressions.h"
#include "parser/parser.h"
#include "parser/recovery/recovery.h"
#include "parser/recovery/types.h"
#include "parser/statements/statements.h"
#include "string_interner/local/interner.h"
#include "string_interner/local/types.h"
#include "threadpool/threadpool.h"
#include "threadpool/types.h"
#include "tokens/kinds.h"
#include "utils/debug.h"
#include "utils/macros.h"
#include "workspace/types.h"
#include "workspace/workspace.h"

#include <assert.h>
#include <linux/limits.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

extern Driver driver;
extern thread_local ThreadContext thread_context;

static thread_local char relative_scratch[PATH_MAX] = {0};

/*
 *
 * this MUST be updated as new directives are added
 *
 */
static constexpr u32 directive_count          = 12;
static AstKind directive_lut[directive_count] = {0};

/*
 *
 * helper functions
 *
 */

static AstNodeId parse_import_directive(Parser *p, AstNodeId id);
static AstNodeId parse_include_directive(Parser *p, AstNodeId id);
static AstNodeId parse_execute_directive(Parser *p, AstNodeId id);
static AstNodeId parse_align_directive(Parser *p, AstNodeId id);
static AstNodeId parse_compiler_attribute_directive(Parser *p, AstNodeId id);
static AstNodeId parse_compiler_scope_directive(Parser *p, AstNodeId id);

/*
 *
 * this function does assert must be called by `workspace_init()`
 *
 */

void init_directive_lut(LocalStringInterner *string_interner) {
    assert(local_string_get_id(local_string_intern_cstr(string_interner, "compiler_scope")) == 0);
    assert(local_string_get_id(local_string_intern_cstr(string_interner, "workspace_no_output")) < directive_count);

#define intern(string) local_string_get_id(local_string_intern_cstr(string_interner, string))

    directive_lut[intern("compiler_scope")]      = AST_COMPILER_SCOPE_DIRECTIVE;
    directive_lut[intern("import")]              = AST_IMPORT_DIRECTIVE;
    directive_lut[intern("include")]             = AST_INCLUDE_DIRECTIVE;
    directive_lut[intern("execute")]             = AST_EXECUTE_DIRECTIVE;
    directive_lut[intern("packed")]              = AST_PACKED_DIRECTIVE;
    directive_lut[intern("align")]               = AST_ALIGN_DIRECTIVE;
    directive_lut[intern("foreign")]             = AST_FOREIGN_DIRECTIVE;
    directive_lut[intern("intrinsic")]           = AST_INTRINSIC_DIRECTIVE;
    directive_lut[intern("inline")]              = AST_INLINE_DIRECTIVE;
    directive_lut[intern("noinline")]            = AST_NOINLINE_DIRECTIVE;
    directive_lut[intern("must_use")]            = AST_MUST_USE_DIRECTIVE;
    directive_lut[intern("workspace_no_output")] = AST_WORKSPACE_NO_OUTPUT_DIRECTIVE;

#undef intern

    debug_log("Created directive lookup table");
}

/*
 *
 * actual directive parsing, dispatches to other directive parsing helpers 
 *
 */

AstNodeId parse_directive(Parser *p) {
    AstNodeId id = parser_create_node(p);

    parser_advance(p); // advance past '#'

    Token directive_token = parser_advance(p); // advance past `IDENTIFIER`

    if (directive_token.kind != TOK_IDENTIFIER) {
        diagnostic_add_token(
            thread_context.diagnostic_engine,
            p->file,
            DIAG_ERROR,
            &directive_token,
            DIAG_LOC_WHOLE_TOK,
            "expected identifier for directive name",
            "add a valid identifier here"
        );

        return parser_error(p, id, RECOVERY_NONE);
    }

    StringId string_id = local_string_lookup_token(thread_context.string_interner, p->file, directive_token);

    string_id = local_string_get_id(string_id);

    if (string_id >= directive_count) {
        diagnostic_add_token(
            thread_context.diagnostic_engine,
            p->file,
            DIAG_ERROR,
            &directive_token,
            DIAG_LOC_WHOLE_TOK,
            "unknown directive",
            "add a valid directive here"
        );

        return parser_error(p, id, RECOVERY_NONE);
    }

    AstKind directive_kind = directive_lut[string_id];

    AstNode *node = parser_get_node(p, id);

    node->kind = directive_kind;

    switch (directive_kind) {
    case AST_IMPORT_DIRECTIVE:
        return parse_import_directive(p, id);

    case AST_INCLUDE_DIRECTIVE:
        return parse_include_directive(p, id);

    case AST_EXECUTE_DIRECTIVE:
        return parse_execute_directive(p, id);

    case AST_PACKED_DIRECTIVE:
    case AST_FOREIGN_DIRECTIVE:
    case AST_INTRINSIC_DIRECTIVE:
    case AST_INLINE_DIRECTIVE:
    case AST_NOINLINE_DIRECTIVE:
    case AST_MUST_USE_DIRECTIVE:
        return id;

    case AST_ALIGN_DIRECTIVE:
        return parse_align_directive(p, id);

    case AST_COMPILER_SCOPE_DIRECTIVE:
        return parse_compiler_scope_directive(p, id);

    case AST_WORKSPACE_NO_OUTPUT_DIRECTIVE:
        return parse_compiler_attribute_directive(p, id);

    default:
        UNREACHABLE("Found %s", AST_KIND_STRINGS[directive_kind]);
    }
}

static AstNodeId parse_import_directive(Parser *p, AstNodeId id) {
    Token module_tok = parser_advance(p); // advance past expected string literal

    if (module_tok.kind != TOK_STRING_LIT) {
        diagnostic_add_token(
            thread_context.diagnostic_engine,
            p->file,
            DIAG_ERROR,
            &module_tok,
            DIAG_LOC_WHOLE_TOK,
            "expected string literal",
            "imports take in a string literal, i.e #import \"Module\""
        );

        return parser_error(p, id, RECOVERY_NONE);
    }

    if (!parser_check(p, TOK_SEMI)) {
        diagnostic_add_token(
            thread_context.diagnostic_engine,
            p->file,
            DIAG_ERROR,
            &module_tok,
            DIAG_LOC_END_OF_TOK,
            "expected ';'",
            "add a ';' here"
        );

        return parser_error(p, id, RECOVERY_NONE);
    }

    if (module_tok.length == 2) {
        diagnostic_add_token(
            thread_context.diagnostic_engine,
            p->file,
            DIAG_ERROR,
            &module_tok,
            DIAG_LOC_WHOLE_TOK,
            "no module provided for import",
            "add a module here i.e. \"Module\""
        );

        return parser_error(p, id, RECOVERY_NONE);
    }

    module_tok.start += 1;
    module_tok.length -= 2;

    StringId module_string_id = local_string_intern_token(thread_context.string_interner, p->file, module_tok);

    module_tok.start -= 1;
    module_tok.length += 2;

    AstNode *node = parser_get_node(p, id);

    node->as.import_directive.module  = module_string_id;
    node->as.import_directive.file_id = FILE_ID_NONE;

    /*
     *
     * load the module, first try standard library, if that fails then we try relative
     *
     */

    FileId module_file_id = FILE_ID_NONE;

    /*
     *
     *  check to see if the module is a standard library module
     *
     */
    FileId stdlib_id = standard_library_map_get_module(&p->workspace->standard_library_map, module_string_id);

    if (stdlib_id != FILE_ID_NONE) {
        module_file_id = stdlib_id;

        debug_log("Importing stdlib module: %u", module_file_id);
    } else {
        str8 module_name_str = local_string_get_str8_from_id(thread_context.string_interner, module_string_id);

        /*
         *
         * bulid path for a relative module
         *
         */
        i32 bytes_written_relative = snprintf(
            relative_scratch,
            sizeof(relative_scratch),
            "%.*s/module.lily",
            module_name_str.len,
            module_name_str.ptr
        );

        str8 relative_path_to_module = {
            .ptr = relative_scratch,
            .len = bytes_written_relative
        };

        module_file_id = file_intern(&p->workspace->file_interner, relative_path_to_module);
    }

    if (module_file_id == FILE_ID_NONE) {
        diagnostic_add_token(
            thread_context.diagnostic_engine,
            p->file,
            DIAG_ERROR,
            &module_tok,
            DIAG_LOC_WHOLE_TOK,
            "import does not exist",
            "cannot find this import's module.lily"
        );

        return parser_error(p, id, RECOVERY_NONE);
    }

    node->as.import_directive.file_id = module_file_id;
    node->tokens.end                  = p->cursor;

    parser_advance(p); // advance past ';'

    File *file = workspace_get_file(p->workspace, module_file_id);

    threadpool_add_task(&driver.thread_pool, workspace_dispatch_lex_and_parse_file, file);

    return id;
}

static AstNodeId parse_include_directive(Parser *p, AstNodeId id) {
    Token file_tok = parser_advance(p); // advance past expected string literal

    if (file_tok.kind != TOK_STRING_LIT) {
        diagnostic_add_token(
            thread_context.diagnostic_engine,
            p->file,
            DIAG_ERROR,
            &file_tok,
            DIAG_LOC_WHOLE_TOK,
            "expected string literal",
            "includes take in a string literal, i.e #include \"path/to/file.lily\""
        );

        return parser_error(p, id, RECOVERY_NONE);
    }

    if (!parser_check(p, TOK_SEMI)) {
        diagnostic_add_token(
            thread_context.diagnostic_engine,
            p->file,
            DIAG_ERROR,
            &file_tok,
            DIAG_LOC_END_OF_TOK,
            "expected ';'",
            "add a ';' here"
        );

        return parser_error(p, id, RECOVERY_NONE);
    }

    if (file_tok.length == 2) {
        diagnostic_add_token(
            thread_context.diagnostic_engine,
            p->file,
            DIAG_ERROR,
            &file_tok,
            DIAG_LOC_WHOLE_TOK,
            "no file path provided for include",
            "add a file path here i.e. \"file.lily\""
        );

        return parser_error(p, id, RECOVERY_NONE);
    }

    file_tok.start += 1;
    file_tok.length -= 2;

    StringId file_string_id = local_string_intern_token(thread_context.string_interner, p->file, file_tok);

    file_tok.start -= 1;
    file_tok.length += 2;

    AstNode *node = parser_get_node(p, id);

    node->as.include_directive.path    = file_string_id;
    node->as.include_directive.file_id = FILE_ID_NONE;

    str8 file_path_str = local_string_get_str8_from_id(thread_context.string_interner, file_string_id);

    str8 current_path = p->file->path;

    char *last_slash = strrchr(current_path.ptr, '/');

    i32 bytes_written = 0;

    if (!last_slash) {
        bytes_written = snprintf(relative_scratch, sizeof(relative_scratch), "%.*s", STR8_FMT(file_path_str));
    } else {
        bytes_written = snprintf(
            relative_scratch,
            sizeof(relative_scratch),
            "%.*s/%.*s",
            (i32)(last_slash - current_path.ptr),
            current_path.ptr,
            STR8_FMT(file_path_str)
        );
    }

    str8 final_path = {
        .ptr = relative_scratch,
        .len = bytes_written
    };

    /*
     *
     * load the file relative to the current file
     *
     */

    FileId file_id = file_intern(&p->workspace->file_interner, final_path);

    if (file_id == FILE_ID_NONE) {
        diagnostic_add_token(
            thread_context.diagnostic_engine,
            p->file,
            DIAG_ERROR,
            &file_tok,
            DIAG_LOC_WHOLE_TOK,
            "file does not exist",
            "cannot find this file"
        );

        return parser_error(p, id, RECOVERY_NONE);
    }

    node->as.include_directive.file_id = file_id;
    node->tokens.end                   = p->cursor;

    parser_advance(p); // advance past ';'

    File *file = workspace_get_file(p->workspace, file_id);

    threadpool_add_task(&driver.thread_pool, workspace_dispatch_lex_and_parse_file, file);

    return id;
}

static AstNodeId parse_execute_directive(Parser *p, AstNodeId id) {
    AstNodeId expr_id = AST_NODE_ID_NONE;

    if (parser_check(p, TOK_L_BRACE)) {
        expr_id = parse_block(p);
    } else {
        expr_id = parse_expression(p);
    }

    AstNode *node = parser_get_node(p, id);

    node->as.exec_directive.expr = expr_id;

    node->tokens.end = p->cursor;

    if (!parser_check(p, TOK_SEMI)) {
        Token previous = parser_peek_behind_by(p, 1);

        diagnostic_add_token(
            thread_context.diagnostic_engine,
            p->file,
            DIAG_ERROR,
            &previous,
            DIAG_LOC_END_OF_TOK,
            "expetced ';'",
            "add a ';' here"
        );

        return parser_error(p, id, RECOVERY_NONE);
    }

    parser_advance(p); // advance past `;`

    return id;
}

static AstNodeId parse_align_directive(Parser *p, AstNodeId id) {
    AstNodeId alignment_expression_id = parse_expression(p);

    AstNode *node = parser_get_node(p, id);

    node->as.align_directive.expr = alignment_expression_id;

    node->tokens.end = p->cursor - 1;

    return id;
}

static AstNodeId parse_compiler_attribute_directive(Parser *p, AstNodeId id) {
    AstNode *node = parser_get_node(p, id);

    if (!parser_check(p, TOK_SEMI)) {
        Token previous = parser_peek_behind_by(p, 1);

        diagnostic_add_token(
            thread_context.diagnostic_engine,
            p->file,
            DIAG_ERROR,
            &previous,
            DIAG_LOC_END_OF_TOK,
            "expetced ';'",
            "add a ';' here"
        );

        return parser_error(p, id, RECOVERY_NONE);
    }

    parser_advance(p); // advance past `;`

    node->tokens.end = p->cursor;

    return id;
}

static AstNodeId parse_compiler_scope_directive(Parser *p, AstNodeId id) {
    id = parse_compiler_attribute_directive(p, id);

    if (strncmp(p->file->path.ptr, driver.lily_compiler_module_path, p->file->path.len) != 0) {
        AstNode *node = parser_get_node(p, id);

        diagnostic_add_token_span(
            thread_context.diagnostic_engine,
            p->file,
            DIAG_ERROR,
            node->tokens,
            "cannot use '#compiler_scope' outside of lily/module.lily",
            "remove this or implement this in the core compiler module 'lily/*'"
        );

        return parser_error(p, id, RECOVERY_NONE);
    }

    p->file->scope_id = COMPILER_SCOPE_ID;
    p->workspace->compiler_module_file = p->file;

    return id;
}
