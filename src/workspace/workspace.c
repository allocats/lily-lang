#include "workspace/workspace.h"
#include "ast/types.h"
#include "cli/cli.h"
#include "cli/types.h"
#include "codegen/codegen.h"
#include "diagnostics/diagnostics.h"
#include "diagnostics/types.h"
#include "driver/types.h"
#include "files/files.h"
#include "files/types.h"
#include "ids.h"
#include "interpreter/interpreter.h"
#include "lexer/lexer.h"
#include "linker/linker.h"
#include "parser/directives/directives.h"
#include "parser/parser.h"
#include "string_interner/global/interner.h"
#include "string_interner/local/interner.h"
#include "string_interner/local/types.h"
#include "symbols/register/register.h"
#include "symbols/resolve/merge/merge.h"
#include "symbols/resolve/resolve.h"
#include "symbols/table/global/table.h"
#include "symbols/table/local/table.h"
#include "symbols/table/local/types.h"
#include "threadpool/threadpool.h"
#include "types/builtins/builtins.h"
#include "types/table/table.h"
#include "utils/debug.h"
#include "utils/macros.h"
#include "utils/timer.h"
#include "utils/types.h"
#include "utils/wrappers.h"
#include "workspace/flags.h"
#include "workspace/types.h"

#include <assert.h>
#include <linux/limits.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <threads.h>

extern Driver driver;

static void lex_and_parse_workspace(Workspace *ws);
static void register_top_level_symbols_for_workspace(Workspace *ws);
static void dispatch_top_level_symbol_registration(void *arg);
static void standard_library_map_init(Workspace *ws);
static void build_import_graph(Workspace *ws);

static void dispatch_add_source_file_to_workspace(void *arg);
static void invalid_argument(const str8 arg);
static void invalid_file(const str8 arg);
static void opt_level_already_set(const str8 arg);

typedef struct {
    Workspace *ws;
    File *file;
} DispatchArgFile;

typedef struct {
    Workspace *ws;
    str8 path;
} DispatchArgPath;

static atomic_bool failed_to_intern_file = false;

/*
 *
 * Creation and deletion
 *
 */

void workspace_init(Workspace *ws, WorkspaceId id, const str8 name) {
    assert(ws != null);

    debug_log("Creating Workspace %u: %.*s", id, STR8_FMT(name));

    ws->id             = id;
    ws->name           = name;
    ws->entry_point_id = GLOBAL_SYMBOL_ID_NONE;
    ws->type_table_id  = GLOBAL_SYMBOL_ID_NONE;

    ws->options = (WorkspaceBuildOptions){
        .optimisation_level = OPT_LEVEL_NONE,
        .target_os          = OS_LINUX,
        .target_arch        = ARCH_AMD64,
        .build_directory    = STR8_FROM_CSTR("./.build"),
        .output_directory   = STR8_FROM_CSTR(""),
        .output_name        = STR8_FROM_CSTR("main"),
    };

    file_interner_init(&ws->file_interner);

    /*
     *
     * used for AST parser, must be called after `string_interner_init()`
     *
     */
    init_directive_lut(&driver.local_string_interners[0]);

    standard_library_map_init(ws);

    type_table_init(&ws->type_table);

    debug_log("Created Workspace %u: %.*s", id, STR8_FMT(name));
}

void workspace_destroy(Workspace *ws) {
    assert(ws != null);

    type_table_destroy(&ws->type_table);

    global_symbol_table_destroy(&ws->global_symbol_table);

    file_interner_destroy(&ws->file_interner);

    global_string_interner_destroy(&ws->global_string_interner);

    arena_destroy(&ws->standard_library_map.arena);

    for (u32 i = 0; i < ws->object_path_count; i += 1) {
        lily_free(ws->object_paths[i].ptr);
    }

    lily_free(ws->object_paths);

    interpreter_destroy(&ws->interpreter);
}

/*
 *
 * helpers 
 *
 */

File *workspace_get_file(Workspace *ws, FileId id) {
    FileInterner *interner = &ws->file_interner;

    pthread_mutex_lock(&interner->mutex);

    assert(id < interner->count);

    File *file = ws->file_interner.entries[id];

    pthread_mutex_unlock(&interner->mutex);

    return file;
}

/*
 *
 * main driver for workspaces
 *
 */

void compile_workspace(Workspace *ws) {

    /*
     *  ============================
     *
     *            Frontend
     *
     *  ============================
     */

    timer_start(&ws->frontend_timer);

    lex_and_parse_workspace(ws);

    global_string_interner_init(&ws->global_string_interner);

    // get estimate number of scopes & symbols to allocate upfront to reduce
    // memory allocations and reallctions during symbol resolution
    u32 scope_count_estimate  = ws->file_interner.count;
    u32 symbol_count_estimate = 0;

    for (u32 i = 0; i < ws->file_interner.count; i += 1) {
        File *file = ws->file_interner.entries[i];

        scope_count_estimate  += file->ast.top_level_declaration_count;
        symbol_count_estimate += file->ast.total_declaration_count;
    }

    u32 local_scope_count_estimate  = scope_count_estimate / driver.local_symbol_table_count;
    u32 local_symbol_count_estimate = symbol_count_estimate / driver.local_symbol_table_count;

    for (u8 i = 0; i < driver.local_symbol_table_count; i += 1) {
        LocalSymbolTable *local_table = &driver.local_symbol_tables[i];

        local_symbol_table_init(local_table, local_scope_count_estimate, local_symbol_count_estimate, i);
        local_symbol_table_register_builtins(local_table, &ws->global_string_interner);
    }

    register_top_level_symbols_for_workspace(ws);

    /*
     *
     * create the global symbol table, and performs the merge from local tables into one global table 
     *
     * note: this frees the local symbol tables
     *
     */
    global_symbol_table_init(&ws->global_symbol_table);

    // register builtin types
    global_symbol_table_register_builtins(&ws->global_symbol_table, &ws->global_string_interner);

    // create the compile time interpreter
    interpreter_init(&ws->interpreter, ws->id);

    /*
     *
     * Update files to use the new global scope id
     *
     */
    for (u32 i = 0; i < ws->file_interner.count; i += 1) {
        File *file = ws->file_interner.entries[i];

        if (file->stage != FILE_PARSED) {
            timer_end(&ws->frontend_timer);
            return;
        }

        file->scope_id = global_scope_from_local_scope(file->scope_id);
    }

    /*
     *
     * first pass
     *
     */
    if (!resolve_imports(ws)) {
        timer_end(&ws->frontend_timer);
        return;
    }

    /*
     *
     * Register all the builtin types into the type table
     *
     */
    type_table_register_builtin_types(ws);

    builtin_scopes_init(ws);

    if (!resolve_symbols(ws)) {
        timer_end(&ws->frontend_timer);
        return;
    }

    timer_end(&ws->frontend_timer);

    if (ws->options.flags & WORKSPACE_FLAG_NO_OUTPUT) {
        return;
    }

    build_import_graph(ws);

    /*
     *  ============================
     *
     *            Codegen
     *
     *  ============================
     */

    timer_start(&ws->backend_timer);

    if (!codegen(ws)) {
        timer_end(&ws->backend_timer);
        return;
    }

    timer_end(&ws->backend_timer);

    /*
     *  ============================
     *
     *            Linker
     *
     *  ============================
     */

    timer_start(&ws->linker_timer);

    if (linker_run(ws) != 0) {
        diagnostic_add_generic(
            &driver.global_diagnostic_engine,
            DIAG_ERROR,
            "Linker failed!"
        );
    }

    timer_end(&ws->linker_timer);
}

/*
 *
 * Does wait for threads to finish
 *
 */
static void lex_and_parse_workspace(Workspace *ws) {
    u32 file_count = ws->file_interner.count;

    for (u32 i = 0; i < file_count; i += 1) {
        File *file = ws->file_interner.entries[i];

        threadpool_add_task(&driver.thread_pool, workspace_dispatch_lex_and_parse_file, file);
    }

    threadpool_wait(&driver.thread_pool);
}

void workspace_dispatch_lex_and_parse_file(void *arg) {
    File *file = (File *)arg;

    FileStage expected_stage = FILE_ALLOCATED;

    if (!atomic_compare_exchange_strong(&file->stage, &expected_stage, FILE_LEXING)) {
        return;
    }

    lex_file(file);

    if (file->stage == FILE_LEXED) {
        parse_file(file);
    }
}

/*
 *
 * Symbol registration and resolution
 *
 */

static void register_top_level_symbols_for_workspace(Workspace *ws) {
    u32 file_count = ws->file_interner.count;

    for (u32 i = 0; i < file_count; i += 1) {
        File *file = ws->file_interner.entries[i];

        DispatchArgFile *arg = arena_alloc(&driver.scratch_arena, sizeof(DispatchArgFile));

        arg->ws   = ws;
        arg->file = file;

        threadpool_add_task(&driver.thread_pool, dispatch_top_level_symbol_registration, arg);
    }

    threadpool_wait(&driver.thread_pool);

    arena_reset(&driver.scratch_arena);
}

static void dispatch_top_level_symbol_registration(void *arg) {
    DispatchArgFile *dispatched_arg = (DispatchArgFile *)arg;

    if (dispatched_arg->file->stage == FILE_PARSED) {
        symbols_register_top_level(dispatched_arg->ws, dispatched_arg->file);
    }
}

/*
 *
 * Standard Library Mapping
 *
 */

static void standard_library_map_init(Workspace *ws) {
    StandardLibraryList *list = &driver.standard_library_path_list;

    StandardLibraryMap *map = &ws->standard_library_map;

    arena_init(&map->arena, list->count * 256, ALIGN_DEFAULT);

    map->entries = arena_alloc(&map->arena, sizeof(StandardLibraryEntry) * list->count);
    map->count   = list->count;

    for (u32 i = 0; i < list->count; i += 1) {
        LibraryEntry *entry = &list->entries[i];

        debug_log("Registering STD module: %.*s", STR8_FMT(entry->path));

        StringId string_id = local_string_lookup_str8(&driver.local_string_interners[0], entry->path);

        string_id = local_string_get_id(string_id);

        if (i == 0) {
            map->range.start = string_id;
        } else {
            assert(string_id == map->range.start + i);
        }

        if (i == list->count - 1) {
            map->range.end = string_id;
        }

        static thread_local char scratch[PATH_MAX];

        i32 n = snprintf(
            scratch,
            sizeof(scratch),
            "%s/.local/lily/%.*s/module.lily",
            driver.home_directory,
            STR8_FMT(entry->path)
        );

        debug_log("Mapping std module: %.*s", n, scratch);

        char *ptr = arena_alloc(&map->arena, n + 1);

        snprintf(ptr, n + 1, "%.*s", n, scratch);

        str8 path = {
            .ptr = ptr,
            .len = n
        };

        FileId id = file_intern(&ws->file_interner, path);

        map->entries[i].path    = path;
        map->entries[i].file_id = id;

        File *file = workspace_get_file(ws, id);

        file->library = entry->library;
    }

    debug_log("Set Workspace %u standard library", ws->id);
}

FileId standard_library_map_get_module(StandardLibraryMap *map, StringId id) {
    StringId local_id = local_string_get_id(id);

    if (local_id < map->range.start || local_id > map->range.end) {
        return FILE_ID_NONE;
    }

    u32 index = local_id - map->range.start;

    assert(index < map->count);

    return map->entries[index].file_id;
}

/*
 *  ===================================
 * 
 *              New Stuff
 *
 *  ===================================
 */

Workspace *create_workspace(str8 name) {
    if (driver.workspace_count >= driver.workspace_capacity) {
        u64 old_size = sizeof(Workspace *) * driver.workspace_capacity;
        u64 new_size = old_size * 2;

        driver.workspaces = arena_realloc(&driver.workspace_arena, driver.workspaces, old_size, new_size);
        driver.workspace_capacity *= 2;
    }

    WorkspaceId id = driver.workspace_count++;

    Workspace *ws = arena_calloc(&driver.workspace_arena, sizeof(Workspace));

    workspace_init(ws, id, name);

    driver.workspaces[id] = ws;

    return ws;
}

void set_workspace_build_directory(Workspace *ws, const str8 path) {
    ws->options.build_directory = path;
}

void set_workspace_output_directory(Workspace *ws, const str8 path) {
    ws->options.output_directory = path;
}

void set_workspace_output_name(Workspace *ws, const str8 name) {
    ws->options.output_name = name;
}

void set_workspace_optimisation_level(Workspace *ws, const OptimisationLevel level) {
    ws->options.optimisation_level = level;
}

void set_workspace_target_os(Workspace *ws, const TargetOS os) {
    ws->options.target_os = os;
}

void set_workspace_command_line_arguments(Workspace *ws, const str8 *args, const u32 arg_count) {
    workspace_parse_command_line_arguments(ws, args, arg_count);
}

void add_source_file_to_workspace(Workspace *ws, const str8 path) {
    file_intern(&ws->file_interner, path);
}

CliResult workspace_parse_command_line_arguments(Workspace *ws, const str8 *args, const u32 arg_count) {
    LocalStringInterner *interner = &driver.local_string_interners[0];

    const StringId emit_ir_id   = local_string_intern_cstr(interner, "-emit-ir");
    const StringId verify_ir_id = local_string_intern_cstr(interner, "-verify-ir");
    const StringId static_id    = local_string_intern_cstr(interner, "-static");
    const StringId help_id      = local_string_intern_cstr(interner, "-help");
    const StringId version_id   = local_string_intern_cstr(interner, "-version");

    const StringId no_asserts_id = local_string_intern_cstr(interner, "-no-asserts");

    // optimisations
    const StringId O0_id   = local_string_intern_cstr(interner, "-o:none");
    const StringId O1_id   = local_string_intern_cstr(interner, "-o:light");
    const StringId O2_id   = local_string_intern_cstr(interner, "-o:default");
    const StringId O3_id   = local_string_intern_cstr(interner, "-o:aggressive");
    const StringId Os_id   = local_string_intern_cstr(interner, "-o:compact");
    const StringId Oz_id   = local_string_intern_cstr(interner, "-o:tiny");

    CliResult result = CLI_OK;

    bool print_help    = false;
    bool print_version = false;

    for (u32 i = 0; i < arg_count; i += 1) {
        const str8 arg    = args[i];
        const StringId id = local_string_intern_str8(interner, arg);

        if (arg.len < 2) {
            invalid_argument(arg);
            result = CLI_ERROR;
            continue;
        }

        if (arg.ptr[0] == '-') {
            if (id == emit_ir_id) {
                ws->options.flags |= WORKSPACE_FLAG_EMIT_IR;
                continue;
            } else if (id == verify_ir_id) {
                ws->options.flags |= WORKSPACE_FLAG_VERIFY_IR;
                continue;
            } else if (id == no_asserts_id) {
                ws->options.flags |= WORKSPACE_FLAG_NO_ASSERTS;
                continue;
            } else if (id == O0_id) {
                ws->options.optimisation_level = OPT_LEVEL_NONE;
                continue;
            } else if (id == O1_id) {
                if (ws->options.optimisation_level != OPT_LEVEL_NONE) {
                    opt_level_already_set(arg);
                    result = CLI_ERROR;
                    continue;
                }

                ws->options.optimisation_level = OPT_LEVEL_LIGHT;
                continue;
            } else if (id == O2_id) {
                if (ws->options.optimisation_level != OPT_LEVEL_NONE) {
                    opt_level_already_set(arg);
                    result = CLI_ERROR;
                    continue;
                }

                ws->options.optimisation_level = OPT_LEVEL_DEFAULT;
                continue;
            } else if (id == O3_id) {
                if (ws->options.optimisation_level != OPT_LEVEL_NONE) {
                    opt_level_already_set(arg);
                    result = CLI_ERROR;
                    continue;
                }

                ws->options.optimisation_level = OPT_LEVEL_AGGRESSIVE;
                continue;
            } else if (id == Os_id) {
                if (ws->options.optimisation_level != OPT_LEVEL_NONE) {
                    opt_level_already_set(arg);
                    result = CLI_ERROR;
                    continue;
                }

                ws->options.optimisation_level = OPT_LEVEL_COMPACT;
                continue;
            } else if (id == Oz_id) {
                if (ws->options.optimisation_level != OPT_LEVEL_NONE) {
                    opt_level_already_set(arg);
                    result = CLI_ERROR;
                    continue;
                }

                ws->options.optimisation_level = OPT_LEVEL_TINY;
                continue;
            } else if (id == static_id) {
                ws->options.flags |= WORKSPACE_FLAG_STATIC_BUILD;
                continue;
            } else if (id == help_id) {
                if (result != CLI_ERROR) {
                    print_help = true;
                    result     = CLI_EXIT;
                }

                continue;
            } else if (id == version_id) {
                if (result != CLI_ERROR) {
                    print_version = true;
                    result        = CLI_EXIT;
                }

                continue;
            }

            invalid_argument(arg);
            result = CLI_ERROR;
            continue;
        } else {
            if (arg.len < 6) {
                invalid_file(arg);
                result = CLI_ERROR;
                continue;
            }

            const char *extension_ptr = arg.ptr + (arg.len - 5);

            if (strncmp(extension_ptr, ".lily", 5) != 0) {
                invalid_file(arg);
                result = CLI_ERROR;
                continue;
            }

            DispatchArgPath *dispatch_arg = arena_alloc(&driver.scratch_arena, sizeof(DispatchArgPath));

            dispatch_arg->ws   = ws;
            dispatch_arg->path = arg;

            threadpool_add_task(&driver.thread_pool, dispatch_add_source_file_to_workspace, dispatch_arg);
        }
    }

    threadpool_wait(&driver.thread_pool);

    arena_reset(&driver.scratch_arena);

    if (failed_to_intern_file) {
        result = CLI_ERROR;
    }

    if (result != CLI_ERROR) {
        if (print_help) {
            cli_print_help();
        }

        if (print_version) {
            cli_print_version();
        }
    }

    return result;
}

static void dispatch_add_source_file_to_workspace(void *arg) {
    DispatchArgPath *argument = (DispatchArgPath *)arg;

    FileId id = file_intern(&argument->ws->file_interner, argument->path);

    if (id == FILE_ID_NONE) {
        atomic_store(&failed_to_intern_file, true);
    }
}

static void invalid_argument(const str8 arg) {
    diagnostic_add_generic(
        &driver.global_diagnostic_engine,
        DIAG_ERROR,
        "invalid argument '%.*s'",
        STR8_FMT(arg)
    );
}

static void invalid_file(const str8 arg) {
    diagnostic_add_generic(
        &driver.global_diagnostic_engine,
        DIAG_ERROR,
        "invalid lily file '%.*s'",
        STR8_FMT(arg)
    );
}

static void opt_level_already_set(const str8 arg) {
    diagnostic_add_generic(
        &driver.global_diagnostic_engine,
        DIAG_ERROR,
        "sptimisation level is already set! cannot set '%.*s'",
        STR8_FMT(arg)
    );
}

/*
 *  =====================================
 *
 *       Import Graphing (Basic DCE)
 *
 *  =====================================
 */
static void build_imports_from(Workspace *ws, File *file);

static void build_import_graph(Workspace *ws) {
    Symbol *entrypoint = &ws->global_symbol_table.symbols[ws->entry_point_id];

    File *entry_file = ws->file_interner.entries[entrypoint->file_id];

    build_imports_from(ws, entry_file);
}

static void build_imports_from(Workspace *ws, File *file) {
    if (file->is_used) {
        return;
    }

    file->is_used = true;

    for (u32 i = 0; i < file->imports.count; i += 1) {
        File *import = ws->file_interner.entries[file->imports.ids[i]];

        build_imports_from(ws, import);
    }
}
