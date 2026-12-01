// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "../src/primary_hit_wire.h"
namespace rypath_primary_hit {
constant bool use_cache [[function_constant(rypath::primary_hit_wire::function_constant)]];
inline bool enabled() { return is_function_constant_defined(use_cache) ? use_cache : false; }
struct Context {
    device rypath::primary_hit_wire::Entry *entries = nullptr;
    device atomic_uint *counts = nullptr; // eligible, hit, capture, physical primary query
    uint serial_low = 0, serial_high = 0, owner = 0;
    bool read = false;
};
inline void key(ray incoming, thread uint *words) {
    words[0] = as_type<uint>(incoming.origin.x);
    words[1] = as_type<uint>(incoming.origin.y);
    words[2] = as_type<uint>(incoming.origin.z);
    words[3] = as_type<uint>(incoming.direction.x);
    words[4] = as_type<uint>(incoming.direction.y);
    words[5] = as_type<uint>(incoming.direction.z);
    words[6] = as_type<uint>(incoming.min_distance);
    words[7] = as_type<uint>(incoming.max_distance);
}
inline bool lookup(const thread Context &c, ray incoming, thread SurfaceHit &hit) {
    if (!c.read)
        return false;
    atomic_fetch_add_explicit(c.counts, 1u, memory_order_relaxed);
    const auto e = c.entries[c.owner];
    if (e.valid != 1 || e.serial_low != c.serial_low || e.serial_high != c.serial_high ||
        e.owner != c.owner)
        return false;
    uint words[8];
    key(incoming, words);
    for (uint i = 0; i < 8; ++i)
        if (words[i] != e.ray[i])
            return false;
    hit = {intersection_type(e.hit[0]),
           e.hit[1],
           e.hit[2],
           e.hit[3],
           as_type<float>(e.hit[4]),
           float2(as_type<float>(e.hit[5]), as_type<float>(e.hit[6])),
           bool(e.hit[7]),
           e.hit[8]};
    atomic_fetch_add_explicit(c.counts + 1, 1u, memory_order_relaxed);
    return true;
}
inline void store(const thread Context &c, ray incoming, const thread SurfaceHit &hit, bool query) {
    auto e = rypath::primary_hit_wire::Entry{};
    key(incoming, e.ray);
    e.hit[0] = uint(hit.type);
    e.hit[1] = hit.instance_id;
    e.hit[2] = hit.geometry_id;
    e.hit[3] = hit.primitive_id;
    e.hit[4] = as_type<uint>(hit.distance);
    e.hit[5] = as_type<uint>(hit.coordinates.x);
    e.hit[6] = as_type<uint>(hit.coordinates.y);
    e.hit[7] = uint(hit.valid);
    e.hit[8] = hit.primitive_kind;
    e.serial_low = c.serial_low;
    e.serial_high = c.serial_high;
    e.owner = c.owner;
    e.valid = uint(hit.valid);
    c.entries[c.owner] = e;
    atomic_fetch_add_explicit(c.counts + 2, 1u, memory_order_relaxed);
    if (query)
        atomic_fetch_add_explicit(c.counts + 3, 1u, memory_order_relaxed);
}
} // namespace rypath_primary_hit
