#ifndef LILY_TYPES_ENTRIES_CONVERSIONS_H
#define LILY_TYPES_ENTRIES_CONVERSIONS_H

#include "ids.h"
#include "types/builtins/types.h"
#include "types/conversions/types.h"
#include "types/table/types.h"

TypeConversion types_implicit_conversion(TypeTable *table, BuiltinTypeIds *builtins, TypeId from, TypeId to);

#endif // !LILY_TYPES_ENTRIES_CONVERSIONS_H
