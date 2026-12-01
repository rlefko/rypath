// SPDX-License-Identifier: GPL-3.0-only
#include "frame_sampling_identity.hpp"
#include "selective_reuse_shared.h"
#include "surface_pair_shared.h"
#include <iostream>
#include <stdexcept>
using namespace rypath_selective;
void need(bool b, const char *s) {
    if (!b)
        throw std::runtime_error(s);
}
void check_surface_pairs() {
    namespace sp = rypath_surface_pair;
    for (Word width : {1u, 17u, 49u}) {
        constexpr Word height = 37;
        for (Word offset : {0u, 3u, 47u}) {
            for (Word dir = 1; dir <= 4; ++dir) {
                for (Word p = 0; p < width * height; ++p) {
                    const auto c = sp::cell(p, width, height, dir, offset, offset + 1);
                    need(c.pixels[c.corner] == p, "quartet preserves pixel at cropped edges");
                    sp::Quartet q{};
                    for (Word i = 0; i < 4; ++i) {
                        const auto id = c.pixels[i];
                        if (id == sp::em::absent)
                            continue;
                        const auto r = sp::cell(id, width, height, dir, offset, offset + 1);
                        for (Word j = 0; j < 4; ++j)
                            need(c.pixels[j] == r.pixels[j], "quartet order agrees at both ends");
                        auto &g = q.g[i];
                        g.status = sp::em::finite;
                        g.pixel_footprint = 1;
                        g.geometric_normal.z = 1;
                        const auto row = id / width;
                        g.camera_relative_position = {float(id % width), float(row), 0};
                    }
                    const auto dst = sp::donor(q, c.corner);
                    need(c.pixels[dst] != sp::em::absent && sp::donor(q, dst) == c.corner,
                         "all cropped guide-generated maps are involutions");
                }
            }
        }
    }
    sp::Quartet q{};
    for (Word i = 0; i < 4; ++i) {
        auto &g = q.g[i];
        g.status = sp::em::finite;
        g.geometric_normal.z = 1;
        g.pixel_footprint = 1;
        g.material = i & 1u;
    }
    need(sp::donor(q, 0) == 2 && sp::donor(q, 1) == 3, "compatible materials decide pairing");
    q.g[2].camera_relative_position.z = 8;
    need(sp::donor(q, 0) == 0 && sp::donor(q, 2) == 2, "disconnected planes retain singletons");
    q.g[3].status = sp::em::sky;
    need(sp::donor(q, 1) == 1 && sp::donor(q, 3) == 3, "unsupported pairs are singletons");
}
int main() {
    try {
        check_surface_pairs();
        for (auto m : {Mode::eighth, Mode::quarter, Mode::half_coverage}) {
            unsigned count = 0;
            for (unsigned y = 0; y < 47; ++y)
                for (unsigned x = 0; x < 960; ++x)
                    count += fixed(m, x, y);
            need(count == 960u * 47u /
                              (m == Mode::eighth    ? 8u
                               : m == Mode::quarter ? 4u
                                                    : 2u),
                 "balanced density");
            for (unsigned x = 0; x < 960; ++x) {
                const unsigned y = 17, partner = x ^ 31u;
                const bool a = fixed(m, x, y), b = fixed(m, partner, y);
                const unsigned f = edge(a, b) ? partner : x;
                const unsigned r = edge(b, a) ? x : partner;
                need(f == x || r == x, "admitted edge reciprocal");
                need(edge(a, b) == edge(b, a), "symmetric domain restriction");
            }
        }
        for (bool a : {false, true})
            for (bool b : {false, true})
                need(edge(a, b) == (a && b), "singleton closure");
        for (auto current :
             {Mode::full, Mode::eighth, Mode::quarter, Mode::half_coverage, Mode::guide})
            for (auto previous :
                 {Mode::full, Mode::eighth, Mode::quarter, Mode::half_coverage, Mode::guide}) {
                need(!history_allowed(current, previous, true, false),
                     "epoch transition resets history");
                need(history_allowed(current, previous, true, true) == (current == previous),
                     "mask policy transition resets history");
                if (current != Mode::full)
                    need(!history_allowed(current, previous, false, true),
                         "camera/context transition resets selective history");
            }
        for (auto m : {Mode::eighth, Mode::quarter, Mode::half_coverage}) {
            need(!history_allowed(m, m, true, true, 1, 64), "layout transition resets history");
            unsigned selected = 0;
            for (unsigned y = 0; y < 540; ++y)
                for (unsigned x = 0; x < 960; ++x)
                    selected += fixed(m, x, y, 64);
            need(selected == (m == Mode::eighth    ? 65024u
                              : m == Mode::quarter ? 130048u
                                                   : 260096u),
                 "partial block coverage counted exactly");
        }
        need(!valid_tile(0) && !valid_tile(16) && valid_tile(64), "only declared layouts admitted");
        // Exercise the first invalid policy word from a host/shader configuration.
        // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
        need(!valid(Mode(5)), "invalid policy");
        auto base = rypath::frame_benchmark::sampling_source_identity("physical", false, false);
        need(base == "physical", "default identity stable");
        const auto collector = rypath::frame_benchmark::sampling_source_identity(
            "physical", false, false, "full", true, false, 1, true);
        need(collector != rypath::frame_benchmark::sampling_source_identity(
                              "physical", false, false, "full", true, false),
             "Collector identity must distinguish the ordinary-path direct policy");
        need(rypath::frame_benchmark::sampling_source_identity("physical", false, false,
                                                               "eighth") != base,
             "mask identity bound");
        auto direct = rypath::frame_benchmark::sampling_source_identity("physical", false, false,
                                                                        "eighth", true, false);
        auto compact = rypath::frame_benchmark::sampling_source_identity("physical", false, false,
                                                                         "eighth", true, true);
        need(compact != direct && direct != base, "direct execution policies bound");
        need(rypath::frame_benchmark::sampling_source_identity("physical", false, false, "eighth",
                                                               false, false, 64) !=
                 rypath::frame_benchmark::sampling_source_identity("physical", false, false,
                                                                   "eighth", false, false, 1),
             "layout binds sampling identity");
        std::cout << "selective routing controls passed\n";
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
