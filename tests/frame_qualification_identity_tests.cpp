// SPDX-License-Identifier: GPL-3.0-only
#include "frame_qualification_identity.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace rypath;
unsigned checks = 0;
void check(bool value, const char *label) {
    ++checks;
    if (!value)
        throw std::runtime_error(label);
}
// Handwritten accounting controls: 2x3 pixels, cold five leaves, one mutation.
FrameInfo enhanced() {
    FrameInfo f;
    f.width = 2;
    f.height = 3;
    f.status = FrameStatus::complete;
    f.completed_samples = 6;
    f.area_serial = 17;
    f.area_path_domain = FrameAreaPathDomain::enhanced;
    f.contribution_replay = FrameContributionReplay::prefix;
    f.canonical_transport_version = 4;
    f.fresh_discovery_version = 1;
    f.contribution_depth = 6;
    f.enhanced_history_cap = 20;
    f.spatial_candidates = 5;
    f.enhanced_suffix_cache = true;
    f.mutation_policy = FrameMutationPolicy::legacy;
    f.area_stencil = FrameAreaStencil::adjacent;
    f.area_stencil_offsets = {-1, 0, 0, -1};
    f.fresh_candidates = 6;
    f.completed_evaluations = 26;
    f.analytic_null_evaluations = 10;
    f.logical_evaluations = 36;
    f.mutation_attempts = 6;
    return f;
}
FrameConfig config() {
    FrameConfig c;
    c.width = 2;
    c.height = 3;
    c.seed = 0x123456789abcdef0ull;
    c.estimator = FrameEstimator::area_replay;
    c.area_path_domain = FrameAreaPathDomain::enhanced;
    c.contribution_replay = FrameContributionReplay::prefix;
    return c;
}
void primary_hit_controls() {
    auto c = config();
    auto f = enhanced();
    f.primary_hit_counts = {2, 1, 5, 5};
    f.primary_hit_cache_bytes = 2 * sizeof(primary_hit_wire::Entry) * 6;
    check(!valid_frame_qualification_identity(c, f, 6), "unrequested primary-hit cache rejected");
    c.primary_hit_reuse = true;
    check(valid_frame_qualification_identity(c, f, 6), "primary-hit cache identity accepted");
    auto bad = f;
    bad.primary_hit_counts[1] = 3;
    check(!valid_frame_qualification_identity(c, bad, 6),
          "primary hits exceed eligibility rejected");
    bad = f;
    ++bad.primary_hit_counts[2];
    check(!valid_frame_qualification_identity(c, bad, 6),
          "more captures than primary queries rejected");
    bad = f;
    --bad.primary_hit_cache_bytes;
    check(!valid_frame_qualification_identity(c, bad, 6),
          "wrong primary cache byte receipt rejected");
}
void discovery_controls() {
    auto c = config();
    auto f = enhanced();
    c.area_discovery = FrameAreaDiscovery::delta_unit;
    check(!valid_frame_qualification_identity(c, f, 6), "Ignored discovery policy rejected");
    f.area_discovery = c.area_discovery;
    f.fresh_discovery_version = 2;
    check(!valid_frame_qualification_identity(c, f, 6), "Missing discovery capability rejected");
    f.area_discovery_capability_verified = true;
    check(valid_frame_qualification_identity(c, f, 6),
          "Explicit capability-bound discovery accepted");
    c.area_discovery = FrameAreaDiscovery::canonical;
    check(!valid_frame_qualification_identity(c, f, 6),
          "Stale law2 receipt rejected by canonical request");
}
void history_cap_controls() {
    auto c = config();
    auto f = enhanced();
    check(c.history_cap_policy == FrameHistoryCapPolicy::fixed &&
              f.history_cap_policy == FrameHistoryCapPolicy::fixed,
          "fixed history cap remains default");
    c.history_cap_policy = FrameHistoryCapPolicy::duplication;
    check(!valid_frame_qualification_identity(c, f, 6), "ignored adaptive cap rejected");
    f.history_cap_policy = FrameHistoryCapPolicy::duplication;
    check(!valid_frame_qualification_identity(c, f, 6), "missing adaptive diagnostic rejected");
    f.duplication.mode = FrameAreaDuplication::initial_seed;
    check(valid_frame_qualification_identity(c, f, 6), "adaptive implies initial seed diagnostic");
    c.area_duplication = FrameAreaDuplication::initial_seed;
    check(valid_frame_qualification_identity(c, f, 6), "explicit initial seed compatible");
    c.enhanced_history_cap = 1;
    f.enhanced_history_cap = 1;
    check(valid_frame_qualification_identity(c, f, 6), "adaptive maximum one receipt");
    c.area_duplication = FrameAreaDuplication::current;
    f.duplication.mode = FrameAreaDuplication::current;
    check(!valid_frame_qualification_identity(c, f, 6), "adaptive conflicting diagnostic rejected");
    c.area_duplication = FrameAreaDuplication::initial_seed;
    f.duplication.mode = FrameAreaDuplication::initial_seed;
    c.area_reuse = FrameAreaReuse::fresh;
    check(!valid_frame_qualification_identity(c, f, 6), "adaptive fresh-only rejected");
    c.area_reuse = FrameAreaReuse::full;
    c.area_path_domain = FrameAreaPathDomain::contribution;
    check(!valid_frame_qualification_identity(c, f, 6), "adaptive contribution rejected");
    c = config();
    f = enhanced();
    f.history_cap_policy = FrameHistoryCapPolicy::duplication;
    check(!valid_frame_qualification_identity(c, f, 6), "unrequested adaptive cap rejected");
    f.history_cap_policy = FrameHistoryCapPolicy::fixed;
    f.duplication.mode = FrameAreaDuplication::initial_seed;
    check(!valid_frame_qualification_identity(c, f, 6), "unrequested diagnostics rejected");
    // Deliberately malformed caller input must not be relabeled as fixed.
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    c.history_cap_policy = static_cast<FrameHistoryCapPolicy>(99);
    f.history_cap_policy = c.history_cap_policy;
    check(!valid_frame_qualification_identity(c, f, 6), "invalid cap policy rejected");
}
void direct_split_identity_controls() {
    auto c = config();
    auto f = enhanced();
    c.enhanced_direct_split = true;
    c.mutation_steps = 0;
    c.enhanced_suffix_cache = false;
    f.mutation_attempts = 0;
    f.logical_evaluations = f.completed_evaluations = 30;
    f.analytic_null_evaluations = 0;
    f.enhanced_suffix_cache = false;
    check(!valid_frame_qualification_identity(c, f, 6), "Ignored direct split rejected");
    f.enhanced_direct_split = true;
    f.direct_residual_paths = 6;
    check(valid_frame_qualification_identity(c, f, 6), "Direct split identity accepted");
    c.compact_direct_residual = true;
    check(!valid_frame_qualification_identity(c, f, 6), "Ignored compact continuation rejected");
    f.compact_direct_residual = true;
    check(valid_frame_qualification_identity(c, f, 6), "Compact continuation identity accepted");
    c.compact_direct_residual = f.compact_direct_residual = false;
    c.fresh_direct_collector = true;
    check(!valid_frame_qualification_identity(c, f, 6), "Missing collector receipt rejected");
    f.fresh_direct_collector = true;
    f.direct_collector_law = 1;
    f.direct_collector_state_bytes = 48;
    check(valid_frame_qualification_identity(c, f, 6), "Collector law/state identity accepted");
    f.direct_collector_state_bytes = 292;
    check(!valid_frame_qualification_identity(c, f, 6), "Generic fresh sidecar rejected");
    f.direct_collector_state_bytes = 48;
    f.direct_residual_paths = 12;
    check(!valid_frame_qualification_identity(c, f, 6), "Second residual trajectory rejected");
    f.direct_residual_paths = 0;
    check(!valid_frame_qualification_identity(c, f, 6), "Missing residual rejected");
    f.direct_residual_paths = 6;
    c.selective_reuse = f.selective_reuse = rypath_selective::Mode::eighth;
    f.selective_area_pixels = 2;
    f.direct_residual_paths = 2;
    check(valid_frame_qualification_identity(c, f, 6), "Selective ordinary collector accepted");
    f.direct_residual_paths = 6;
    check(!valid_frame_qualification_identity(c, f, 6), "Inactive collector residual rejected");
    f.direct_residual_paths = 2;
    c.fresh_direct_collector = f.fresh_direct_collector = false;
    f.direct_collector_law = f.direct_collector_state_bytes = 0;
    c.compact_direct_residual = f.compact_direct_residual = true;
    check(valid_frame_qualification_identity(c, f, 6), "Compact selective residual count accepted");
    f.direct_residual_paths = 6;
    check(!valid_frame_qualification_identity(c, f, 6), "Inactive residual count rejected");
    f.direct_residual_paths = 2;
    c.mutation_steps = 1;
    check(!valid_frame_qualification_identity(c, f, 6), "Direct mutation rejected");
}
void fresh_controls() {
    auto c = config();
    c.area_reuse = FrameAreaReuse::fresh;
    c.mutation_steps = 0;
    auto f = enhanced();
    f.area_reuse = FrameAreaReuse::fresh;
    f.enhanced_history_cap = f.spatial_candidates = 0;
    f.enhanced_suffix_cache = false;
    f.completed_evaluations = f.logical_evaluations = f.completed_samples;
    f.analytic_null_evaluations = f.mutation_attempts = 0;
    check(valid_frame_qualification_identity(c, f, 6), "fresh-only completion identity");
    auto bad = f;
    bad.history_used = true;
    check(!valid_frame_qualification_identity(c, bad, 6), "fresh-only reused history");
    bad = f;
    bad.history_generation = 1;
    check(!valid_frame_qualification_identity(c, bad, 6), "fresh-only committed history");
    bad = f;
    bad.spatial_candidates = 5;
    check(!valid_frame_qualification_identity(c, bad, 6), "fresh-only spatial proposals");
    bad = f;
    bad.temporal_candidates = 1;
    check(!valid_frame_qualification_identity(c, bad, 6), "fresh-only temporal proposal");
    bad = f;
    bad.logical_evaluations += 6;
    check(!valid_frame_qualification_identity(c, bad, 6), "fresh-only fabricated map work");
}
void controls() {
    auto c = config();
    auto f = enhanced();
    check(valid_frame_qualification_identity(c, f, 6), "enhanced cold positive");
    {
        auto full = c;
        auto actual = f;
        full.contribution_replay = actual.contribution_replay = FrameContributionReplay::full;
        actual.enhanced_suffix_cache = false;
        check(valid_frame_qualification_identity(full, actual, 6),
              "full replay makes requested suffix ineffective");
        full.mutation_policy = actual.mutation_policy = FrameMutationPolicy::spectral_refresh;
        full.area_stencil = actual.area_stencil = FrameAreaStencil::reciprocal16;
        const auto d = rypath_area_stencil::draw(17, 0, std::uint32_t(full.seed),
                                                 std::uint32_t(full.seed >> 32));
        actual.area_stencil_offsets = {d.first.x, d.first.y, d.second.x, d.second.y};
        check(valid_frame_qualification_identity(full, actual, 6),
              "explicit refresh and reciprocal stencil positive");
        actual.area_stencil_offsets[3] += 1;
        check(!valid_frame_qualification_identity(full, actual, 6), "wrong reciprocal offsets");
    }

    const auto reject = [&](auto edit, const char *label) {
        auto bad = f;
        edit(bad);
        std::string diagnostic;
        check(!valid_frame_qualification_identity(c, bad, 6, &diagnostic) && !diagnostic.empty(),
              label);
    };
    reject([](auto &x) { x.area_path_domain = FrameAreaPathDomain::summed; }, "wrong domain");
    reject([](auto &x) { x.contribution_replay = FrameContributionReplay::full; }, "wrong replay");
    reject([](auto &x) { x.canonical_transport_version = 0; }, "wrong canonical law");
    reject([](auto &x) { x.fresh_discovery_version = 0; }, "wrong discovery law");
    reject([](auto &x) { x.contribution_depth = 5; }, "wrong depth");
    reject([](auto &x) { x.spatial_candidates = 2; }, "incorrect exhaustive candidate count");
    reject([](auto &x) { x.enhanced_history_cap = 1; }, "incorrect effective history cap");
    reject([](auto &x) { x.enhanced_suffix_cache = false; }, "ignored requested suffix");
    reject([](auto &x) { x.status = FrameStatus::failed; }, "failed status");
    reject([](auto &x) { x.width = 3; }, "wrong dimensions");
    reject([](auto &x) { x.completed_samples = 5; }, "missing samples");
    reject([](auto &x) { x.compacted_null_evaluations = 1; }, "disabled compaction count");
    reject([](auto &x) { x.analytic_null_evaluations = 9; }, "wrong null accounting");
    reject([](auto &x) { x.mutation_policy = FrameMutationPolicy::spectral_refresh; },
           "wrong policy");
    reject([](auto &x) { x.area_stencil = FrameAreaStencil::reciprocal16; }, "wrong stencil");
    reject([](auto &x) { x.area_stencil_offsets[0] = 0; }, "wrong adjacent offsets");
    reject([](auto &x) { x.enhanced_geometry_reused = 6; }, "inactive geometry");
    reject([](auto &x) { x.paired_atlas.sha256 = "stray"; }, "inactive atlas");
    c.compact_enhanced_pairs = true;
    check(!valid_frame_qualification_identity(c, f, 6), "ignored requested compaction");
    f.enhanced_pair_compaction = true;
    f.compacted_null_evaluations = 10;
    check(valid_frame_qualification_identity(c, f, 6), "compaction positive");
    reject([](auto &x) { x.compacted_null_evaluations = 9; }, "partial compacted null count");
    reject([](auto &x) { x.compacted_null_evaluations = 11; }, "excess compacted null count");
    c.enhanced_temporal_reprojection = true;
    check(!valid_frame_qualification_identity(c, f, 6), "ignored requested motion");
    f.enhanced_temporal_reprojection_requested = true;
    f.enhanced_temporal_reprojection = true;
    f.enhanced_geometry_generated = 6;
    f.enhanced_motion_routes[0] = 6;
    check(valid_frame_qualification_identity(c, f, 6), "cold motion positive");
    reject(
        [](auto &x) {
            x.enhanced_geometry_generated = 0;
            x.enhanced_geometry_reused = 6;
            x.enhanced_motion_routes = {};
        },
        "cold geometry cannot be reused");
    reject([](auto &x) { x.enhanced_motion_routes[0] = 5; }, "missing motion route");
    reject([](auto &x) { x.enhanced_temporal_reprojection_requested = false; },
           "wrong motion request");
    f.history_used = true;
    f.logical_evaluations = 48;
    f.completed_evaluations = 38;
    f.enhanced_motion_routes = {0, 2, 1, 3};
    f.enhanced_temporal_reprojection_used = true;
    check(valid_frame_qualification_identity(c, f, 6), "mapped warm motion positive");
    reject([](auto &x) { x.temporal_evaluation_cache_used = true; }, "mapped cache incompatible");
    f.enhanced_geometry_generated = 0;
    f.enhanced_geometry_reused = 6;
    f.enhanced_motion_routes = {};
    f.enhanced_temporal_reprojection_used = false;
    f.temporal_evaluation_cache_used = true;
    f.cached_evaluations = 12;
    f.completed_evaluations = 26;
    check(valid_frame_qualification_identity(c, f, 6), "identity motion cache positive");
    c.cache_temporal_evaluations = false;
    check(!valid_frame_qualification_identity(c, f, 6), "ignored cache-off");
}
void legacy_and_independent() {
    auto c = config();
    auto f = enhanced();
    c.area_path_domain = FrameAreaPathDomain::summed;
    c.contribution_replay = FrameContributionReplay::full;
    f.area_path_domain = FrameAreaPathDomain::summed;
    f.contribution_replay = FrameContributionReplay::full;
    f.canonical_transport_version = f.fresh_discovery_version = f.contribution_depth = 0;
    f.enhanced_history_cap = 0;
    f.enhanced_suffix_cache = false;
    f.completed_evaluations = 36;
    f.analytic_null_evaluations = 0;
    check(valid_frame_qualification_identity(c, f, 6), "summed positive");
    f.analytic_null_evaluations = 1;
    check(!valid_frame_qualification_identity(c, f, 6), "legacy null forbidden");
    f.analytic_null_evaluations = 0;
    c.area_path_domain = f.area_path_domain = FrameAreaPathDomain::contribution;
    c.contribution_replay = f.contribution_replay = FrameContributionReplay::prefix;
    f.contribution_depth = 6;
    check(valid_frame_qualification_identity(c, f, 6), "contribution prefix positive");
    c = FrameConfig{};
    c.width = 2;
    c.height = 3;
    c.mutation_policy = FrameMutationPolicy::spectral_refresh;
    c.area_stencil = FrameAreaStencil::paired_gaussian16;
    c.mutation_steps = 4;
    f = FrameInfo{};
    f.width = 2;
    f.height = 3;
    f.status = FrameStatus::complete;
    f.completed_samples = f.fresh_candidates = f.completed_evaluations = f.logical_evaluations = 6;
    check(valid_frame_qualification_identity(c, f, 6),
          "independent ignores Area-only policy/stencil");
    f.analytic_null_evaluations = 1;
    check(!valid_frame_qualification_identity(c, f, 6), "independent null forbidden");
    f.analytic_null_evaluations = 0;
    f.enhanced_suffix_misses = 1;
    check(!valid_frame_qualification_identity(c, f, 6), "disabled suffix telemetry");
}
void atlas() {
    namespace p = rypath_area_pair_atlas;
    auto c = config();
    auto f = enhanced();
    c.area_stencil = f.area_stencil = FrameAreaStencil::paired_gaussian16;
    f.area_stencil_offsets = {};
    auto &a = f.paired_atlas;
    a.version = 1;
    a.entry_count = 199152;
    a.asset_bytes = 398304;
    a.iterations = 128;
    a.sigma = 16;
    a.seed = {0x50414952, 0x41544c31};
    a.widths = {254, 230, 210, 194};
    a.sha256 = std::string(64, 'a');
    // Shared deterministic pose function supplies the valid control; independent
    // atlas/Philox tests cover its algorithm. These controls test identity rejection.
    const auto poses = p::frame_config(17, 0, std::uint32_t(c.seed), std::uint32_t(c.seed >> 32));
    for (unsigned k = 0; k < 4; ++k) {
        const auto pose = poses.config.poses[k];
        a.poses[k] = {pose.transform, pose.offset_x, pose.offset_y};
    }
    check(valid_frame_qualification_identity(c, f, 6), "paired identity positive");
    const auto reject = [&](auto edit, const char *label) {
        auto bad = f;
        edit(bad);
        check(!valid_frame_qualification_identity(c, bad, 6), label);
    };
    reject([](auto &x) { x.paired_atlas.version = 0; }, "ignored paired atlas");
    reject([](auto &x) { --x.paired_atlas.entry_count; }, "wrong atlas count");
    reject([](auto &x) { --x.paired_atlas.asset_bytes; }, "wrong atlas bytes");
    reject([](auto &x) { --x.paired_atlas.iterations; }, "wrong atlas iterations");
    reject([](auto &x) { x.paired_atlas.sigma = 15; }, "wrong sigma");
    reject([](auto &x) { ++x.paired_atlas.seed[0]; }, "wrong atlas seed");
    reject([](auto &x) { --x.paired_atlas.widths[3]; }, "wrong fourth width");
    reject([](auto &x) { x.paired_atlas.sha256[2] = 'z'; }, "malformed digest");
    reject([](auto &x) { x.paired_atlas.poses[2][0] ^= 1; }, "wrong paired transform");
    reject([](auto &x) { ++x.paired_atlas.poses[1][1]; }, "wrong paired offset");
    reject([](auto &x) { ++x.area_serial; }, "stale paired serial");
    {
        auto requested = c;
        auto actual = f;
        requested.spatial_mode = actual.spatial_mode = FrameSpatialMode::independent;
        actual.stochastic_spatial_pairs = true;
        actual.spatial_candidates = 2;
        const auto selected = rypath_stochastic_spatial::draw(17, 0, std::uint32_t(c.seed),
                                                              std::uint32_t(c.seed >> 32));
        actual.stochastic_forward_atlas = selected.forward;
        actual.stochastic_canonical_atlas = selected.canonical;
        const auto saved = (4 - rypath_stochastic_spatial::evaluations(selected)) * 6;
        actual.completed_evaluations -= saved;
        actual.logical_evaluations -= saved;
        check(valid_frame_qualification_identity(requested, actual, 6),
              "stochastic spatial identity/accounting positive");
        auto bad = actual;
        bad.stochastic_forward_atlas = 0;
        check(!valid_frame_qualification_identity(requested, bad, 6), "missing forward atlas");
        bad = actual;
        bad.stochastic_canonical_atlas = 1 + bad.stochastic_canonical_atlas % 4;
        check(!valid_frame_qualification_identity(requested, bad, 6), "wrong canonical atlas");
        bad = actual;
        bad.logical_evaluations += 6;
        check(!valid_frame_qualification_identity(requested, bad, 6), "fake all-pair accounting");
        requested.spatial_mode = actual.spatial_mode = FrameSpatialMode::shared;
        const auto shared = rypath_stochastic_spatial::draw(
            17, 0, std::uint32_t(c.seed), std::uint32_t(c.seed >> 32), FrameSpatialMode::shared);
        const std::uint64_t independent_evaluations =
            rypath_stochastic_spatial::evaluations(selected);
        actual.logical_evaluations -= (independent_evaluations - 1) * 6;
        actual.completed_evaluations -= (independent_evaluations - 1) * 6;
        actual.stochastic_forward_atlas = shared.forward;
        actual.stochastic_canonical_atlas = shared.canonical;
        check(valid_frame_qualification_identity(requested, actual, 6), "shared policy positive");
        bad = actual;
        bad.spatial_mode = FrameSpatialMode::independent;
        check(!valid_frame_qualification_identity(requested, bad, 6), "independent/shared alias");
        bad = actual;
        bad.stochastic_canonical_atlas = 1 + shared.forward % 4;
        check(!valid_frame_qualification_identity(requested, bad, 6), "shared non-diagonal IDs");
        requested.spatial_mode = FrameSpatialMode::all;
        check(!valid_frame_qualification_identity(requested, actual, 6),
              "unrequested sampled mode");
    }
    check(valid_frame_qualification_identity(c, f, 6, nullptr, std::string(64, 'a')),
          "stable asset digest");
    check(!valid_frame_qualification_identity(c, f, 6, nullptr, std::string(64, 'b')),
          "changed asset digest");
}
} // namespace
int main() {
    try {
        primary_hit_controls();
        discovery_controls();
        history_cap_controls();
        direct_split_identity_controls();
        fresh_controls();
        controls();
        legacy_and_independent();
        atlas();
        std::cout << checks << " qualification identity checks passed\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
