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

    arena_reset(&driver.scratch_arena);

    char threads_arg[32];

    snprintf(threads_arg, sizeof(threads_arg), "-Wl,--threads=%u", driver.thread_pool.thread_count);

    char output_path[PATH_MAX];

    snprintf(
        output_path,
        sizeof(output_path),
        "%.*s%.*s",
        STR8_FMT(ws->options.output_directory),
        STR8_FMT(ws->options.output_name)
    );

    char *flags[] = {
        "cc",
        "-fuse-ld=lld",
        threads_arg,
        "-ffunction-sections",
        "-fdata-sections",
        "-Wl,--gc-sections",
        "-Wl,-z,now",
        "-Wl,-z,relro",
    };

    u32 flag_count = sizeof(flags) / sizeof(flags[0]);

    // +4 for '-static', '-o', 'output/path' and the null terminator
    u32 capacity = flag_count + ws->object_path_count + 4;

    char **args  = arena_alloc(&driver.scratch_arena, capacity * sizeof(char *));

    u32 arg_count = 0;

    for (u32 i = 0; i < flag_count; i++) {
        args[arg_count++] = flags[i];
    }

    if (ws->options.flags & WORKSPACE_FLAG_STATIC_BUILD) {
        args[arg_count++] = "-static";
    }

    for (u32 i = 0; i < ws->object_path_count; i++) {
        str8 path = ws->object_paths[i];

        if (!path.ptr || path.len == 0) {
            continue;
        }

        args[arg_count++] = path.ptr;
    }

    args[arg_count++] = "-o";
    args[arg_count++] = output_path;
    args[arg_count]   = null;

    return run_command("cc", args);
}
