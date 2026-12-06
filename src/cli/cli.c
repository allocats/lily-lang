#include "cli/cli.h"
#include "utils/macros.h"
#include "utils/timer.h"
#include "utils/types.h"

#include <stdio.h>
#include <unistd.h>

#define LILY_VERSION "0.0.1"

const char *ANSI_RED;
const char *ANSI_GREEN;
const char *ANSI_YELLOW;
const char *ANSI_BLUE;
const char *ANSI_MAGENTA;
const char *ANSI_CYAN;
const char *ANSI_BOLD;
const char *ANSI_RESET;

void cli_init_ansi_codes(void) {
    if (isatty(STDOUT_FILENO)) {
        ANSI_RED     = "\x1b[31m";
        ANSI_GREEN   = "\x1b[32m";
        ANSI_YELLOW  = "\x1b[33m";
        ANSI_BLUE    = "\x1b[34m";
        ANSI_MAGENTA = "\x1b[35m";
        ANSI_CYAN    = "\x1b[36m";
        ANSI_BOLD    = "\x1b[1m";
        ANSI_RESET   = "\x1b[0m";
    } else {
        ANSI_RED     = "";
        ANSI_GREEN   = "";
        ANSI_YELLOW  = "";
        ANSI_BLUE    = "";
        ANSI_MAGENTA = "";
        ANSI_CYAN    = "";
        ANSI_BOLD    = "";
        ANSI_RESET   = "";
    }
}

void cli_print_usage(const char *arg) {
    fprintf(stderr, "%s: %serror:%s %sno input files%s\n", arg, ANSI_RED, ANSI_RESET, ANSI_BOLD, ANSI_RESET);
    fflush(stderr);
}

void cli_print_version(void) {
    fprintf(stdout, "lily version %s\n", LILY_VERSION);
    fflush(stdout);
}

void cli_print_home_error(const char *arg) {
    fprintf(stderr, "%s: %serror:%s %scannot get home path%s\n", arg, ANSI_RED, ANSI_RESET, ANSI_BOLD, ANSI_RESET);
    fflush(stderr);
}

void cli_print_compiler_stats(Timer *frontend_timer, Timer *backend_timer, Timer *linker_timer) {
    f64 frontend_time = timer_elapsed_seconds(frontend_timer);
    f64 backend_time  = timer_elapsed_seconds(backend_timer);
    f64 linker_time   = timer_elapsed_seconds(linker_timer);

    fprintf(stdout, "\nFrontend time: %.6fs\n", frontend_time);
    fprintf(stdout, "Backend time: %.6fs\n", backend_time);
    fprintf(stdout, "Linker time: %.6fs\n\n", linker_time);
    fprintf(stdout, "Total time: %.6fs\n\n", frontend_time + backend_time + linker_time);

    fflush(stdout);
}

void cli_print_workspace_stats(const Workspace *ws) {
    u32 file_count          = ws->file_interner.count;
    u32 total_lines_of_code = 0;

    for (u32 i = 0; i < file_count; i++) {
        total_lines_of_code += ws->file_interner.entries[i]->lines_of_code;
    }

    fprintf(stdout, "Stats for Workspace %u (\"%.*s\")\n", ws->id, STR8_FMT(ws->name));
    fprintf(stdout, "%u files (%u lines of code)\n", file_count, total_lines_of_code);

    f64 frontend_time = timer_elapsed_seconds(&ws->frontend_timer);
    f64 backend_time  = timer_elapsed_seconds(&ws->backend_timer);
    f64 linker_time   = timer_elapsed_seconds(&ws->linker_timer);

    fprintf(stdout, "\nFrontend time: %.6fs\n", frontend_time);
    fprintf(stdout, "Backend time: %.6fs\n", backend_time);
    fprintf(stdout, "Linker time: %.6fs\n\n", linker_time);
    fprintf(stdout, "Total time: %.6fs\n\n", frontend_time + backend_time + linker_time);

    fflush(stdout);
}

void cli_print_help(void) {
    const char msg[] = {
        "\n"
        "Usage: lily [options] input_file.lily\n"
        "\n"
        "Options:\n"
        "    -help          Print this message\n"
        "    -version       Print the compiler version\n"
        "    -release       Build an optimised release executable\n"
        "    -static        Build a statically linked executable\n"
        "    -emit-ir       Emit the LLVM IR for each file\n"
        "    -verify-ir     Verify the LLVM IR before compiling the executable\n"
        "\n"
    };

    fprintf(stdout, msg);
    fflush(stdout);
}
