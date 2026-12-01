// SPDX-License-Identifier: GPL-3.0-only
#include "reconnection_mutation_shared.h"
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>
namespace {
namespace local = rypath_reconnection_mutation;
namespace er = rypath_enhanced_reservoir;
using N = er::Number;
void need(bool value, const char *message) {
    if (!value)
        throw std::runtime_error(message);
}
N number(long double value) {
    if (value == 0)
        return {0, 0};
    int exponent;
    const float fraction = std::frexp(float(value), &exponent);
    return {fraction, exponent};
}
long double real(N value) { return std::ldexp((long double)value.fraction, value.exponent); }
long double acceptance(const local::Prepared &p) {
    need(p.status == local::Status::ok, "Valid transition preparation");
    if (p.support_rejection)
        return 0;
    if (p.acceptance.decision.complete)
        return 1;
    const auto d = p.acceptance.smaller_ratio;
    return std::ldexp((long double)d.significand, -int(d.bit_count));
}
constexpr unsigned count = 32;
using Matrix = std::array<std::array<long double, count>, count>;
// Independent finite augmented film/lens/wavelength/pivot state. Latent film
// and lens remain part of the measure even if the contribution ignores them.
unsigned pivot(unsigned x) { return x & 3u; }
unsigned wavelength(unsigned x) { return (x >> 2) & 1u; }
unsigned lens(unsigned x) { return (x >> 3) & 1u; }
unsigned film(unsigned x) { return (x >> 4) & 1u; }
bool eligible(unsigned x) { return wavelength(x) == 0 && !(film(x) == 1 && pivot(x) == 3); }
long double mass(unsigned x) {
    constexpr unsigned cells[] = {1, 2, 3, 2};
    return cells[pivot(x)] / 64.L;
}
long double target(unsigned x) { return 1 + (7 * x) % 11; }
bool visible(unsigned a, unsigned b) {
    // One missing adjacent-link visibility certificate blocks the whole move.
    return !((pivot(a) == 0 && pivot(b) == 1) || (pivot(a) == 1 && pivot(b) == 0));
}
Matrix proposal(bool omit_selection = false) {
    Matrix q{};
    for (unsigned x = 0; x < count; ++x) {
        const long double spectral = eligible(x) && !omit_selection ? .5L : 1.L;
        for (unsigned f = 0; f < 2; ++f)
            for (unsigned l = 0; l < 2; ++l)
                for (unsigned w = 0; w < 2; ++w)
                    q[x][pivot(x) + 4 * w + 8 * l + 16 * f] += spectral / 8;
        if (eligible(x) && !omit_selection)
            for (unsigned delta : {1u, 3u}) {
                const unsigned y = (x & ~3u) | ((pivot(x) + delta) & 3u);
                q[x][visible(x, y) ? y : x] += .25L;
            }
    }
    return q;
}
local::Prepared prepare(const Matrix &q, unsigned x, unsigned y, long double weight = 1) {
    // Q is probability mass. The shared kernel expects densities in mu, so
    // nonuniform destination cell masses MUST appear in both directions.
    return local::prepare({number(weight), number(target(x)), number(target(y)),
                           number(q[x][y] / mass(y)), number(q[y][x] / mass(x))});
}
void finite_oracle() {
    const auto q = proposal();
    long double max_pair_error = 0;
    for (unsigned x = 0; x < count; ++x) {
        long double row = 0;
        for (unsigned y = 0; y < count; ++y) {
            row += q[x][y];
            if (q[x][y] == 0)
                continue;
            const auto p = prepare(q, x, y);
            const long double a = acceptance(p);
            if (q[y][x] == 0) {
                need(a == 0, "One-way local proposal rejects without retry");
                continue;
            }
            const long double reverse = acceptance(prepare(q, y, x));
            const long double ideal =
                std::min(1.L, target(y) * mass(y) * q[y][x] / (target(x) * mass(x) * q[x][y]));
            need(std::abs(a - ideal) < 2e-7L, "Represented MH agrees with independent ratio");
            const long double actual = mass(x) * q[x][y] * a * real(p.accepted_weight);
            const long double expected = mass(y) * q[y][x] * reverse;
            max_pair_error = std::max(max_pair_error, std::abs(actual - expected));
            need(std::abs(actual - expected) < 3e-9L, "Weighted pair-flow identity");
            const auto nonunit = prepare(q, x, y, 3.25L);
            need(std::abs(real(nonunit.accepted_weight) / 3.25L - real(p.accepted_weight)) < 5e-6L,
                 "Nonunit properly weighted input correction");
        }
        need(row == 1, "Actual state-dependent mixture has unit row mass");
    }
    // Enumerate all accepted/rejected branches from a nonstationary properly
    // weighted start, retaining distinct weights rather than averaging them.
    struct Node {
        unsigned state;
        long double probability;
        N weight;
    };
    std::vector<Node> nodes;
    for (unsigned x = 0; x < count; ++x) {
        const long double probability = (x + 1) / 528.L;
        nodes.push_back({x, probability, number(mass(x) / probability)});
    }
    for (unsigned step = 0; step <= 4; ++step) {
        if (step != 3) {
            std::array<long double, count> weighted{};
            long double signed_value = 0, expected_signed = 0;
            for (const auto &node : nodes)
                weighted[node.state] += node.probability * real(node.weight);
            for (unsigned x = 0; x < count; ++x) {
                need(std::abs(weighted[x] - mass(x)) < 2e-7L,
                     "0/1/2/4-step weighted indicator expectation");
                const long double h = (x & 1u) ? -3.L - lens(x) : 2.L + film(x);
                signed_value += h * weighted[x];
                expected_signed += h * mass(x);
            }
            need(std::abs(signed_value - expected_signed) < 2e-6L,
                 "0/1/2/4-step signed contribution expectation");
        }
        if (step == 4)
            break;
        std::vector<Node> next;
        for (const auto &node : nodes) {
            long double rejection = 0;
            for (unsigned y = 0; y < count; ++y) {
                if (q[node.state][y] == 0)
                    continue;
                const auto p = prepare(q, node.state, y, real(node.weight));
                const long double a = acceptance(p);
                if (a != 0)
                    next.push_back({y, node.probability * q[node.state][y] * a, p.accepted_weight});
                rejection += q[node.state][y] * (1 - a);
            }
            if (rejection != 0)
                next.push_back({node.state, node.probability * rejection, node.weight});
        }
        nodes = std::move(next);
    }
    // Negative controls use the ACTUAL sampling Q but wrong acceptance/weights.
    long double missing_weight_error = 0, missing_selection_error = 0, missing_mass_error = 0;
    const auto wrong_q = proposal(true);
    for (unsigned y = 0; y < count; ++y) {
        long double raw = 0;
        for (unsigned x = 0; x < count; ++x) {
            if (q[x][y] == 0)
                continue;
            const auto p = prepare(q, x, y);
            raw += mass(x) * q[x][y] * acceptance(p);
            if (x == y)
                for (unsigned z = 0; z < count; ++z)
                    if (q[x][z] != 0)
                        raw += mass(x) * q[x][z] * (1 - acceptance(prepare(q, x, z)));
        }
        // Test pair flow directly for malformed models; rejection cannot repair
        // a mismatch between opposite accepted weighted flows.
        missing_weight_error = std::max(missing_weight_error, std::abs(raw - mass(y)));
        for (unsigned x = 0; x < count; ++x) {
            if (q[x][y] == 0 || q[y][x] == 0 || pivot(x) != pivot(y))
                continue;
            const auto bad = prepare(wrong_q, x, y);
            const auto reverse = prepare(wrong_q, y, x);
            const long double flow =
                mass(x) * q[x][y] * acceptance(bad) * real(bad.accepted_weight);
            const long double opposite = mass(y) * q[y][x] * acceptance(reverse);
            missing_selection_error = std::max(missing_selection_error, std::abs(flow - opposite));
        }
    }
    // Mass controls also need edges across pivot cells (the spectral edges above
    // deliberately keep a pivot fixed).
    for (unsigned x = 0; x < count; ++x)
        for (unsigned y = 0; y < count; ++y)
            if (q[x][y] != 0 && q[y][x] != 0) {
                const auto a = local::prepare({number(1), number(target(x)), number(target(y)),
                                               number(q[x][y]), number(q[y][x])});
                const auto b = local::prepare({number(1), number(target(y)), number(target(x)),
                                               number(q[y][x]), number(q[x][y])});
                missing_mass_error =
                    std::max(missing_mass_error,
                             std::abs(mass(x) * q[x][y] * acceptance(a) * real(a.accepted_weight) -
                                      mass(y) * q[y][x] * acceptance(b)));
            }
    need(missing_weight_error > .005L, "Omitted UCW correction negative control detects bias");
    need(missing_selection_error > .0001L, "Omitted component selection detects broken flow");
    need(missing_mass_error > .001L, "Omitted chart cell mass detects broken flow");
    std::cout << "maximum finite pair-flow error " << double(max_pair_error)
              << "; negative controls " << double(missing_weight_error) << ", "
              << double(missing_selection_error) << ", " << double(missing_mass_error) << '\n';
}
void boundaries() {
    const N one = number(1), zero{0, 0};
    auto p = local::prepare({one, number(3), number(1), one, one});
    need(local::finish(p).status == local::Status::incomplete, "Incomplete MH decision fails");
    // Exact dyadic threshold represented by the shared decision. Below accepts;
    // equality rejects. This supplies independent integer boundary entropy.
    const auto d = p.acceptance.smaller_ratio;
    need(d.bit_count <= 32, "Bounded decision fixture");
    const auto threshold = d.significand << (32 - d.bit_count);
    auto equal = p;
    need(local::feed_random_word(p, threshold - 1) == local::Status::ok &&
             local::finish(p).accepted,
         "Below represented threshold accepts");
    need(local::feed_random_word(equal, threshold) == local::Status::ok &&
             !local::finish(equal).accepted && er::same(local::finish(equal).weight, one),
         "Threshold equality rejects and preserves weight");
    for (const auto input : {local::Transition{one, one, zero, one, one},
                             local::Transition{one, one, one, one, zero}}) {
        const auto r = local::finish(local::prepare(input));
        need(r.status == local::Status::ok && !r.accepted && er::same(r.weight, one) &&
                 r.words_used == 0,
             "Zero target/reverse support is complete deterministic rejection");
    }
    need(local::prepare({one, one, one, zero, one}).status == local::Status::invalid_domain,
         "Impossible generated zero-forward proposal is error");
    need(local::prepare({zero, one, one, one, one}).status == local::Status::invalid_weight,
         "Invalid incoming weight is error");
    need(local::prepare({one, zero, one, one, one}).status == local::Status::invalid_target,
         "Invalid incoming target is error");
    const auto mixed = local::mixture_density(true, number(.25L), number(.5L));
    need(mixed.status == er::Status::ok && real(mixed.value) == .375L &&
             real(local::mixture_density(false, number(.25L), number(.5L)).value) == .25L,
         "50/50 mixture retains both component densities");
    const auto large_mixture = local::mixture_density(true, {.75f, 4096}, {.75f, 4096});
    need(large_mixture.status == er::Status::ok && er::same(large_mixture.value, {.75f, 4096}),
         "Representable mixture does not preflight its unhalved sum");
    for (int exponent : {-4096, 4096}) {
        auto shifted = local::prepare(
            {one, {.5f, exponent}, {.5f, exponent}, {.5f, exponent}, {.5f, exponent}});
        const auto result = local::finish(shifted);
        need(result.status == local::Status::ok && result.accepted && result.words_used == 0 &&
                 er::same(result.weight, one),
             "Common out-of-range score exponents cancel before serialization");
    }
    for (int exponent : {-4096, 4096}) {
        auto ratio = local::prepare({one,
                                     {.5f, exponent},
                                     {.5f, exponent - (exponent > 0 ? 1 : -1)},
                                     {.5f, exponent},
                                     {.5f, exponent}});
        need(ratio.status == local::Status::ok &&
                 local::feed_random_word(ratio, 0) == local::Status::ok,
             "Unequal out-of-range scores preserve ratio after common rescaling");
        const auto result = local::finish(ratio);
        need(result.status == local::Status::ok && result.accepted &&
                 real(result.weight) == (exponent > 0 ? 2.L : .5L) &&
                 result.words_used == (exponent > 0 ? 1u : 0u),
             "Rescaled uphill/downhill outcomes return actual corrected weight");
    }
    auto uphill = local::prepare({number(3), number(1), number(2), one, one});
    const auto up = local::finish(uphill);
    need(up.status == local::Status::ok && up.accepted && up.words_used == 0 &&
             real(up.weight) == 1.5L,
         "Completed uphill branch returns corrected UCW without entropy");
    auto downhill = local::prepare({number(3), number(2), number(1), one, one});
    need(local::feed_random_word(downhill, 0) == local::Status::ok,
         "Downhill accepted branch consumes strict-threshold entropy");
    const auto down = local::finish(downhill);
    need(down.status == local::Status::ok && down.accepted && down.words_used == 1 &&
             real(down.weight) == 6.L,
         "Completed downhill branch returns corrected UCW and actual word count");
    // Exponent-separated actual acceptance survives a ratio outside FLOAT.
    auto cancellable = local::prepare({{.5f, -1000}, {.5f, 2000}, {.5f, -2000}, one, one});
    need(cancellable.status == local::Status::ok && cancellable.accepted_weight.exponent == 3000,
         "Exponent-separated correction preserves representable final weight");
    for (unsigned word = 0; !cancellable.acceptance.decision.complete; ++word) {
        need(word < er::maximum_random_words &&
                 local::feed_random_word(cancellable, 0) == local::Status::ok,
             "Long represented probability decision");
    }
    need(local::finish(cancellable).accepted && local::finish(cancellable).words_used > 100,
         "Rare nonzero acceptance survives beyond FLOAT range");
    const auto extreme = local::prepare({{.5f, 3000}, {.5f, 1000}, {.5f, -1000}, one, one});
    need(extreme.status == local::Status::arithmetic_failure,
         "Unrepresentable accepted weight fails preflight, never becomes MH rejection");
}
void geometry_counterexample() {
    // Pivot (0,0,0), successor (0,0,1), stored world omega (0,0,1).
    // Moving only pivot UV to x=1/8 traces to (1/8,0,1), not the fixed successor.
    const float moved_pivot_x = .125f, omega_x = 0, omega_z = 1;
    const float successor_x = moved_pivot_x + omega_x / omega_z;
    need(successor_x != 0, "Pivot-UV/world-direction record does not hold suffix fixed");
    // Even replacing omega by the direction to the old successor does not own
    // its coordinate: ordinary FLOAT direction/plane intersection can drift.
    const float source_x = 0x1p-5f, source_y = 0x1.6p-2f, successor_y = .7f;
    const float dx = .3f - source_x, dy = successor_y - source_y;
    const float norm = std::sqrt(dx * dx + dy * dy + 1.f);
    const float wx = dx / norm, wy = dy / norm, wz = 1.f / norm;
    const float traced_x = source_x + wx / wz, traced_y = source_y + wy / wz;
    need(traced_x != .3f || traced_y != successor_y,
         "Direction-only successor reconstruction is not bitwise owned UV");
}
} // namespace
int main() {
    try {
        finite_oracle();
        boundaries();
        geometry_counterexample();
        std::cout
            << "Experimental local transition, signed weighted measure and support checks pass\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
