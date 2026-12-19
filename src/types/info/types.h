#ifndef LILY_TYPES_INFO_TYPES_H
#define LILY_TYPES_INFO_TYPES_H

#include "ids.h"
#include "utils/types.h"
#include <assert.h>

typedef enum {
    TYPE_INFO_KIND_INTEGER = 0,
    TYPE_INFO_KIND_FLOATING,
    TYPE_INFO_KIND_BOOL,
    TYPE_INFO_KIND_VOID,

    TYPE_INFO_KIND_ARRAY,
    TYPE_INFO_KIND_POINTER,
    TYPE_INFO_KIND_SLICE,
} TypeInfoKind;

typedef struct { 
    str8 name;

    u32 size;
    u32 alignment;

    TypeInfoKind kind;

    union {
        struct {
            bool is_signed;
        } integer; 

        struct {} floating; 
        struct {} boolean; 

        struct {
            TypeId pointee;
        } pointer;

        struct {
            TypeId element;
        } array;

        struct {
            TypeId element;
        } slice;
    } variant;
} __attribute__((aligned(32))) TypeInfo;

static_assert(32 == sizeof(TypeInfo));

#endif // !LILY_TYPES_INFO_TYPES_H
