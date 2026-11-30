// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "enhanced_path_shared.h"
namespace rypath_direct_fresh {
namespace ep = rypath_enhanced_path;
// Only the two direct-domain observations survive a queue suspension. Imports
// use their existing evaluator; this fresh state has no hybrid/discovery tape.
struct State {
    ep::Number score_sum{0, 0}, selected_target{0, 0};
    ep::XYZ selected_xyz{};
    ep::reuse::Scaled selected_h{.5f, 1};
    ep::Word selected_slot = ep::null_slot, observed = 0, failed = 0;
};
static_assert(sizeof(State) == 48 && alignof(State) == 4, "Fresh direct collector ABI");
inline ep::State expand(State s, unsigned depth, float scale) {
    auto e = ep::begin(ep::cp::make_descriptor(ep::cp::DepthMode::finite, depth).value, scale);
    e.score_sum = s.score_sum;
    e.selected_target = s.selected_target;
    e.selected_xyz = s.selected_xyz;
    e.selected_h = s.selected_h;
    e.selected_slot = s.selected_slot;
    e.observed = s.observed;
    if (s.failed)
        e.status = ep::Status::invalid_state;
    return e;
}
inline State pack(ep::State e) {
    return {e.score_sum,
            e.selected_target,
            e.selected_xyz,
            e.selected_h,
            e.selected_slot,
            e.observed,
            unsigned(e.status != ep::Status::ok)};
}
} // namespace rypath_direct_fresh
