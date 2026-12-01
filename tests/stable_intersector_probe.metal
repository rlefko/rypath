// SPDX-License-Identifier: GPL-3.0-only
// Isolated experiment: never linked into the renderer library.
#include "stable_intersector.h"
#include "stable_intersector_probe_wire.h"
using namespace metal;
using namespace metal::raytracing;
inline stable_intersector_probe::Hit pack(SurfaceHit h) {
    return {uint(h.type),
            h.instance_id,
            h.geometry_id,
            h.primitive_id,
            as_type<uint>(h.distance),
            as_type<uint>(h.coordinates.x),
            as_type<uint>(h.coordinates.y),
            uint(h.valid),
            h.primitive_kind};
}
kernel void rypath_stable_intersector_probe(
    instance_acceleration_structure scene [[buffer(0)]],
    const device rypath::geometry_wire::Ray *rays [[buffer(1)]],
    device stable_intersector_probe::Pair *out [[buffer(2)]], constant uint &count [[buffer(3)]],
    MixedIntersectionTable table [[buffer(4)]], uint lane [[thread_position_in_grid]]) {
    if (lane >= count)
        return;
    const auto r = rays[lane];
    const ray incoming(float3(r.origin[0], r.origin[1], r.origin[2]),
                       float3(r.direction[0], r.direction[1], r.direction[2]), r.t_min, r.t_max);
    rypath_intersection_detail::AcceptAll accept;
    const auto query =
        trace_validated_surface(incoming, scene, rypath::geometry_wire::all_visible, accept);
    StablePayload payload{
        {intersection_type::none, 0xffffffffu, 0xffffffffu, 0xffffffffu, 0, float2(0), true}};
    payload.watch_primitive = query.primitive_id;
    StablePayload unpruned = payload;
    unpruned.reject_all = true;
    if (!query.valid) {
        payload.best = rypath_intersection_detail::invalid_hit();
        unpruned.best = payload.best;
    } else {
        MixedIntersector trace;
        trace.force_opacity(forced_opacity::non_opaque);
        trace.set_triangle_cull_mode(triangle_cull_mode::none);
        trace.accept_any_intersection(false);
        trace.intersect(incoming, scene, rypath::geometry_wire::all_visible, table, payload);
        trace.intersect(incoming, scene, rypath::geometry_wire::all_visible, table, unpruned);
    }
    out[lane] = {pack(query),        pack(payload.best),    pack(unpruned.best),
                 payload.calls,      payload.equal_offers,  payload.equal_replacements,
                 payload.watch_seen, payload.watch_distance};
}
