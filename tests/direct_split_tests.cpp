// SPDX-License-Identifier: GPL-3.0-only
#include "area_evaluation_context.hpp"
#include "direct_split_shared.h"
#include <array>
#include <cmath>
#include <iostream>
#include <stdexcept>
namespace ds = rypath_direct_split;
namespace ep = rypath_enhanced_path;
static void need(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}
static double value(ep::Number n) { return std::ldexp(double(n.fraction), n.exponent); }
int main() {
    try {
        // Exhaust the fixed finite-depth partition, including depth0 and max65.
        for (unsigned depth : {0u, 1u, 3u, 65u}) {
            unsigned reused = 0;
            for (unsigned slot = 0; slot < 2 * depth + 1; ++slot) {
                const bool independent = slot == 0 || slot >= 3;
                need(ds::reused(slot) != independent, "Slot omitted or duplicated");
                reused += ds::reused(slot);
            }
            need(reused == (depth ? 2u : 0u), "Wrong direct domain");
        }
        // Independent exact enumeration of a two-point replay domain, all WRS
        // outcomes and external roulette survival. Nonunit chart densities must
        // cancel; E0 always remains residual. Signed channels test cancellation.
        std::array<double, 3> expectation{}, truth{}, wrong_no_survival{};
        for (unsigned u = 0; u < 2; ++u) {
            const float survival = u ? .75f : .25f;
            const ep::XYZ F[5] = {
                {1.f + u, 2, -1}, {2, 1.f + u, 3}, {4.f + u, -1, 2}, {3, 5, -2.f - u}, {1, 2, 7}};
            const float h[5] = {1, .25f, 2, .5f, 1};
            const float a[5] = {1, 1, 1, survival, survival};
            double scores[2], sum = 0;
            for (unsigned j = 0; j < 2; ++j) {
                const unsigned slot = j + 1;
                const ep::XYZ chart{F[slot].x * h[slot], F[slot].y * h[slot], F[slot].z * h[slot]};
                const auto target = ep::target(chart, 1, ep::reuse::decompose_positive(h[slot]));
                need(target.status == ep::math::Status::ok, "Direct target");
                scores[j] = value(target.value) / h[slot];
                sum += scores[j];
            }
            std::array<double, 3> direct{};
            for (unsigned j = 0; j < 2; ++j) {
                const double categorical = scores[j] / sum;
                const float component[3] = {F[j + 1].x, F[j + 1].y, F[j + 1].z};
                for (unsigned c = 0; c < 3; ++c)
                    direct[c] += categorical * sum / scores[j] * component[c];
            }
            std::array<double, 3> residual_mean{};
            for (unsigned survived = 0; survived < 2; ++survived) {
                const double probability = survived ? survival : 1 - survival;
                for (unsigned slot = 0; slot < 5; ++slot) {
                    if (ds::reused(slot) || (slot >= 3 && !survived))
                        continue;
                    const ep::XYZ chart{F[slot].x * h[slot], F[slot].y * h[slot],
                                        F[slot].z * h[slot]};
                    const auto r =
                        ds::residual(chart, a[slot], ep::reuse::decompose_positive(h[slot]));
                    need(r.status == ep::Status::ok, "Residual evaluation");
                    const float result[3] = {r.value.x, r.value.y, r.value.z};
                    const float physical[3] = {F[slot].x, F[slot].y, F[slot].z};
                    for (unsigned c = 0; c < 3; ++c) {
                        residual_mean[c] += probability * result[c];
                        wrong_no_survival[c] += .5 * probability * physical[c];
                    }
                }
            }
            for (unsigned c = 0; c < 3; ++c) {
                expectation[c] += .5 * (direct[c] + residual_mean[c]);
                for (auto f : F) {
                    const float component[3] = {f.x, f.y, f.z};
                    truth[c] += .5 * component[c];
                }
                wrong_no_survival[c] += .5 * direct[c];
            }
        }
        for (unsigned c = 0; c < 3; ++c)
            need(std::abs(expectation[c] - truth[c]) < 2e-6, "Split mean lost contribution");
        need(std::abs(wrong_no_survival[0] - truth[0]) > 1,
             "Negative roulette control ineffective");
        need(ds::residual({}, 1, {.5f, 1}).status == ep::Status::ok,
             "Physical zero residual failed");
        need(ds::residual({1, 2, 3}, 0, {.5f, 1}).status != ep::Status::ok,
             "Zero survival accepted");
        // Exactly enumerate a handoff after discovery and a second ordinary
        // roulette gate. Only survivors continue, and each gate is compensated
        // once. The continuation probability may depend on compensated beta.
        for (float a : {.25f, .75f}) {
            const auto handoff = ds::compensate(3.f, a);
            need(handoff.status == ep::Status::ok, "Survival handoff failed");
            const float b = handoff.value > 8 ? .5f : .25f;
            const double expected = double(a) * b * handoff.value / b;
            need(std::abs(expected - 3) < 1e-6, "Handoff plus ordinary roulette lost mean");
            need(std::abs(double(a) * b * handoff.value / a / b - 3) > .5,
                 "Double compensation negative control ineffective");
        }
        for (float probability : {1.f, .5f, .25f}) {
            const float tiny = std::ldexp(1.f, -140);
            const auto corrected = ds::compensate(tiny, probability);
            need(corrected.status == ep::Status::ok && corrected.value == tiny / probability,
                 "Representable subnormal handoff rejected or lost");
            need(ds::compensate(-tiny, probability).status != ep::Status::ok,
                 "Negative subnormal handoff accepted");
        }
        need(ds::compensate(0, .25f).status == ep::Status::ok, "Black handoff rejected");
        need(ds::compensate(1, 0).status != ep::Status::ok, "Zero survival handoff accepted");
        rypath::AreaPathDomainContext all, split;
        split.direct_split = 1;
        need(!rypath::same_area_path_domain_context(all, split), "History split identity omitted");
        std::cout << "Direct split slot, signed mean, roulette, chart-density and context controls "
                     "pass\n";
        return 0;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
