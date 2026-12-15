#include "driver/driver.h"
#include "ast/types.h"
#include "codegen/types.h"
#include "diagnostics/diagnostics.h"
#include "diagnostics/types.h"
#include "driver/types.h"
#include "string_interner/local/interner.h"
#include "symbols/table/local/types.h"
#include "threadpool/threadpool.h"
#include "utils/debug.h"
#include "utils/macros.h"
#include "utils/types.h"
#include "utils/wrappers.h"
#include "workspace/types.h"
#include "workspace/workspace.h"

#include <assert.h>
#include <dirent.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define STDLIB_DIR ".local/lily/std"
#define LIBC_DIR ".local/lily/libc"

#define FLAG_CMP(arg, flag) (strncmp((arg), (flag), sizeof((flag)) - 1) == 0)

static char standard_library_path[PATH_MAX] = {0};
static char libc_library_path[PATH_MAX]     = {0};

/*
 *
 * simply used for dispatching threads
 *
 */
typedef struct {
    Workspace *ws;
    str8 path;
} DispatchFileArg;

static void standard_library_list_init(Driver *driver);

void driver_init(Driver *driver, const char *home) {
    assert(driver != null);

    /*
     *
     * Scratch arena, used for temporary allocations to avoid small lily_alloc/free calls
     *
     */
    arena_init(&driver->scratch_arena, ARENA_KB(2), ALIGN_DEFAULT);

    /*
     *
     *
     * Home directory & standard library directory
     *
     */
    driver->home_directory = home;

    diagnostic_engine_init(&driver->global_diagnostic_engine);

    snprintf(standard_library_path, sizeof(standard_library_path), "%s/%s", home, STDLIB_DIR);

    driver->standard_library_directory = standard_library_path;

    snprintf(libc_library_path, sizeof(libc_library_path), "%s/%s", home, LIBC_DIR);

    driver->libc_library_directory = libc_library_path;

    standard_library_list_init(driver);

    /*
    *
    * Threadpool
    *
    */
    i32 thread_count = sysconf(_SC_NPROCESSORS_ONLN);

    if (thread_count <= 0) {
        thread_count = 1; // default to 1 thread if sysconf fails
    }

    if (thread_count > U8_MAX) {
        thread_count = U8_MAX;
    }

    debug_log("Creating %d threads", thread_count);

    /*
     *
     * for each thread there exists a diagnostic engine attached to said thread
     *
     */
    driver->local_diagnostic_engines      = lily_alloc(sizeof(DiagnosticEngine) * thread_count);
    driver->local_diagnostic_engine_count = thread_count;

    for (u8 i = 0; i < thread_count; i += 1) {
        diagnostic_engine_init(&driver->local_diagnostic_engines[i]);
    }

    /*
     *
     * for each thread there exists a codegen context attached to said thread
     *
     */
    driver->codegen_contexts      = lily_aligned_alloc(alignof(CodegenCtx), sizeof(CodegenCtx) * thread_count);
    driver->codegen_context_count = thread_count;

    /*
     *
     * for each thread there exists a string interner attached to said thread
     *
     */
    driver->local_string_interners      = lily_alloc(sizeof(LocalStringInterner) * thread_count);
    driver->local_string_interner_count = thread_count;

    for (u8 i = 0; i < thread_count; i += 1) {
        local_string_interner_init(&driver->local_string_interners[i], i);
    }

    /*
     *
     * for each thread there exists a symbol table attached to said thread
     *
     */
    driver->local_symbol_tables      = lily_aligned_alloc(alignof(LocalSymbolTable), sizeof(LocalSymbolTable) * thread_count);
    driver->local_symbol_table_count = thread_count;

    /*
     *
     * this function can assert, it also assigns the corresponding string interner 
     * to each thread, for example Thread 0 gets driver.local_string_interners[0] 
     *
     */
    threadpool_init(driver, thread_count);

    /*
    *
    * Workspaces
    *
    */
    arena_init(&driver->workspace_arena, ARENA_KB(1), ALIGN_DEFAULT);

    // array of pointers because files can spawn new workspaces, lifetimes will be headache with threading
    // if it was an array of structs as opposed to an array of pointers i think
    driver->workspaces         = arena_calloc(&driver->workspace_arena, sizeof(Workspace *) * 8);
    driver->workspace_count    = 0;
    driver->workspace_capacity = 8;

    driver->default_workspace = create_workspace(STR8_FROM_CSTR("Program"));
}

void driver_destroy(Driver *driver) {
    /*
     *
     * Just in case.
     *
     */
    threadpool_wait(&driver->thread_pool);

    threadpool_destroy(&driver->thread_pool);

    lily_free(driver->codegen_contexts);

    /*
     *
     * diagnostics
     *
     */
    for (u8 i = 0; i < driver->local_diagnostic_engine_count; i += 1) {
        diagnostic_engine_destroy(&driver->local_diagnostic_engines[i]);
    }

    lily_free(driver->local_diagnostic_engines);

    diagnostic_engine_destroy(&driver->global_diagnostic_engine);

    /*
     *
     * local string interners
     *
     */
    for (u8 i = 0; i < driver->local_string_interner_count; i += 1) {
        local_string_interner_destroy(&driver->local_string_interners[i]);
    }

    lily_free(driver->local_string_interners);

    /*
     *
     * workspaces, first free the workspaces then the array holding them
     *
     */
    for (u32 i = 0; i < driver->workspace_count; i++) {
        workspace_destroy(driver->workspaces[i]);
    }

    arena_destroy(&driver->workspace_arena);

    arena_destroy(&driver->scratch_arena);

    arena_destroy(&driver->standard_library_path_list.arena);
}

/*
 *
 * Standard Library Path Mapping
 *
 */
static void standard_library_list_init(Driver *driver) {
    StandardLibraryList *list = &driver->standard_library_path_list;

    constexpr u32 init_kb       = 1;
    constexpr u32 init_capacity = ARENA_KB(init_kb) / sizeof(str8);

    arena_init(&list->arena, ARENA_KB(init_kb), ALIGN_DEFAULT);

    list->paths    = arena_calloc(&list->arena, init_capacity * sizeof(str8));
    list->count    = 0;
    list->capacity = init_capacity;

    DIR *directory = opendir(driver->standard_library_directory);

    if (!directory) {
        diagnostic_add_generic(
            &driver->global_diagnostic_engine,
            DIAG_ERROR,
            "unable to load standard library!\nPath: %s",
            driver->standard_library_directory
        );

        return;
    }

    struct dirent *entry = null;

    while ((entry = readdir(directory)) != null) {
        if (entry->d_type != DT_DIR)
            continue;

        if (strcmp(entry->d_name, ".") == 0)
            continue;
        if (strcmp(entry->d_name, "..") == 0)
            continue;

        const usize size = strlen(entry->d_name) + sizeof("std/");

        char *name = arena_alloc(&list->arena, size);

        i32 length = snprintf(name, size, "std/%s", entry->d_name);

        str8 path = {
            .ptr = name,
            .len = length,
        };

        if (UNLIKELY(list->count >= list->capacity)) {
            u64 old_size = list->capacity * sizeof(str8);
            u64 new_size = old_size * 2;

            list->paths = arena_realloc(&list->arena, list->paths, old_size, new_size);
            list->capacity *= 2;
        }

        list->paths[list->count++] = path;
    }

    closedir(directory);

    directory = opendir(driver->libc_library_directory);

    if (!directory) {
        diagnostic_add_generic(
            &driver->global_diagnostic_engine,
            DIAG_ERROR,
            "unable to load libc library!\nPath: %s",
            driver->libc_library_directory
        );

        return;
    }

    entry = null;

    while ((entry = readdir(directory)) != null) {
        str8 path = {0};

        if (entry->d_type == DT_REG) {
            if (strcmp(entry->d_name, "module.lily") != 0) {
                continue;
            }

            const usize size = sizeof("libc");

            char *name = arena_alloc(&list->arena, size);

            i32 length = snprintf(name, size, "libc");

            path = (str8) {
                .ptr = name,
                .len = length,
            };
        } else {
            if (entry->d_type != DT_DIR) {
                continue;
            }

            if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
                continue;
            }

            const usize size = strlen(entry->d_name) + sizeof("libc/");

            char *name = arena_alloc(&list->arena, size);

            i32 length = snprintf(name, size, "libc/%s", entry->d_name);

            path = (str8) {
                .ptr = name,
                .len = length,
            };
        }

        if (UNLIKELY(list->count >= list->capacity)) {
            u64 old_size = list->capacity * sizeof(str8);
            u64 new_size = old_size * 2;

            list->paths = arena_realloc(&list->arena, list->paths, old_size, new_size);
            list->capacity *= 2;
        }

        list->paths[list->count++] = path;
    }

    closedir(directory);
}
