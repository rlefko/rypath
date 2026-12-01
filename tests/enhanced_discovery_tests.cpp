// SPDX-License-Identifier: GPL-3.0-only
#include "enhanced_discovery_shared.h"
#include "enhanced_path_shared.h"
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
namespace d = rypath_enhanced_discovery;
namespace e = rypath_enhanced_path;
void need(bool value, const char *message) {
    if (!value)
        throw std::runtime_error(message);
}
int main() try {
    // Diffuse, smooth glass, rough glass, smooth conductor. Connectibility is
    // independently witnessed against actual prepared materials on the GPU.
    constexpr std::array<bool, 4> connectible{true, false, true, false};
    constexpr std::array<float, 4> canonical{.5f, .25f, .25f, .5f};
    for (auto policy : {d::Policy::canonical, d::Policy::delta_unit}) {
        e::DiscoveryState state{};
        long double analytic = 1;
        for (unsigned k = 0; k < connectible.size(); ++k) {
            const float expected =
                policy == d::Policy::delta_unit && !connectible[k] ? 1 : canonical[k];
            const auto gate =
                e::prepare_gate(state, d::desired(policy, connectible[k], canonical[k]));
            need(gate.status == e::Status::ok && gate.threshold == unsigned(expected * 0x1p24f),
                 "Material-conditioned represented survival threshold");
            const auto before = state;
            if (gate.threshold < (1u << 24)) {
                auto rejected = before;
                const auto result = e::commit_gate(rejected, gate, gate.threshold << 8);
                need(result.status == e::Status::ok && !result.survived,
                     "Exact threshold rejects the next 24-bit word");
            }
            const auto result = e::commit_gate(state, gate, (gate.threshold - 1) << 8);
            analytic *= expected;
            need(result.status == e::Status::ok && result.survived && state.gates == k + 1 &&
                     state.probability == analytic,
                 "Unit gates commit count and represented product exactly");
        }
        need(state.probability == (policy == d::Policy::canonical ? 0x1p-6f : 0x1p-3f),
             "Material chain has independent analytic survival");
        // One nonzero endpoint means local WRS is deterministic. Its Horvitz-
        // Thompson estimate is F/a, and the analytic survival mass is a.
        auto s = e::begin(e::cp::make_descriptor(e::cp::DepthMode::finite, 0).value, 1);
        auto update = e::prepare_update(s, 0, {4, -2, .5f}, state.probability);
        need(update.status == e::Status::ok && update.decision.decision.complete,
             "Single endpoint needs no selector entropy");
        need(e::commit_update(s, update).status == e::Status::ok,
             "Discovery-weighted endpoint admitted");
        const auto value = e::readout(e::finalize(s, e::StopReason::depth_end));
        need(value.status == e::Status::ok, "Endpoint has finite represented readout");
        need(std::abs(analytic * value.value.x - 4) < 1e-5L &&
                 std::abs(analytic * value.value.y + 2) < 1e-5L &&
                 std::abs(analytic * value.value.z - .5L) < 1e-5L,
             "Each material chain retains signed analytic mean with actual probability");
    }
    for (float q : {.125f, .5f, 1.f})
        need(d::desired(d::Policy::delta_unit, true, q) == q, "All-diffuse survival is unchanged");
    auto bad = e::DiscoveryState{};
    bad.probability = 0;
    need(e::prepare_gate(bad, d::desired(d::Policy::delta_unit, false, .5f)).status !=
             e::Status::ok,
         "Unit survival cannot hide malformed prior probability");
    std::cout << "Material-dependent represented discovery and signed analytic mean checks pass\n";
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
