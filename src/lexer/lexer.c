#include "lexer/lexer.h"
#include "diagnostics/diagnostics.h"
#include "diagnostics/types.h"
#include "files/types.h"
#include "lexer/types.h"
#include "threadpool/types.h"
#include "tokens/kinds.h"
#include "tokens/types.h"
#include "utils/debug.h"
#include "utils/macros.h"
#include "utils/types.h"
#include "utils/wrappers.h"

#include <assert.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>

extern thread_local ThreadContext thread_context;

// ========= Identifier Macros ==========
#define IS_DIGIT(c) (CHAR_MAP[(unsigned char)(c)] & 1)
#define IS_ALPHA(c) (CHAR_MAP[(unsigned char)(c)] & 2)
#define IS_OPERATOR(c) (CHAR_MAP[(unsigned char)(c)] & 4)
#define IS_DELIMITER(c) (CHAR_MAP[(unsigned char)(c)] & 8)
#define IS_WHITESPACE(c) (CHAR_MAP[(unsigned char)(c)] & 16)
#define IS_CHAR_DELIM(c) (CHAR_MAP[(unsigned char)(c)] & 32)
#define IS_STRING_DELIM(c) (CHAR_MAP[(unsigned char)(c)] & 64)
#define IS_ALPHA_NUMERIC(c) (CHAR_MAP[(unsigned char)(c)] & 3)

// ======== Delimiter Stack Functions ==========
static void delimiter_match(Lexer *lexer, Token *token);
static void delimiter_stack_push(Lexer *lexer, u32 index);

// ======== Lexing Functions ==========
static void lex_whitespace(Lexer *lexer);
static void lex_word(Lexer *lexer);
static void lex_number(Lexer *lexer);
static void lex_operator(Lexer *lexer);
static void lex_delimiter(Lexer *lexer);
static void lex_char_lit(Lexer *lexer);
static void lex_string_lit(Lexer *lexer);
static void lex_invalid(Lexer *lexer);

// ======== Keyword or Identifier ==========
static TokenKind classify_word(const char *start, u16 length);

// ======== Helpers ==========
static bool character_is_hex(const char *cursor);
static bool character_is_octal(const char *cursor);
static bool character_is_binary(const char *cursor);

static Token *tokens_get_new_token(Lexer *lexer);

/*
 *  ========================================================
 *
 *          Jump Table based on the first character
 *
 *  ========================================================
 */

// Function pointer to lexing function
typedef void (*LexFn)(Lexer *);

static const LexFn LEXER_DISPATCH[256] = {
    ['0' ... '9'] = lex_number,

    ['a' ... 'z'] = lex_word,
    ['A' ... 'Z'] = lex_word,
    ['_']         = lex_word,

    ['@'] = lex_operator,
    ['#'] = lex_operator,
    ['$'] = lex_operator,
    ['?'] = lex_operator,
    ['&'] = lex_operator,
    ['|'] = lex_operator,
    ['~'] = lex_operator,
    ['^'] = lex_operator,
    ['-'] = lex_operator,
    ['+'] = lex_operator,
    ['/'] = lex_operator,
    ['*'] = lex_operator,
    ['%'] = lex_operator,
    ['='] = lex_operator,
    ['!'] = lex_operator,
    ['<'] = lex_operator,
    ['>'] = lex_operator,
    ['.'] = lex_operator,

    [',']  = lex_delimiter,
    ['[']  = lex_delimiter,
    [']']  = lex_delimiter,
    ['(']  = lex_delimiter,
    [')']  = lex_delimiter,
    ['{']  = lex_delimiter,
    ['}']  = lex_delimiter,
    [';']  = lex_delimiter,
    [':']  = lex_delimiter,
    ['\0'] = lex_delimiter,

    [' ']  = lex_whitespace,
    ['\t'] = lex_whitespace,
    ['\n'] = lex_whitespace,
    ['\f'] = lex_whitespace,
    ['\r'] = lex_whitespace,

    ['\''] = lex_char_lit,
    ['\"'] = lex_string_lit,
};

/*
 *  ========================================================
 *
 *                Entrypoint Lexing Function
 *
 *  ========================================================
 */

void lex_file(File *file) {
    assert(file->stage == FILE_LEXING);

    debug_log("Lexing file %u", file->id);

    str8 buffer = file->buffer;

    const char *buffer_start = buffer.ptr;
    const char *buffer_end   = buffer_start + buffer.len;

    Lexer lexer = {
        .file   = file,
        .stack  = {.top = 0},
        .cursor = buffer_start,
        .end    = buffer_end,
        .line   = 1,
    };

    while (lexer.cursor < lexer.end) {
        LexFn fn = LEXER_DISPATCH[(unsigned char) *lexer.cursor];

        fn ? fn(&lexer) : lex_invalid(&lexer);
    }

    if (file->stage != FILE_ERROR) {
        file->stage = FILE_LEXED;
    }

    if (lexer.stack.top != 0) {
        u32 index = lexer.stack.items[lexer.stack.top - 1];

        Token *delim_tok = &file->tokens.items[index];

        diagnostic_add_token(
            thread_context.diagnostic_engine,
            file,
            DIAG_ERROR,
            delim_tok,
            DIAG_LOC_WHOLE_TOK,
            "unclosed delimiter",
            "add closing delimiter"
        );

        file->stage = FILE_ERROR;
    }

    if (file->tokens.count == 0) {
        file->stage = FILE_ERROR;
    }

    file->lines_of_code = lexer.line;
}

/*
 *  ========================================================
 *
 *                     Lexing Functions
 *
 *  ========================================================
 */

static void lex_whitespace(Lexer *lexer) {
    const char *cursor = lexer->cursor;

    u32 line = lexer->line;

    while (IS_WHITESPACE(*cursor)) {
        if (*cursor == '\n') {
            line += 1;
        }

        cursor += 1;
    }

    lexer->cursor = cursor;
    lexer->line   = line;
}

static void lex_word(Lexer *lexer) {
    Token *token = tokens_get_new_token(lexer);

    const char *buffer_ptr = lexer->file->buffer.ptr;

    const char *cursor = lexer->cursor;
    const char *start  = lexer->cursor;

    while (IS_ALPHA_NUMERIC(*cursor)) {
        cursor += 1;
    }

    u32 length = cursor - start;

    assert(length < U16_MAX && "Tokens cannot be more than 65535 characters in length");

    token->kind   = classify_word(start, length);
    token->start  = start - buffer_ptr;
    token->length = length;

    lexer->cursor = cursor;
}

static void lex_number(Lexer *lexer) {
    Token *token = tokens_get_new_token(lexer);

    const char *buffer_ptr = lexer->file->buffer.ptr;

    const char *cursor = lexer->cursor;
    const char *start  = cursor;

    token->kind  = TOK_INTEGER_LIT;
    token->start = start - buffer_ptr;

    bool is_floating_point = false;

    if (*start == '0') {
        char c = *(start + 1);

        const char *value_cursor = start + 2;

        if (c == 'x') {
            while (character_is_hex(value_cursor)) {
                value_cursor += 1;
            }

            token->length = value_cursor - start;
            lexer->cursor = value_cursor;

            if (IS_ALPHA(*value_cursor)) {
                token->kind = TOK_ERROR;
                token->length = value_cursor - start;

                lexer->cursor = value_cursor;
                lexer->file->stage = FILE_ERROR;

                diagnostic_add_token(
                    thread_context.diagnostic_engine,
                    lexer->file,
                    DIAG_ERROR,
                    token,
                    DIAG_LOC_END_OF_TOK,
                    "invalid hex value",
                    "hex values range from '0' -> '9', 'A' -> 'F', or 'a' -> 'f'"
                );
            }

            return;
        } else if (c == 'o') {
            while (character_is_octal(value_cursor)) {
                value_cursor += 1;
            }

            token->length = value_cursor - start;
            lexer->cursor = value_cursor;

            if (IS_ALPHA_NUMERIC(*value_cursor)) {
                token->kind = TOK_ERROR;
                token->length = value_cursor - start;

                lexer->cursor = value_cursor;
                lexer->file->stage = FILE_ERROR;

                diagnostic_add_token(
                    thread_context.diagnostic_engine,
                    lexer->file,
                    DIAG_ERROR,
                    token,
                    DIAG_LOC_END_OF_TOK,
                    "invalid octal value",
                    "octal values range from '0' -> '7'"
                );
            }

            return;
        } else if (c == 'b') {
            while (character_is_binary(value_cursor)) {
                value_cursor += 1;
            }

            token->length = value_cursor - start;
            lexer->cursor = value_cursor;

            if (IS_ALPHA_NUMERIC(*value_cursor)) {
                token->kind = TOK_ERROR;
                token->length = value_cursor - start;

                lexer->cursor = value_cursor;
                lexer->file->stage = FILE_ERROR;

                diagnostic_add_token(
                    thread_context.diagnostic_engine,
                    lexer->file,
                    DIAG_ERROR,
                    token,
                    DIAG_LOC_END_OF_TOK,
                    "invalid binary value",
                    "binary values are '0' or '1'"
                );
            }

            return;
        }
    }

    while (IS_DIGIT(*cursor) || *cursor == '_') {
        cursor += 1;
    }

    if (*cursor == '.') {
        is_floating_point = true;

        cursor += 1;

        while (IS_DIGIT(*cursor) || *cursor == '_') {
            cursor += 1;
        }
    }

    token->kind   = is_floating_point ? TOK_FLOAT_LIT : TOK_INTEGER_LIT;
    token->length = cursor - start;

    lexer->cursor = cursor;
}

static void lex_operator(Lexer *lexer) {
    Token *token = tokens_get_new_token(lexer);

    const char *buffer_ptr = lexer->file->buffer.ptr;

    const char *cursor = lexer->cursor;
    const char *start  = cursor;

    // init
    token->start  = start - buffer_ptr;
    token->length = 1;

    cursor += 1;

    switch (*start) {
    case '@': {
        token->kind = TOK_AT;
    } break;

    case '#': {
        token->kind = TOK_HASHTAG;
    } break;

    case '$': {
        token->kind = TOK_DOLLAR;
    } break;

    case '?': {
        token->kind = TOK_QUESTION;
    } break;

    case '=': {
        if (*cursor == '=') {
            token->kind = TOK_EQ_EQ;
            cursor += 1;
            break;
        }

        token->kind = TOK_EQ;
    } break;

    case '!': {
        if (*cursor == '=') {
            token->kind = TOK_BANG_EQ;
            cursor += 1;
            break;
        }

        token->kind = TOK_BANG;
    } break;

    case '+': {
        if (*cursor == '=') {
            token->kind = TOK_PLUS_EQ;
            cursor += 1;
            break;
        }

        if (*cursor == '+') {
            cursor += 1;

            token->kind   = TOK_ERROR;
            token->start  = start - buffer_ptr;
            token->length = cursor - start;

            diagnostic_add_token(
                thread_context.diagnostic_engine,
                lexer->file,
                DIAG_ERROR,
                token,
                DIAG_LOC_WHOLE_TOK,
                "invalid operator '++'",
                "use '+= 1' instead"
            );

            lexer->file->stage = FILE_ERROR;

            break;
        }

        token->kind = TOK_PLUS;
    } break;

    case '-': {
        if (*cursor == '=') {
            token->kind = TOK_MINUS_EQ;
            cursor += 1;
            break;
        }

        if (*cursor == '-') {
            cursor += 1;

            token->kind   = TOK_ERROR;
            token->start  = start - buffer_ptr;
            token->length = cursor - start;

            diagnostic_add_token(
                thread_context.diagnostic_engine,
                lexer->file,
                DIAG_ERROR,
                token,
                DIAG_LOC_WHOLE_TOK,
                "invalid operator '--'",
                "use '-= 1' instead"
            );

            lexer->file->stage = FILE_ERROR;

            break;
        }

        if (*cursor == '>') {
            token->kind = TOK_ARROW;
            cursor += 1;
            break;
        }

        token->kind = TOK_MINUS;
    } break;

    case '*': {
        if (*cursor == '=') {
            token->kind = TOK_STAR_EQ;
            cursor += 1;
            break;
        }

        token->kind = TOK_STAR;
    } break;

    case '/': {
        if (*cursor == '=') {
            token->kind = TOK_SLASH_EQ;
            cursor += 1;
            break;
        }

        if (*cursor == '/') {
            lexer->file->tokens.count--;

            while (*cursor != 0 && *cursor != '\n') {
                cursor += 1;
            }

            if (*cursor != 0) {
                cursor += 1;
            }

            break;
        }

        if (*cursor == '*') {
            u32 depth = 1;

            lexer->file->tokens.count--;

            while (depth > 0 && *cursor != 0) {
                cursor += 1;

                if (*cursor == '/') {
                    cursor += 1;

                    if (*cursor == 0) {
                        diagnostic_add_token(
                            thread_context.diagnostic_engine,
                            lexer->file,
                            DIAG_ERROR,
                            token,
                            DIAG_LOC_WHOLE_TOK,
                            "unterminated comment",
                            "add a terminating '*/'"
                        );

                        lexer->cursor = cursor;
                        return;
                    }

                    if (*cursor == '*') {
                        depth += 1;
                    }
                } else if (*cursor == '*') {
                    cursor += 1;

                    if (*cursor == 0) {
                        diagnostic_add_token(
                            thread_context.diagnostic_engine,
                            lexer->file,
                            DIAG_ERROR,
                            token,
                            DIAG_LOC_WHOLE_TOK,
                            "unterminated comment",
                            "add a terminating '*/'"
                        );

                        lexer->cursor = cursor;
                        return;
                    }

                    if (*cursor == '/') {
                        depth -= 1;
                    }
                }
            }

            if (depth > 0) {
                diagnostic_add_token(
                    thread_context.diagnostic_engine,
                    lexer->file,
                    DIAG_ERROR,
                    token,
                    DIAG_LOC_WHOLE_TOK,
                    "unterminated comment",
                    "add a terminating '*/'"
                );

                lexer->cursor = cursor;
                return;
            }

            if (*cursor != 0) {
                cursor += 1;
            }

            break;
        }

        token->kind = TOK_SLASH;
    } break;

    case '%': {
        if (*cursor == '=') {
            token->kind = TOK_PERCENT_EQ;
            cursor += 1;
            break;
        }

        token->kind = TOK_PERCENT;
    } break;

    case '~': {
        token->kind = TOK_TILDE;
    } break;

    case '^': {
        if (*cursor == '=') {
            token->kind = TOK_CARET_EQ;
            cursor += 1;
            break;
        }

        token->kind = TOK_CARET;
    } break;

    case '&': {
        if (*cursor == '=') {
            token->kind = TOK_AMP_EQ;
            cursor += 1;
            break;
        }

        if (*cursor == '&') {
            token->kind = TOK_AMP_AMP;
            cursor += 1;
            break;
        }

        token->kind = TOK_AMP;
    } break;

    case '|': {
        if (*cursor == '=') {
            token->kind = TOK_PIPE_EQ;
            cursor += 1;
            break;
        }

        if (*cursor == '|') {
            token->kind = TOK_PIPE_PIPE;
            cursor += 1;
            break;
        }

        token->kind = TOK_PIPE;
    } break;

    case '>': {
        if (*cursor == '=') {
            token->kind = TOK_GT_EQ;
            cursor += 1;
            break;
        }

        if (*cursor == '>') {
            token->kind = TOK_SHR;
            cursor += 1;

            if (*cursor == '=') {
                token->kind = TOK_SHR_EQ;
                cursor += 1;
            }

            break;
        }

        token->kind = TOK_GT;
    } break;

    case '<': {
        if (*cursor == '=') {
            token->kind = TOK_LT_EQ;
            cursor += 1;
            break;
        }

        if (*cursor == '<') {
            token->kind = TOK_SHL;
            cursor += 1;

            if (*cursor == '=') {
                token->kind = TOK_SHL_EQ;
                cursor += 1;
            }

            break;
        }

        token->kind = TOK_LT;
    } break;

    case '.': {
        if (*cursor == '.') {
            token->kind = TOK_DOT_DOT;
            cursor += 1;

            if (*cursor == '.') {
                token->kind = TOK_ELLIPSIS;
                cursor += 1;
            }

            break;
        }

        token->kind = TOK_DOT;
    } break;
    }

    token->start  = start - buffer_ptr;
    token->length = cursor - start;

    lexer->cursor = cursor;
}

static void lex_delimiter(Lexer *lexer) {
    Token *token = tokens_get_new_token(lexer);

    const char *buffer_ptr = lexer->file->buffer.ptr;

    const char *cursor = lexer->cursor;
    const char *start  = cursor;

    cursor += 1;

    token->start  = start - buffer_ptr;
    token->length = cursor - start;

    switch (*start) {
    case ',': {
        token->kind = TOK_COMMA;
    } break;

    case ';': {
        token->kind = TOK_SEMI;
    } break;

    case ':': {
        token->kind = TOK_COLON;

        if (*cursor == ':') {
            token->kind = TOK_COLON_COLON;
            token->length += 1;

            cursor += 1;
        }
    } break;

    case '(': {
        token->kind = TOK_L_PAREN;

        delimiter_stack_push(lexer, lexer->file->tokens.count - 1);
    } break;

    case ')': {
        token->kind = TOK_R_PAREN;

        delimiter_match(lexer, token);
    } break;

    case '[': {
        token->kind = TOK_L_BRACKET;

        delimiter_stack_push(lexer, lexer->file->tokens.count - 1);
    } break;

    case ']': {
        token->kind = TOK_R_BRACKET;

        delimiter_match(lexer, token);
    } break;

    case '{': {
        token->kind = TOK_L_BRACE;

        delimiter_stack_push(lexer, lexer->file->tokens.count - 1);
    } break;

    case '}': {
        token->kind = TOK_R_BRACE;

        delimiter_match(lexer, token);
    } break;

    case '\0': {
        token->kind = TOK_EOF;

        cursor = lexer->end;
    } break;
    }

    lexer->cursor = cursor;
}

static void lex_char_lit(Lexer *lexer) {
    Token *token = tokens_get_new_token(lexer);

    const char *buffer_ptr = lexer->file->buffer.ptr;

    const char *cursor = lexer->cursor;
    const char *start  = cursor;

    token->kind  = TOK_CHAR_LIT;
    token->start = cursor - buffer_ptr;

    cursor += 1;

    // empty char literal
    if (*cursor == '\'') {
        token->kind   = TOK_ERROR;
        token->length = cursor - start;

        lexer->file->stage = FILE_ERROR;

        diagnostic_add_token(
            thread_context.diagnostic_engine,
            lexer->file,
            DIAG_ERROR,
            token,
            DIAG_LOC_WHOLE_TOK,
            "empty char literal",
            "add a char to this literal"
        );

        lexer->cursor = cursor;

        return;
    }

    if (*cursor == '\\') {
        cursor += 1;
    }

    cursor += 1;

    // unterminated char literal
    if (*cursor != '\'') {
        token->kind   = TOK_ERROR;
        token->length = cursor - start;

        lexer->file->stage = FILE_ERROR;

        diagnostic_add_token(
            thread_context.diagnostic_engine,
            lexer->file,
            DIAG_ERROR,
            token,
            DIAG_LOC_WHOLE_TOK,
            "unterminated char literal",
            "add the closing delimiter to this char literal"
        );

        cursor += 1;

        lexer->cursor = cursor;

        return;
    }

    token->start  = start - buffer_ptr;
    token->length = ++cursor - start;

    lexer->cursor = cursor;
}

static void lex_string_lit(Lexer *lexer) {
    Token *token = tokens_get_new_token(lexer);

    const char *buffer_ptr = lexer->file->buffer.ptr;

    const char *cursor = lexer->cursor;
    const char *start  = cursor;

    token->kind  = TOK_STRING_LIT;
    token->start = start - buffer_ptr;

    cursor += 1;

    while (*cursor != '\"' && *cursor != 0) {
        cursor += 1;

        if (*cursor == '\\') {
            cursor += 2;
        }
    }

    // unterminated string literal
    if (*cursor != '\"') {
        token->kind   = TOK_ERROR;
        token->length = cursor - start;

        lexer->file->stage = FILE_ERROR;

        diagnostic_add_token(
            thread_context.diagnostic_engine,
            lexer->file,
            DIAG_ERROR,
            token,
            DIAG_LOC_WHOLE_TOK,
            "unterminated string literal",
            "add the closing delimiter to this string literal"
        );
    }

    cursor += 1;

    u32 length = cursor - start;

    assert(length < U16_MAX);

    token->length = length;

    lexer->cursor = cursor;
}

static void lex_invalid(Lexer *lexer) {
    lexer->file->stage = FILE_ERROR;

    Token *token = tokens_get_new_token(lexer);

    const char *buffer_ptr = lexer->file->buffer.ptr;

    const char *cursor = lexer->cursor;
    const char *start  = cursor;

    while (
        !IS_ALPHA(*cursor) &&
        !IS_DIGIT(*cursor) &&
        !IS_OPERATOR(*cursor) &&
        !IS_CHAR_DELIM(*cursor) &&
        !IS_STRING_DELIM(*cursor) &&
        !IS_DELIMITER(*cursor) &&
        !IS_WHITESPACE(*cursor)) {
        cursor += 1;
    }

    token->kind  = TOK_ERROR;
    token->start = start - buffer_ptr;

    u32 length = cursor - start;

    assert(length < U16_MAX);

    token->length = length;

    diagnostic_add_token(
        thread_context.diagnostic_engine,
        lexer->file,
        DIAG_ERROR,
        token,
        DIAG_LOC_WHOLE_TOK,
        "unknown token",
        null
    );

    lexer->cursor = cursor;
}

/*
 *  ========================================================
 *
 *       Classify if a word is a keyword or Identifier
 *
 *  ========================================================
 */

static TokenKind classify_word(const char *start, u16 length) {
    switch (length) {
    case 2: {
        if (start[0] == 'f' && start[1] == 'n') {
            return TOK_KW_FN;
        }

        if (start[0] == 'i' && start[1] == 'f') {
            return TOK_KW_IF;
        }

        return TOK_IDENTIFIER;
    }

    case 3: {
        switch (start[0]) {
        case 'f': {
            return (start[1] == 'o' && start[2] == 'r') ? TOK_KW_FOR : TOK_IDENTIFIER;
        }

        default: {
            return TOK_IDENTIFIER;
        }
        }
    } 

    case 4: {
        switch (start[0]) {
        case 'c': {
            if (start[1] == 'a' && start[2] == 's' && start[3] == 't') {
                return TOK_KW_CAST;
            }

            return TOK_IDENTIFIER;
        }

        case 'e': {
            if (start[1] == 'l' && start[2] == 's' && start[3] == 'e') {
                return TOK_KW_ELSE;
            }

            if (start[1] == 'n' && start[2] == 'u' && start[3] == 'm') {
                return TOK_KW_ENUM;
            }

            return TOK_IDENTIFIER;
        }

        case 'n': {
            if (start[1] == 'u' && start[2] == 'l' && start[3] == 'l') {
                return TOK_KW_NULL;
            }

            return TOK_IDENTIFIER;
        }

        case 't': {
            if (start[1] == 'r' && start[2] == 'u' && start[3] == 'e') {
                return TOK_KW_TRUE;
            }

            return TOK_IDENTIFIER;
        }

        default: {
            return TOK_IDENTIFIER;
        }
        }
    }

    case 5: {
        switch (start[0]) {
        case 'b': {
            return (memcmp(start, "break", 5) == 0) ? TOK_KW_BREAK : TOK_IDENTIFIER;
        }

        case 'c': {
            return (memcmp(start, "const", 5) == 0) ? TOK_KW_CONST : TOK_IDENTIFIER;
        }

        case 'd': {
            return (memcmp(start, "defer", 5) == 0) ? TOK_KW_DEFER : TOK_IDENTIFIER;
        }

        case 'f': {
            return (memcmp(start, "false", 5) == 0) ? TOK_KW_FALSE : TOK_IDENTIFIER;
        }

        case 'u': {
            return (memcmp(start, "union", 5) == 0) ? TOK_KW_UNION : TOK_IDENTIFIER;
        }

        case 'w': {
            return (memcmp(start, "while", 5) == 0) ? TOK_KW_WHILE : TOK_IDENTIFIER;
        }

        default: {
            return TOK_IDENTIFIER;
        }
        }
    } 

    case 6: {
        switch (start[0]) {
        case 'r': {
            return (memcmp(start, "return", 6) == 0) ? TOK_KW_RETURN : TOK_IDENTIFIER;
        }

        case 's': {
            return (memcmp(start, "struct", 6) == 0) ? TOK_KW_STRUCT : TOK_IDENTIFIER;
        }

        default: {
            return TOK_IDENTIFIER;
        }
        }
    } 

    case 7: {
        switch (start[0]) {
        case 's': {
            return (memcmp(start, "size_of", 7) == 0) ? TOK_KW_SIZE_OF : TOK_IDENTIFIER;
        }

        case 't': {
            return (memcmp(start, "type_of", 7) == 0) ? TOK_KW_TYPE_OF : TOK_IDENTIFIER;
        }

        default: {
            return TOK_IDENTIFIER;
        }
        }
    } 

    case 8: {
        switch (start[0]) {
        case 'a': {
            return (memcmp(start, "align_of", 8) == 0) ? TOK_KW_ALIGN_OF : TOK_IDENTIFIER;
        }

        case 'c': {
            return (memcmp(start, "continue", 8) == 0) ? TOK_KW_CONTINUE : TOK_IDENTIFIER;
        }

        default: {
            return TOK_IDENTIFIER;
        }
        }
    } 

    case 10: {
        switch (start[0]) {
        case 't': {
            return (memcmp(start, "type_id_of", 10) == 0) ? TOK_KW_TYPE_ID_OF : TOK_IDENTIFIER;
        }

        default: {
            return TOK_IDENTIFIER;
        }
        }
    }

    default: {
        return TOK_IDENTIFIER;
    } 
    }
}

/*
 *  ========================================================
 *
 *                  Delimiter Stack Functions
 *
 *  ========================================================
 */

static bool delimiter_matches(TokenKind open, TokenKind close) {
    switch (open) {
    case TOK_L_PAREN:
        return close == TOK_R_PAREN;
    case TOK_L_BRACKET:
        return close == TOK_R_BRACKET;
    case TOK_L_BRACE:
        return close == TOK_R_BRACE;
    default:
        return false;
    }
}

static void delimiter_match(Lexer *lexer, Token *token) {
    if (lexer->stack.top == 0) {
        diagnostic_add_token(
            thread_context.diagnostic_engine,
            lexer->file,
            DIAG_ERROR,
            token,
            DIAG_LOC_WHOLE_TOK,
            "unopened delimiter",
            null
        );

        lexer->file->stage = FILE_ERROR;
        return;
    }

    Token *open = &lexer->file->tokens.items[lexer->stack.items[lexer->stack.top - 1]];

    if (!delimiter_matches(open->kind, token->kind)) {
        diagnostic_add_token(
            thread_context.diagnostic_engine,
            lexer->file,
            DIAG_ERROR,
            token,
            DIAG_LOC_WHOLE_TOK,
            "mismatched delimiters",
            null
        );

        lexer->file->stage = FILE_ERROR;
        return;
    }

    lexer->stack.top--;
}

static void delimiter_stack_push(Lexer *lexer, u32 index) {
    assert(lexer->stack.top < DELIMITER_STACK_MAX_DEPTH && "Max delimiter stack depth");
    lexer->stack.items[lexer->stack.top++] = index;
}

/*
 *  ========================================================
 *
 *                      Helper Functions
 *
 *  ========================================================
 */

static bool character_is_hex(const char *cursor) {
    return (*cursor >= '0' && *cursor <= '9') || 
           (*cursor >= 'a' && *cursor <= 'f') || 
           (*cursor >= 'A' && *cursor <= 'F') ||
           (*cursor == '_');
}

static bool character_is_octal(const char *cursor) {
    return (*cursor >= '0' && *cursor <= '7') || (*cursor == '_');
}

static bool character_is_binary(const char *cursor) {
    return *cursor == '0' || *cursor == '1' || *cursor == '_';
}

static Token *tokens_get_new_token(Lexer *lexer) {
    TokenArray *arr = &lexer->file->tokens;

    debug_assert(arr != null);
    debug_assert(arr->items != null);
    debug_assert(arr->capacity > 0);
    debug_assert(arr->count <= arr->capacity);

    if (UNLIKELY(arr->count >= arr->capacity)) {
        u64 old_size = arr->capacity * sizeof(Token);
        u64 new_size = old_size * 2;

        assert(new_size > old_size);

        arr->items = lily_realloc(arr->items, new_size);
        arr->capacity *= 2;

        debug_log("Reallocated TokenArray arr -> items from %lu to %lu bytes", old_size, new_size);
    }

    return &arr->items[arr->count++];
}
