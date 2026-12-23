#ifndef LILY_WORKSPACE_TYPES_H
#define LILY_WORKSPACE_TYPES_H

#include "files/types.h"
#include "ids.h"
#include "interpreter/types.h"
#include "string_interner/global/types.h"
#include "symbols/table/global/types.h"
#include "types/builtins/types.h"
#include "types/table/types.h"
#include "utils/timer.h"
#include "utils/types.h"

typedef struct {
    str8 path;
    FileId file_id;
} StandardLibraryEntry;

/*
 *
 * maps StringId -> path to that module
 *
 * Example:
 *   intern("std/io") -> /home/angel/.local/lily/std/io/module.lily
 *
 */
typedef struct {
    Arena arena;

    /*
     *
     *  indexing by StringId - range.start
     *
     */
    StandardLibraryEntry *entries;
    u32 count;

    /*
     *
     * range.start = lowest StringId
     * range.end = highest StringId
     *
     */
    SpanU32 range;
} StandardLibraryMap;

/*
 *
 * TODO: need to make this configurable and actually impact things!
 *
 */
typedef enum {
    OS_LINUX,
    OS_WINDOWS,
} TargetOS;

typedef enum {
    ARCH_AMD64,
} TargetArchitecture;

typedef enum {
    OPT_LEVEL_NONE = 0,
    OPT_LEVEL_LIGHT,
    OPT_LEVEL_DEFAULT,
    OPT_LEVEL_AGGRESSIVE,
    OPT_LEVEL_COMPACT,
    OPT_LEVEL_TINY,
} OptimisationLevel;

/*
 *  ====================================
 *
 *             Build Options
 *
 *  ====================================
 */

typedef struct {
    u64 flags;

    OptimisationLevel optimisation_level;

    TargetOS           target_os;
    TargetArchitecture target_arch;

    str8 build_directory;

    str8 output_directory;
    str8 output_name;
} WorkspaceBuildOptions;

/*
 *  ==================================
 *
 *              Workspace
 *
 *  ==================================
 */

typedef struct {
    WorkspaceId id;

    /*
     *
     * The name of the workspace i.e. "Lily Program <3"
     * This is set through create_workspace();
     * 
     */
    str8 name;

    /*
     *
     * Build options, these are going to be exposed by the compiler into the language
     * allowing users to use compile time code execution to be a build system
     *
     */
    WorkspaceBuildOptions options;

    /*
     *
     * The string interner for AFTER parsing, once all files are parsed the thread local 
     * interners are merged into one single `GlobalStringInterner`
     *
     */
    GlobalStringInterner global_string_interner;

    /*
     *
     * A map that maps string ids of `std/io` to actual `FileId`'s
     *
     */
    StandardLibraryMap standard_library_map;

    /*
     *
     * Interner for registered files, includes stdlib and any discovered files through `#include` and `#import`
     *
     */
    FileInterner file_interner;

    /*
     *
     * Flat array of the paths to the object files
     *
     */
    str8 *object_paths;
    u32 object_path_count;

    /*
     *
     * The symbol table for AFTER the first pass, the first pass register all the top level symbols for each file in j
     * parallel into an array of `LocalSymbolTable`, afterwards a merge pass merges all the local symbols and 
     * resolves imports into one single global symbol table
     *
     */
    GlobalSymbolTable global_symbol_table;

    /*
     *
     * Type table
     *
     */
    TypeTable type_table;

    /*
     *
     * NOTE: this might be removed or moved
     *
     * Builtin types and their scopes 
     *
     */
    BuiltinTypeIds builtin_types;
    BuiltinScopeIds builtin_scopes;

    /*
     *
     * looks for `main` function, there is a rule that states 
     * `main` cannot contain arguments nor a return type
     *
     */
    SymbolId entry_point_id;

    /*
     *
     * Type table symbol id to be emitted for reflection
     *
     */
    SymbolId type_table_id;

    /*
     *
     * Compile time interpreter for code execution and const evaluation
     *
     */
    Interpreter interpreter;

    /*
     *
     * Timers for compiler stats
     *
     */
    Timer frontend_timer;
    Timer backend_timer;
    Timer linker_timer;
} Workspace;

#endif // !LILY_WORKSPACE_TYPES_H
