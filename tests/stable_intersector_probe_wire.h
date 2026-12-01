// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#ifndef __METAL_VERSION__
#include <cstdint>
#endif
namespace stable_intersector_probe {
#ifdef __METAL_VERSION__
using Word = uint;
#else
using Word = std::uint32_t;
#endif
struct Hit {
    Word type, instance, geometry, primitive, distance, u, v, valid, primitive_kind;
};
struct Pair {
    Hit query, callback, unpruned;
    Word calls, equal_offers, equal_replacements, watch_seen, watch_distance;
};
static_assert(sizeof(Hit) == 36 && sizeof(Pair) == 128, "Closest probe wire layout");
} // namespace stable_intersector_probe
