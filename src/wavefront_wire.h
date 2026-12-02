// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "enhanced_motion_wire.h"
#include "render_wire.h"
namespace rypath {
namespace wavefront_wire {
using Word = render_wire::Word;
enum : Word {
    contract = 34,
    default_capacity = 65536,
    // Experimental explicit --capacity opt-in; default allocation remains unchanged.
    maximum_capacity = 131072,
    packet_layout_constant = 23,
    packet_events_constant = 24,
    contribution_mode_constant = 27,
    enhanced_mode_constant = 28,
    queued_slots_constant = 29,
    leaf_texture_graphs_constant = 34,
    direct_split_constant = 35,
    direct_continuation_constant = 36,
    selective_reuse_constant = 37,
    selective_pt_bundle_constant = 38,
    enhanced_shade_role_constant = 39,
    direct_fresh_constant = 40,
    selective_direct_fresh_constant = 44,
    replay_route_constant = 50,
    import_categories_constant = 46
};
enum Failure : Word {
    invalid_config = 1u,
    queue_overflow = 2u,
    invalid_slot = 4u,
    invalid_sample = 8u,
    duplicate_sample = 16u,
    invalid_counters = 32u
};
enum Argument : Word {
    config_id,
    scalar_state_id,
    packet_state_id,
    queue_in_id,
    queue_out_id,
    free_slots_id,
    counters_id,
    raw_xyz_id,
    cie_id,
    done_id,
    current_dispatch_id,
    refill_dispatch_id,
    packet_hot_id,
    packet_cold_id,
    packet_hit_id,
    replay_input_id,
    hero_state_id,
    hero_cold_id,
    contribution_evaluation_id,
    contribution_state_id,
    enhanced_records_id,
    enhanced_evaluation_id,
    enhanced_suffix_id,
    work_list_id,
    donors_id,
    direct_residual_id,
    selective_mask_id,
    independent_xyz_id,
    primary_hits_id
};
struct Config {
    Word pixel_count, capacity, packet, model;
    Word group_width, replay_enabled, packet_events, packet_layout;
    Word contribution_mode, contribution_depth;
    float contribution_target_scale;
    Word contribution_replay; // full 0 / prefix 1; summed mode requires 0.
    Word contribution_serial_low, contribution_serial_high, compact_enhanced_pairs,
        mapped_evaluation;
    Word direct_split = 0;
    Word selective_reuse = 0, selective_fresh = 0;
    Word compact_direct_residual = 0;
    Word fresh_direct_collector = 0;
    Word mutation_reuse = 0;
    Word primary_hit_enabled = 0, primary_hit_step = 0, primary_hit_policy = 0,
         primary_hit_reset = 0;
};
#if defined(__METAL_VERSION__)
using Counter = metal::atomic_uint;
#else
using Counter = Word;
#endif
// Separate dispatch boundaries/barriers publish producer writes. Atomic counters
// reserve queue slots only; they are not a substitute for that synchronization.
struct Counters {
    Counter current, out, free, next_pixel, completed, failure, rounds, refill_begin;
    Counter null_completed;
    Counter suffix_hits[3], suffix_misses;
    Counter work_count;
    Counter queued_slots_lo, queued_slots_hi;
    Counter cached_completed;
    Counter primary_hit_counts[4];
    // Profile-only generic, owned endpoint, and interior nonnull import owners.
    Counter import_categories[3];
};
struct DispatchArguments {
    Word x, y, z;
};
// Routed execution extends the ordinary indirect-dispatch allocation. The first
// twelve bytes keep their original meaning. Per-slot labels follow the header,
// then one capacity-sized slot list for each nonnull chart class.
struct ReplayRoutes {
    DispatchArguments current;
    DispatchArguments dispatch[3];
    Counter counts[3];
};
static_assert(sizeof(ReplayRoutes) == 60 && __builtin_offsetof(ReplayRoutes, dispatch) == 12,
              "Replay route dispatch ABI");
inline size_t dispatch_storage_bytes(Word capacity, bool routed) {
    return routed ? sizeof(ReplayRoutes) + size_t(4) * capacity * sizeof(Word)
                  : sizeof(DispatchArguments);
}
struct Contract {
    Word version, scalar_bytes, scalar_alignment, packet_bytes;
    Word packet_alignment, config_bytes, counters_bytes, dispatch_bytes;
    Word hot_bytes, hot_alignment, cold_bytes, cold_alignment;
    Word hit_bytes, hit_alignment;
    Word hero_bytes, hero_alignment, hero_hot_bytes, hero_hot_alignment;
    Word hero_cold_bytes, hero_cold_alignment;
    Word contribution_state_bytes, contribution_state_alignment;
    Word enhanced_state_bytes, enhanced_state_alignment;
    Word enhanced_record_bytes, enhanced_evaluation_bytes;
    Word suffix_entry_bytes, donor_bytes;
    Word direct_fresh_state_bytes, direct_fresh_state_alignment;
};
static_assert(sizeof(Config) == 104 && sizeof(Counters) == 96 && sizeof(DispatchArguments) == 12 &&
                  sizeof(Contract) == 120,
              "Wavefront host/shader ABI");
static_assert(contribution_evaluation_id == 18 && contribution_state_id == 19,
              "Wavefront v17 contribution argument ABI");
} // namespace wavefront_wire
} // namespace rypath

static_assert(__builtin_offsetof(rypath::wavefront_wire::Config, contribution_replay) == 44,
              "Contribution replay consumes the original offset 44 reserved word");

static_assert(rypath::wavefront_wire::work_list_id == 23 &&
                  __builtin_offsetof(rypath::wavefront_wire::Config, compact_enhanced_pairs) ==
                      56 &&
                  __builtin_offsetof(rypath::wavefront_wire::Counters, work_count) == 52,
              "Wavefront v21 compact request ABI");

static_assert(rypath::wavefront_wire::donors_id == 24 &&
                  __builtin_offsetof(rypath::wavefront_wire::Config, mapped_evaluation) == 60,
              "Wavefront v22 mapped evaluation ABI");

static_assert(__builtin_offsetof(rypath::wavefront_wire::Counters, queued_slots_lo) == 56 &&
                  __builtin_offsetof(rypath::wavefront_wire::Counters, queued_slots_hi) == 60,
              "Wavefront v23 queued-slot diagnostic ABI");

static_assert(__builtin_offsetof(rypath::wavefront_wire::Config, direct_split) == 64 &&
                  __builtin_offsetof(rypath::wavefront_wire::Config, selective_reuse) == 68 &&
                  __builtin_offsetof(rypath::wavefront_wire::Config, compact_direct_residual) ==
                      76 &&
                  __builtin_offsetof(rypath::wavefront_wire::Config, fresh_direct_collector) == 80,
              "Wavefront v31 preserves combined direct and selective fields");

static_assert(__builtin_offsetof(rypath::wavefront_wire::Counters, import_categories) == 84,
              "Wavefront v34 appends profile-only import categories");
