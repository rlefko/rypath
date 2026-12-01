// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "../shaders/intersection.h"
using namespace metal;
using namespace metal::raytracing;
struct StablePayload {
    SurfaceHit best;
    uint calls = 0, equal_offers = 0, equal_replacements = 0;
    uint watch_primitive = 0xffffffffu, watch_seen = 0, watch_distance = 0;
    bool reject_all = false;
};
[[intersection(triangle, triangle_data, instancing, world_space_data)]]
bool rypath_stable_triangle(float distance [[distance]], float2 uv [[barycentric_coord]],
                            uint instance [[instance_id]], uint geometry [[geometry_id]],
                            uint primitive [[primitive_id]],
                            ray_data StablePayload &payload [[payload]]) {
    ++payload.calls;
    if (primitive == payload.watch_primitive) {
        ++payload.watch_seen;
        payload.watch_distance = as_type<uint>(distance);
    }
    if (payload.best.type != intersection_type::none && distance == payload.best.distance)
        ++payload.equal_offers;
    // Store the complete surface in the outer payload. Hardware's final selected
    // triangle cannot overwrite the stable selection at an equal-distance tie.
    const SurfaceHit best = payload.best;
    const bool accept = payload.best.type == intersection_type::none ||
                        distance < payload.best.distance ||
                        (distance == payload.best.distance &&
                         rypath_intersection_detail::earlier(instance, geometry, primitive, best));
    if (accept && payload.best.type != intersection_type::none && distance == payload.best.distance)
        ++payload.equal_replacements;
    if (accept)
        payload.best = {
            intersection_type::triangle,    instance, geometry, primitive, distance, uv, true,
            rypath::geometry_wire::triangle};
    return accept && !payload.reject_all;
}
