// SPDX-License-Identifier: GPL-3.0-only
#include "frame_benchmark_contract.hpp"
#include <iostream>
#include <stdexcept>

int main() try {
    using namespace rypath;
    using frame_benchmark::expected_pair_compaction;
    // Public Cornell seed10392 completed the renderer with compact admission
    // enabled by exact mutation reuse, while the explicit switch remained off.
    // Both normal and profiled benchmark completion must accept that receipt.
    for (bool profile : {false, true}) {
        FrameConfig config;
        config.profile_stages = profile;
        config.estimator = FrameEstimator::area_replay;
        config.area_path_domain = FrameAreaPathDomain::enhanced;
        for (bool exact : {false, true}) {
            config.exact_mutation_reuse = exact;
            for (bool explicit_compaction : {false, true}) {
                config.compact_enhanced_pairs = explicit_compaction;
                const bool reported = exact || explicit_compaction;
                if (expected_pair_compaction(config) != reported)
                    throw std::runtime_error("Compaction completion receipt disagrees");
            }
        }
        // Unsupported execution/domain flags cannot claim effective compaction.
        config.execution = FrameExecution::megakernel;
        if (expected_pair_compaction(config))
            throw std::runtime_error("Megakernel claimed compact admission");
        config.execution = FrameExecution::wavefront;
        config.estimator = FrameEstimator::independent;
        if (expected_pair_compaction(config))
            throw std::runtime_error("Independent estimator claimed compact admission");
        config.estimator = FrameEstimator::area_replay;
        config.area_path_domain = FrameAreaPathDomain::contribution;
        if (expected_pair_compaction(config))
            throw std::runtime_error("Legacy contribution claimed compact admission");
    }
    std::cout << "Benchmark compaction completion checks passed\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
