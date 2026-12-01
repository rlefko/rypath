// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
namespace rypath {
// One row per full-path evaluation pass, plus the final publication command.
// Boundary queue observations are not per-dispatch occupancy or bounce counts.
struct FrameImportWork {
    bool available = false;
    std::uint64_t structural_nulls = 0, cached_mutations = 0;
    std::array<std::uint64_t, 3> categories{};  // generic, owned endpoint, interior
    std::array<std::uint64_t, 3> suffix_hits{}; // actual 0/1/2-operation receipts
    std::uint64_t suffix_misses = 0;
};
struct FrameWorkPass {
    std::string kind;
    std::uint32_t index = 0;
    std::uint64_t commands = 0, encoded_rounds = 0, completed_evaluations = 0;
    std::uint64_t packet_step_invocations = 0;
    std::uint64_t boundary_active_sum = 0;
    std::uint32_t boundary_active_max = 0;
    double gpu_seconds = 0, inter_command_seconds = 0, encode_seconds = 0;
    bool gpu_time_valid = true;
    FrameImportWork imports{};
};
struct FrameWorkDiagnostics {
    bool requested = false, complete = true;
    bool packet_step_invocations_supported = false;
    std::string status = "disabled";
    std::uint64_t state_pool_bytes = 0;
    std::vector<FrameWorkPass> passes;
};
inline void invalidate_frame_work(FrameWorkDiagnostics &out, const char *reason) {
    if (!out.requested)
        return;
    out.complete = false;
    out.status = reason;
    for (auto &pass : out.passes)
        pass.gpu_time_valid = false;
}
// On the packed one-event path every consumed queue slot calls packet_pt_step,
// except noncompact analytic nulls. Count invocations, not intersections/bounces.
inline bool frame_packet_step_delta(std::uint64_t queued, std::uint32_t nulls, bool compact,
                                    std::uint64_t &previous, std::uint64_t &delta) {
    if (!compact && queued < nulls)
        return false;
    const auto total = compact ? queued : queued - nulls;
    if (total < previous)
        return false;
    delta = total - previous;
    previous = total;
    return true;
}
inline void add_frame_work(FrameWorkDiagnostics &out, const char *kind, std::uint32_t index,
                           std::uint64_t rounds, std::uint64_t completed, std::uint32_t active,
                           double gpu_seconds, double gap_seconds, double encode_seconds,
                           bool gpu_valid, std::uint64_t packet_step_invocations = 0) {
    if (!out.requested)
        return;
    auto found = std::find_if(out.passes.begin(), out.passes.end(), [&](const auto &pass) {
        return pass.kind == kind && pass.index == index;
    });
    if (found == out.passes.end()) {
        // Four mutations, four spatial passes, fresh, two temporal passes, finalize.
        if (out.passes.size() == 12) {
            invalidate_frame_work(out, "invalid: path work pass cap exceeded");
            return;
        }
        out.passes.push_back({.kind = kind, .index = index});
        found = out.passes.end() - 1;
    }
    auto &pass = *found;
    ++pass.commands;
    pass.encoded_rounds += rounds;
    pass.completed_evaluations += completed;
    if (packet_step_invocations > UINT64_MAX - pass.packet_step_invocations) {
        invalidate_frame_work(out, "invalid: packet step invocation overflow");
        return;
    }
    pass.packet_step_invocations += packet_step_invocations;
    pass.boundary_active_sum += active;
    pass.boundary_active_max = std::max(pass.boundary_active_max, active);
    const auto finite_time = [](double seconds) { return std::isfinite(seconds) && seconds >= 0; };
    pass.gpu_time_valid &=
        out.complete && gpu_valid && finite_time(gpu_seconds) && finite_time(gap_seconds);
    if (pass.gpu_time_valid) {
        pass.gpu_seconds += gpu_seconds;
        pass.inter_command_seconds += gap_seconds;
    }
    if (finite_time(encode_seconds))
        pass.encode_seconds += encode_seconds;
    else
        invalidate_frame_work(out, "invalid: host encoding interval");
    if (!finite_time(pass.gpu_seconds) || !finite_time(pass.inter_command_seconds) ||
        !finite_time(pass.encode_seconds))
        invalidate_frame_work(out, "invalid: path work timing overflow");
    if (!pass.gpu_time_valid)
        invalidate_frame_work(out, "unavailable: path work GPU timestamps");
}
// Publish once per complete leaf, after command-level progress has accumulated.
inline bool set_frame_import_work(FrameWorkDiagnostics &out, const char *kind, std::uint32_t index,
                                  const FrameImportWork &counts, std::uint64_t pixels, bool fresh) {
    if (!out.requested || !counts.available)
        return true;
    auto found = std::find_if(out.passes.begin(), out.passes.end(), [&](const auto &pass) {
        return pass.kind == kind && pass.index == index;
    });
    const auto bounded_sum = [pixels](const auto &values, std::uint64_t &sum) {
        sum = 0;
        for (auto value : values) {
            if (value > pixels - sum)
                return false;
            sum += value;
        }
        return true;
    };
    std::uint64_t imports = 0, hits = 0;
    const bool valid =
        found != out.passes.end() && !found->imports.available &&
        counts.structural_nulls <= pixels &&
        counts.cached_mutations <= pixels - counts.structural_nulls &&
        (!counts.cached_mutations || found->kind == "mutation") &&
        bounded_sum(counts.categories, imports) && bounded_sum(counts.suffix_hits, hits) &&
        counts.suffix_misses <= pixels - hits &&
        hits + counts.suffix_misses <= counts.categories[2] &&
        found->completed_evaluations ==
            pixels - counts.structural_nulls - counts.cached_mutations &&
        (fresh ? imports == 0
               : imports == pixels - counts.structural_nulls - counts.cached_mutations);
    if (!valid) {
        invalidate_frame_work(out, "invalid: import category partition");
        return false;
    }
    found->imports = counts;
    return true;
}
} // namespace rypath
