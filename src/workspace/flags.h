#ifndef LILY_WORKSPACE_FLAGS_H
#define LILY_WORKSPACE_FLAGS_H

#include "utils/types.h"

static constexpr u64 WORKSPACE_FLAG_NONE         = (0 << 0);
static constexpr u64 WORKSPACE_FLAG_EMIT_IR      = (1 << 0);
static constexpr u64 WORKSPACE_FLAG_RELEASE_MODE = (1 << 1);
static constexpr u64 WORKSPACE_FLAG_VERIFY_IR    = (1 << 2);
static constexpr u64 WORKSPACE_FLAG_STATIC_BUILD = (1 << 3);
static constexpr u64 WORKSPACE_FLAG_NO_OUTPUT    = (1 << 4);

#endif // !LILY_WORKSPACE_FLAGS_H
