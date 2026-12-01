// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "render_wire.h"
namespace rypath {
namespace primary_hit_wire {
using Word = render_wire::Word;
enum : Word { function_constant = 45 };
struct Entry {
    Word ray[8];
    Word hit[9];
    Word serial_low, serial_high, owner, valid;
};
static_assert(sizeof(Entry) == 84 && alignof(Entry) == 4, "Primary hit cache scalar ABI");
} // namespace primary_hit_wire
} // namespace rypath
