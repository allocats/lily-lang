#include "parser/recovery/recovery.h"
#include "ast/kinds.h"
#include "parser/parser.h"
#include "parser/recovery/types.h"
#include "tokens/kinds.h"

/*
 *
 * bitwise trickery to check if we are at a sync token
 *
 */

#define TOK_BIT(kind) ((u64)1 << (u64)(kind))

// clang-format off
static constexpr u64 stmt_sync_tokens = TOK_BIT(TOK_EOF)       |
                                        TOK_BIT(TOK_KW_IF)     |
                                        TOK_BIT(TOK_KW_FOR)    |
                                        TOK_BIT(TOK_KW_WHILE)  |
                                        TOK_BIT(TOK_KW_DEFER)  |
                                        TOK_BIT(TOK_KW_RETURN) |
                                        TOK_BIT(TOK_R_BRACE)   |
                                        TOK_BIT(TOK_SEMI)      |
                                        TOK_BIT(TOK_HASHTAG);

static constexpr u64 expr_sync_tokens = TOK_BIT(TOK_EOF)       |
                                        TOK_BIT(TOK_L_PAREN)   |
                                        TOK_BIT(TOK_L_BRACE)   |
                                        TOK_BIT(TOK_L_BRACKET) |
                                        TOK_BIT(TOK_R_PAREN)   |
                                        TOK_BIT(TOK_R_BRACE)   |
                                        TOK_BIT(TOK_R_BRACKET) |
                                        TOK_BIT(TOK_COMMA)     |
                                        TOK_BIT(TOK_SEMI);
// clang-format on

/*
 *
 *  helpers
 *
 */

static bool is_token_sync_token(RecoveryKind recovery_kind, TokenKind kind) {
    switch (recovery_kind) {
    case RECOVERY_DECLARATION:
        return kind == TOK_EOF || kind == TOK_HASHTAG;

    case RECOVERY_EXPRESSION:
        return expr_sync_tokens & TOK_BIT(kind);

    case RECOVERY_STATEMENT:
        return stmt_sync_tokens & TOK_BIT(kind);

    case RECOVERY_NONE:
        return true;
    }

    return false;
}

void parser_recover(Parser *p, RecoveryKind kind) {
    while (p->cursor < p->token_count) {
        Token token = parser_peek(p);

        if (is_token_sync_token(kind, token.kind)) {
            return;
        }

        parser_advance(p);
    }
}

/*
 *
 *  main error function 
 *
 *  sets the offending node to AST_ERROR, and marks the end of the node
 *
 */

AstNodeId parser_error(Parser *p, AstNodeId id, RecoveryKind kind) {
    parser_recover(p, kind);

    AstNode *node = parser_get_node(p, id);

    node->kind       = AST_ERROR;
    node->tokens.end = p->cursor;

    return id;
}
