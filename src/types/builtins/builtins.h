#ifndef LILY_TYPES_BUILTINS_H
#define LILY_TYPES_BUILTINS_H

#include "workspace/types.h"

void type_table_register_builtin_types(Workspace *ws);
void builtin_scopes_init(Workspace *ws);

#endif // !LILY_TYPES_BUILTINS_H
