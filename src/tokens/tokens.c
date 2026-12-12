#include "tokens/tokens.h"
#include "diagnostics/diagnostics.h"
#include "diagnostics/types.h"
#include "threadpool/types.h"
#include "tokens/types.h"
#include "utils/debug.h"
#include "utils/types.h"
#include "utils/wrappers.h"

#include <assert.h>
#include <stdckdint.h>
#include <stdlib.h>
#include <strings.h>
#include <threads.h>

extern thread_local ThreadContext thread_context;

void token_array_init(TokenArray *array, u64 capacity) {
    assert(array != null);
    assert(((capacity & (capacity - 1)) == 0) && "capacity is not power of two");

    u64 size = sizeof(Token) * capacity;

    array->items    = lily_alloc(size);
    array->count    = 0;
    array->capacity = capacity;

    debug_log("Created new token array with capacty %lu", capacity);
}

inline void token_array_destroy(TokenArray *array) {
    assert(array);

    debug_log("Deleting TokenArray: Count=%lu Capacity=%lu", array->count, array->capacity);

    lily_free(array->items);
}

/*
 *
 * extracting literals from the buffer
 *
 */

u64 get_integer_literal_from_token(File *file, Token token) {
    char *start = file->buffer.ptr + token.start;

    u32 base          = 10;
    u32 prefix_length = 0;

    const char *help = "the maximum integer is '18446744073709551615'";

    if (token.length >= 2 && start[0] == '0') {
        if (start[1] == 'x') {
            base          = 16;
            prefix_length = 2;

            help = "the maximum hexadecimal integer value is '0xffffffffffffffffff'";
        } else if (start[1] == 'b') {
            base          = 2;
            prefix_length = 2;

            help = "the maximum binary integer value is 64 digits long";
        } else if (start[1] == 'o') {
            base          = 8;
            prefix_length = 2;

            help = "the maximum octal integer value is '0x1777777777777777777777'";
        }
    }

    u64 value = 0;

    for (u32 i = prefix_length; i < token.length; i += 1) {
        char c = start[i];

        if (c == '_') {
            continue;
        }

        u64 digit = 0;

        if (c >= '0' && c <= '9') {
            digit = c - '0';
        } else if (c >= 'A' && c <= 'F') {
            digit = c - 'A' + 10;
        } else if (c >= 'a' && c <= 'f') {
            digit = c - 'a' + 10;
        } else {
            diagnostic_add_token(
                thread_context.diagnostic_engine,
                file,
                DIAG_ERROR,
                &token,
                DIAG_LOC_WHOLE_TOK,
                "invalid digit in integer literal",
                "invalid integer value"
            );

            return 0;
        }

        if (digit >= base) {
            diagnostic_add_token(
                thread_context.diagnostic_engine,
                file,
                DIAG_ERROR,
                &token,
                DIAG_LOC_WHOLE_TOK,
                "digit is invalid for integer's base",
                "invalid integer value (digit >= base)"
            );

            return 0;
        }

        if (value > (U64_MAX - digit) / base) {
            diagnostic_add_token(
                thread_context.diagnostic_engine,
                file,
                DIAG_ERROR,
                &token,
                DIAG_LOC_START_OF_TOK,
                "integer literal is too big to be represented",
                help
            );

            return 0;
        }

        value = value * base + digit;
    }

    return value;
}

f64 get_floating_literal_from_token(File *file, Token token) {
    char *start = file->buffer.ptr + token.start;
    char *end   = start + token.length;

    char putback = *end;

    *end = 0;

    f64 value = strtod(start, null);

    *end = putback;

    return value;
}

char get_character_literal_from_token(File *file, Token token) {
    return *(file->buffer.ptr + token.start + 1);
}
