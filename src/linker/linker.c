#include "cmd/cmd.h"
#include "driver/types.h"
#include "utils/macros.h"
#include "utils/types.h"
#include "workspace/flags.h"
#include "workspace/types.h"

#include <linux/limits.h>
#include <stdio.h>

extern char **environ;

extern Driver driver;

i32 linker_run(Workspace *ws) {
    assert(!(ws->options.flags & WORKSPACE_FLAG_NO_OUTPUT));

    u32 file_count = ws->file_interner.count;

    arena_reset(&driver.scratch_arena);

    char threads_arg[32];

    snprintf(threads_arg, sizeof(threads_arg), "-Wl,--threads=%u", driver.thread_pool.thread_count);

    char output_path[PATH_MAX];

    if (ws->options.output_directory.len != 0) {
        snprintf(
            output_path,
            sizeof(output_path),
            "%.*s%.*s",
            STR8_FMT(ws->options.output_directory),
            STR8_FMT(ws->options.output_name)
        );
    } else {
        snprintf(
            output_path,
            sizeof(output_path),
            "%.*s",
            STR8_FMT(ws->options.output_name)
        );
    }

    char **args   = arena_alloc(&driver.scratch_arena, (file_count + 16) * sizeof(char *));
    u32 arg_count = 0;

    args[arg_count++] = "cc";

    if (ws->options.flags & WORKSPACE_FLAG_STATIC_BUILD) {
        args[arg_count++] = "-static";
    }

    args[arg_count++] = "-fuse-ld=lld";
    args[arg_count++] = threads_arg;
    args[arg_count++] = "-ffunction-sections";
    args[arg_count++] = "-fdata-sections";
    args[arg_count++] = "-Wl,--gc-sections";
    args[arg_count++] = "-Wl,-z,now";
    args[arg_count++] = "-Wl,-z,relro";

    for (u32 i = 0; i < ws->object_path_count; i++) {
        str8 path = ws->object_paths[i];

        args[arg_count++] = path.ptr;
    }

    args[arg_count++] = "-o";
    args[arg_count++] = output_path;

    args[arg_count] = null;

    return run_command("cc", args);
}
