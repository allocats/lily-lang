#ifndef LILY_WORKSPACE_H
#define LILY_WORKSPACE_H

#include "cli/types.h"
#include "ids.h"
#include "workspace/types.h"

void workspace_init(Workspace *ws, WorkspaceId id, const str8 name);
void workspace_destroy(Workspace *ws);

void compile_workspace(Workspace *ws);

void workspace_dispatch_lex_and_parse_file(void *arg);

FileId standard_library_map_get_module(StandardLibraryMap *map, StringId id);

File *workspace_get_file(Workspace *ws, FileId id);

Workspace *create_workspace(str8 name);

void set_workspace_build_directory(Workspace *ws, const str8 path);
void set_workspace_output_directory(Workspace *ws, const str8 path);
void set_workspace_output_name(Workspace *ws, const str8 name);
void set_workspace_optimisation_level(Workspace *ws, const OptimisationLevel level);
void set_workspace_target_os(Workspace *ws, const TargetOS os);
void set_workspace_command_line_arguments(Workspace *ws, const str8 *args, const u32 arg_count);
void add_source_file_to_workspace(Workspace *ws, const str8 path);

CliResult workspace_parse_command_line_arguments(Workspace *ws, const str8 *args, const u32 arg_count);

#endif // !LILY_WORKSPACE_H
