#include "ast/kinds.h"
#include "diagnostics/diagnostics.h"
#include "diagnostics/types.h"
#include "ids.h"
#include "parser/declarations/declarations.h"
#include "parser/directives/directives.h"
#include "parser/parser.h"
#include "parser/recovery/recovery.h"
#include "parser/recovery/types.h"
#include "threadpool/types.h"

#include <pthread.h>

extern thread_local ThreadContext thread_context;

AstNodeId parse_directive_declaration(Parser *p, AstNodeId id, StringId name) {
    AstNodeId directive_id  = parse_directive(p);
    AstNode *directive_node = parser_get_node(p, directive_id);

    if (directive_node->kind == AST_ERROR) {
        return parser_error(p, id, RECOVERY_NONE);
    }

    if (directive_node->kind != AST_IMPORT_DIRECTIVE && directive_node->kind != AST_EXECUTE_DIRECTIVE) {
        diagnostic_add_token_span(
            thread_context.diagnostic_engine,
            p->file,
            DIAG_ERROR,
            directive_node->tokens,
            "only import and execute directives can be assigned",
            "expected `#import` or `#executed` for assigned directive"
        );

        return parser_error(p, id, RECOVERY_NONE);
    }

    AstNode *node = parser_get_node(p, id);

    if (directive_node->kind == AST_IMPORT_DIRECTIVE) {
        node->kind = AST_IMPORT_DECL;

        node->as.import_decl.name   = name;
        node->as.import_decl.import = directive_id;
    } else {
        node->kind = AST_VARIABLE_DECL;

        node->as.variable_decl.name                     = name;
        node->as.variable_decl.name_converted_to_global = false;

        node->as.variable_decl.init_expr = directive_id;
        node->as.variable_decl.type_expr = AST_NODE_ID_NONE;
    }

    node->tokens.end = p->cursor - 1;

    p->file->ast.total_declaration_count += 1;

    return id;
}
