#ifndef LILY_UTILS_WRAPPERS_H
#define LILY_UTILS_WRAPPERS_H

#include "utils/types.h"

/*
 *
 * malloc() wrapper that causes a failure should malloc() fail
 *
 */
void *lily_alloc(usize size);

/*
 *
 * aligned_alloc() wrapper that causes a failure should aligned_alloc() fail
 *
 */
void *lily_aligned_alloc(usize alignment, usize size);

/*
 *
 * realloc that produces an aligned allocation, will cause failure if allocations fail
 *
 */
void *lily_aligned_realloc(void *ptr, usize alignment, usize old_size, usize new_size);

/*
 *
 * realloc() wrapper that causes a failure should realloc() fail
 *
 */
void *lily_realloc(void *ptr, usize size);

/*
 *
 * calloc() wrapper that causes a failure should calloc() fail
 *
 */
void *lily_calloc(usize number_of_members, usize size_of_member);

/*
 *
 * free() wrapper, checks if the ptr is null
 *
 */
void lily_free(void *ptr);

#endif // !LILY_UTILS_WRAPPERS_H
