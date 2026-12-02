// SPDX-License-Identifier: GPL-3.0-only
// Shared fixed packet shade body; intentionally unguarded and included in kernels.
#if !defined(RYPATH_PACKET_SHADE_SEPARATED) || !defined(RYPATH_PACKET_SHADE_EVENTS) ||             \
    !defined(RYPATH_PACKET_SHADE_PRETRACED)
#error "Select the fixed packet shade policy before including this body"
#endif
#ifndef RYPATH_PACKET_SHADE_HERO
if (rypath_bdpt::hero_enabled(p)) {
#define RYPATH_PACKET_SHADE_HERO 1
#include "packet_shade_body.inc"
#undef RYPATH_PACKET_SHADE_HERO
} else {
#define RYPATH_PACKET_SHADE_HERO 0
#include "packet_shade_body.inc"
#undef RYPATH_PACKET_SHADE_HERO
}
#else
uint slot;
if (!wavefront_shade_slot(a, lane, slot))
    return;
#if RYPATH_PACKET_SHADE_HERO && !RYPATH_PACKET_SHADE_SEPARATED
if (wavefront_enhanced() &&
    !wavefront_selective_pt(
        a, reinterpret_cast<device rypath_enhanced_runtime::State *>(a.contribution_state)[slot]
               .pixel) &&
    wavefront_complete_null(a, slot))
    return;
#endif
#if RYPATH_PACKET_SHADE_HERO && RYPATH_PACKET_SHADE_SEPARATED
auto state = wavefront_load_hero_separated(a, slot);
#elif defined(RYPATH_PACKET_SHADE_DIFFUSE)
auto state = wavefront_load_hero_layout<false, rypath_bdpt::DiffuseWalk>(a, slot);
#elif RYPATH_PACKET_SHADE_HERO
auto state = wavefront_load_hero_packed(a, slot);
#elif RYPATH_PACKET_SHADE_SEPARATED
auto state = wavefront_load_packet_separated(a, slot);
#else
auto state = wavefront_load_packet(a, slot);
#endif
#if defined(RYPATH_PACKET_SHADE_DIRECT_RESIDUAL)
if (!a.config->compact_direct_residual || wavefront_selective_pt(a, state.sample.pixel) ||
    a.contribution_evaluation[state.sample.pixel].requested_slot !=
        rypath_enhanced_path::fresh_slot ||
    state.count < 3u)
    return;
#elif RYPATH_PACKET_SHADE_HERO && !RYPATH_PACKET_SHADE_SEPARATED
if (rypath_enhanced_runtime::compact_direct_enabled(a.config->compact_direct_residual) &&
    !wavefront_selective_pt(a, state.sample.pixel) &&
    a.contribution_evaluation[state.sample.pixel].requested_slot ==
        rypath_enhanced_path::fresh_slot &&
    state.count >= 3u)
    return;
#endif
// Keep the opt-in capability in every actual packed shade entry, including
// all-diffuse specializations. A constant supplied to an unrelated/old entry
// must never be reported as an admitted transport policy.
if (rypath_packet_layered::shared_diffuse_enabled() && !rypath_bdpt::hero_enabled(p)) {
    wavefront_fail(a, wf::invalid_config);
    return;
}
uint owner = state.sample.pixel;
uint evaluation_pixel = state.sample.pixel;
#if RYPATH_PACKET_SHADE_HERO && !RYPATH_PACKET_SHADE_SEPARATED
if (wavefront_enhanced()) {
    owner =
        reinterpret_cast<device rypath_enhanced_runtime::State *>(a.contribution_state)[slot].pixel;
    if (!wavefront_evaluation_pixel(a, owner, evaluation_pixel) ||
        state.sample.pixel != evaluation_pixel) {
        wavefront_fail(a, wf::invalid_sample);
        return;
    }
}
#endif
const GraphResources graph{
    graph_nodes,
    graph_knots,
    &graph_p,
    {image_textures, image_levels, image_texels, image_transfer, image_spectra, &texture_p}};
const ray incoming(state.ray_origin, state.ray_direction, state.ray_min_distance,
                   state.ray_max_distance);
SurfaceAlpha alpha{
    materials,     material_data, instances,      positions,        triangles,          patches,
    normals,       texture_uvs,   texture_frames, surface_vertices, surface_transforms, &p,
    &state.sample, graph,         incoming};
const rypath_image_light::Images light_images{image_textures, image_levels,  image_texels,
                                              image_transfer, image_spectra, illuminant,
                                              &texture_p};
rypath_bdpt::Resources resources{
    alpha,           knots,        emissions, emitters, environment,
    environment_cdf, light_images, &tables,   scene,    intersection_table};
if (rypath_primary_hit::enabled() && (alpha_enabled || native_triangle_hint_mode != 0u)) {
    wavefront_fail(a, wf::invalid_config);
    return;
}
if (rypath_primary_hit::enabled() && (a.config->primary_hit_enabled || a.config->primary_hit_step) && state.count == 1u && state.crossings == 0u) {
    bool wavelength = false;
    if (a.config->primary_hit_step) {
        const rypath_mutation::MutationIdentity identity{owner, a.config->contribution_serial_low,
                                                         a.config->contribution_serial_high,
                                                         p.seed_low, p.seed_high};
        const auto entropy = rypath_mutation::decision_words(
            identity, a.config->primary_hit_step - 1u, rypath_mutation::Entropy::proposal);
        if (entropy.status != rypath_mutation::Status::ok) {
            wavefront_fail(a, wf::invalid_sample);
            return;
        }
        wavelength = (entropy.value.x & 3u) == uint(rypath_mutation::Block::wavelength) ||
                     (a.config->primary_hit_policy && (entropy.value.x & 0x80000000u));
    }
    resources.primary_cache = {a.primary_hits,
                               a.counters->primary_hit_counts,
                               a.config->contribution_serial_low,
                               a.config->contribution_serial_high,
                               owner,
                               wavelength,
                               a.config->primary_hit_enabled != 0};
}
rypath_replay::ReplayState replay{};
if (a.config->replay_enabled) {
    if (owner >= a.config->pixel_count) {
        wavefront_fail(a, wf::invalid_sample);
        return;
    }
    replay = a.replay_input[owner];
    if (!rypath_replay::valid(replay)) {
        wavefront_fail(a, wf::invalid_sample);
        return;
    }
}
#if RYPATH_PACKET_SHADE_PRETRACED
const auto traced = a.packet_hit[slot];
const bool needs_hit = wavefront_packet_event_needs_hit(state.complete, state.count, state.beta,
                                                        incoming, p.max_depth + 2);
if (!rypath_packet_event::ready_valid(needs_hit, traced.ready)) {
    wavefront_fail(a, wf::invalid_sample);
    return;
}
rypath_bdpt::packet_pt_step_pretraced(resources, state,
                                      a.config->replay_enabled ? &replay : nullptr, traced.hit);
#elif defined(RYPATH_PACKET_SHADE_DIRECT_FRESH)
if (a.contribution_evaluation[owner].requested_slot != rypath_enhanced_path::fresh_slot) {
    wavefront_fail(a, wf::invalid_sample);
    return;
}
if (wavefront_selective_pt(a, owner)) {
    // Inactive owners retain the complete ordinary sum and ordinary RNG law.
    rypath_bdpt::packet_pt_step(resources, state, nullptr);
} else if (state.count < 3u) {
    auto collected =
        reinterpret_cast<device rypath_direct_fresh::State *>(a.contribution_state)[slot];
    rypath_direct_fresh_runtime::Sink sink{
        collected, a.cie, p, *a.config, owner, a.enhanced_records, a.enhanced_evaluation};
    rypath_bdpt::packet_pt_step_direct_fresh(resources, state, &replay, sink);
    if (collected.failed) {
        wavefront_fail(a, wf::invalid_sample);
        return;
    }
    if (state.count >= 3u || state.complete) {
        float3 direct;
        rypath::contribution_wire::Evaluation evaluated;
        if (!sink.finish(direct, evaluated)) {
            wavefront_fail(a, wf::invalid_sample);
            return;
        }
        a.contribution_evaluation[owner] = evaluated;
        a.raw_xyz[owner] = {direct.x, direct.y, direct.z};
    }
    reinterpret_cast<device rypath_direct_fresh::State *>(a.contribution_state)[slot] = collected;
} else {
    rypath_bdpt::packet_pt_step(resources, state, &replay);
}
#elif RYPATH_PACKET_SHADE_EVENTS == 1
#if RYPATH_PACKET_SHADE_HERO && !RYPATH_PACKET_SHADE_SEPARATED
if (wavefront_enhanced() && !wavefront_selective_pt(a, owner)) {
    auto enhanced =
        reinterpret_cast<device rypath_enhanced_runtime::State *>(a.contribution_state)[slot];
    // A wrong host role must fail visibly rather than reinterpret an owner.
    const uint role = rypath_enhanced_runtime::shade_role();
    if (role > 2u || (role != 0u &&
        (enhanced.requested_slot == rypath_enhanced_path::fresh_slot) != (role == 1u))) {
        wavefront_fail(a, wf::invalid_sample);
        return;
    }
    rypath_enhanced_runtime::Sink sink{enhanced,
                                       a.cie,
                                       p,
                                       *a.config,
                                       owner,
                                       a.enhanced_records,
                                       a.enhanced_evaluation,
                                       a.enhanced_suffix,
                                       a.counters,
                                       a.direct_residual};
    rypath_bdpt::packet_pt_step_enhanced(resources, state, &replay, sink);
    if (rypath_enhanced_runtime::compact_direct_enabled(a.config->compact_direct_residual) &&
        sink.fresh() && !state.complete && state.count >= 3u) {
        const float survival = enhanced.discovery.probability;
        if (!(survival > 0 && survival <= 1) || !sink.close_direct_domain()) {
            wavefront_fail(a, wf::invalid_sample);
            return;
        }
        // Past discovery has already decided survival; compensate once at the
        // handoff. Later roulette uses ordinary hero PT with its actual PDFs.
        for (uint k = 0; k < 4; ++k) {
            const auto compensated = rypath_direct_split::compensate(state.beta[k], survival);
            if (compensated.status != rypath_enhanced_path::Status::ok) {
                wavefront_fail(a, wf::invalid_sample);
                return;
            }
            state.beta[k] = compensated.value;
        }
        float3 direct;
        rypath::contribution_wire::Evaluation evaluated;
        const auto request = a.contribution_evaluation[owner];
        if (!sink.finish(request, direct, evaluated)) {
            wavefront_fail(a, wf::invalid_sample);
            return;
        }
        // This is a private leaf receipt, not completion or history publication.
        // The residual kernel alone claims the full fresh trajectory's done bit.
        a.contribution_evaluation[owner] = evaluated;
        a.raw_xyz[owner] = {direct.x, direct.y, direct.z};
    }
    reinterpret_cast<device rypath_enhanced_runtime::State *>(a.contribution_state)[slot] =
        enhanced;
    if (enhanced.failed) {
        wavefront_fail(a, wf::invalid_sample);
        return;
    }
} else if (wavefront_contribution() && !wavefront_selective_pt(a, owner)) {
    auto contribution =
        reinterpret_cast<device rypath_contribution_runtime::State *>(a.contribution_state)[slot];
    rypath_contribution_runtime::Sink sink{contribution, a.cie, p, *a.config, state.sample.pixel};
    rypath_bdpt::packet_pt_step_contribution(resources, state, &replay, sink);
    reinterpret_cast<device rypath_contribution_runtime::State *>(a.contribution_state)[slot] =
        contribution;
    if (contribution.failed) {
        wavefront_fail(a, wf::invalid_sample);
        return;
    }
} else
#endif
    rypath_bdpt::packet_pt_step(resources, state,
                                a.config->replay_enabled && !wavefront_selective_pt(a, owner)
                                    ? &replay
                                    : nullptr);
#else
#pragma unroll
for (uint event = 0; event < RYPATH_PACKET_SHADE_EVENTS && !state.complete; ++event)
    rypath_bdpt::packet_pt_step(resources, state,
                                a.config->replay_enabled && !wavefront_selective_pt(a, owner)
                                    ? &replay
                                    : nullptr);
#endif
#if RYPATH_PACKET_SHADE_SEPARATED
wavefront_store_packet_separated(a, slot, state);
#elif RYPATH_PACKET_SHADE_HERO
wavefront_store_hero_packed(a, slot, state);
#else
wavefront_store_packet(a, slot, state);
#endif
if (state.complete) {
    const auto result = rypath_bdpt::packet_pt_result(state, p);
    const uint pixel = owner;
    float3 value;
    if (pixel >= a.config->pixel_count || evaluation_pixel >= a.config->pixel_count ||
        !rypath_frame_sensor::packet(result, evaluation_pixel, p.sample_low, p.sample_high, a.cie,
                                     value)) {
        wavefront_fail(a, wf::invalid_sample);
        return;
    }
#if RYPATH_PACKET_SHADE_HERO && !RYPATH_PACKET_SHADE_SEPARATED
    if (wavefront_enhanced() && !wavefront_selective_pt(a, owner)) {
        auto enhanced =
            reinterpret_cast<device rypath_enhanced_runtime::State *>(a.contribution_state)[slot];
        rypath_enhanced_runtime::Sink sink{enhanced,
                                           a.cie,
                                           p,
                                           *a.config,
                                           pixel,
                                           a.enhanced_records,
                                           a.enhanced_evaluation,
                                           a.enhanced_suffix,
                                           a.counters,
                                           a.direct_residual};
        const auto request = a.contribution_evaluation[pixel];
        rypath::contribution_wire::Evaluation evaluated;
        if (!sink.finish(request, value, evaluated)) {
            wavefront_fail(a, wf::invalid_sample);
            return;
        }
        a.contribution_evaluation[pixel] = evaluated;
    } else if (wavefront_contribution() && !wavefront_selective_pt(a, owner)) {
        auto contribution = reinterpret_cast<device rypath_contribution_runtime::State *>(
            a.contribution_state)[slot];
        rypath_contribution_runtime::Sink sink{contribution, a.cie, p, *a.config, pixel};
        const auto request = a.contribution_evaluation[pixel];
        rypath::contribution_wire::Evaluation evaluated;
        if (!sink.finish(request, value, evaluated)) {
            wavefront_fail(a, wf::invalid_sample);
            return;
        }
        a.contribution_evaluation[pixel] = evaluated;
    }
#endif
#if defined(RYPATH_PACKET_SHADE_DIRECT_FRESH)
    if (wavefront_selective_pt(a, pixel)) {
        a.independent_xyz[pixel] = {value.x, value.y, value.z};
        wavefront_publish(a, pixel, value);
    } else {
        a.direct_residual[pixel] = {value.x, value.y, value.z};
        wavefront_publish(a, pixel, float3(0), false, true);
    }
#elif defined(RYPATH_PACKET_SHADE_DIRECT_RESIDUAL)
    const auto prefix = a.direct_residual[pixel];
    value += float3(prefix.x, prefix.y, prefix.z);
    if (!all(isfinite(value))) {
        wavefront_fail(a, wf::invalid_sample);
        return;
    }
    a.direct_residual[pixel] = {value.x, value.y, value.z};
    wavefront_publish(a, pixel, float3(0), false, true);
#else
    if (wavefront_selective_pt(a, pixel))
        a.independent_xyz[pixel] = {value.x, value.y, value.z};

    wavefront_publish(a, pixel, value);
#endif
    wavefront_append(a, &a.counters->free, a.free_slots, slot);
} else {
    wavefront_append(a, &a.counters->out, a.queue_out, slot);
}

#endif // RYPATH_PACKET_SHADE_HERO
