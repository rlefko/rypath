// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "frame_session.hpp"

namespace rypath::frame_benchmark {
// Exact mutation reuse requires compact admission even when the explicit
// compaction switch is off. Reporting and completion must use the same law.
template <typename Config> constexpr bool expected_pair_compaction(const Config &config) {
    return config.execution == FrameExecution::wavefront &&
           config.estimator == FrameEstimator::area_replay &&
           config.area_path_domain == FrameAreaPathDomain::enhanced &&
           (config.compact_enhanced_pairs || config.exact_mutation_reuse ||
            config.route_replay_classes);
}
} // namespace rypath::frame_benchmark
