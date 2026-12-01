// SPDX-License-Identifier: GPL-3.0-only
#include "geometry_reference.hpp"
#include "geometry_wire.h"
#include "metal_execution.hpp"
#include "metal_geometry_access.hpp"
#include "stable_intersector_probe_wire.h"
#include <array>
#include <bit>
#include <cmath>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

namespace {
using namespace rypath;
namespace w = geometry_wire;
namespace probe = stable_intersector_probe;
void need(bool ok, const std::string &why) {
    if (!ok)
        throw std::runtime_error(why);
}
void available(GeometryStatus status, const std::string &why) {
#ifdef RYPATH_ALLOW_NO_METAL_DEVICE
    if (status == GeometryStatus::no_device)
        throw 77;
#endif
#ifdef RYPATH_ALLOW_NO_METAL_RAY_TRACING
    if (status == GeometryStatus::no_ray_tracing)
        throw 77;
#endif
    need(status == GeometryStatus::success, why);
}
GeometryPoint transform(GeometryPoint p, const GeometryTransform &m, bool position) {
    const auto &v = m.values;
    return {v[0] * p.x + v[1] * p.y + v[2] * p.z + (position ? v[3] : 0),
            v[4] * p.x + v[5] * p.y + v[6] * p.z + (position ? v[7] : 0),
            v[8] * p.x + v[9] * p.y + v[10] * p.z + (position ? v[11] : 0)};
}
GeometryMesh square() {
    return {{{-1, -1, 0}, {1, -1, 0}, {1, 1, 0}, {-1, 1, 0}}, {{0, 1, 2}, {0, 2, 3}}};
}
void show(const probe::Hit &h) {
    const auto words = std::bit_cast<std::array<std::uint32_t, 9>>(h);
    std::cout << '[' << std::hex;
    for (unsigned i = 0; i < words.size(); ++i)
        std::cout << (i ? "," : "") << "0x" << words[i];
    std::cout << ']' << std::dec;
}
unsigned run_case(const std::filesystem::path &library, unsigned fixture,
                  const GeometryTransform &matrix, unsigned matrix_index) {
    auto mesh = square();
    if (fixture == 0)
        mesh.triangles.resize(1);
    if (fixture == 2)
        mesh.triangles.push_back(mesh.triangles[0]); // duplicate primitive, distinct ID
    if (fixture == 3) {
        // Coplanar overlap with distinct barycentrics as well as IDs.
        mesh.positions.insert(mesh.positions.end(),
                              {{-.75f, -.75f, 0}, {.75f, -.75f, 0}, {0, .75f, 0}});
        mesh.triangles.push_back({4, 5, 6});
    }
    if (fixture == 5) {
        mesh.positions.insert(mesh.positions.end(),
                              {{-1, -1, 1}, {1, -1, 1}, {1, 1, 1}, {-1, 1, 1}});
        mesh.triangles.push_back({4, 5, 6});
        mesh.triangles.push_back({4, 6, 7});
    }
    if (fixture == 6) {
        // Spatially distinct coplanar bounds force traversal ordering away from
        // primitive ID order while every ordinary center ray meets all layers.
        mesh.positions.clear();
        mesh.triangles.clear();
        for (unsigned j = 0; j < 128; ++j) {
            const float extent = .5f + float((j * 73u) % 128u) * .03125f;
            const auto n = static_cast<std::uint32_t>(mesh.positions.size());
            mesh.positions.insert(mesh.positions.end(),
                                  {{-extent, -extent, 0}, {extent, -extent, 0}, {0, extent, 0}});
            mesh.triangles.push_back({n, n + 1, n + 2});
        }
    }
    GeometryData geometry{{mesh}, {{0, matrix}}};
    if (fixture == 4)
        geometry.instances.push_back({0, matrix}); // coincident instances, distinct ID
    if (fixture == 7)
        for (unsigned j = 0; j < 64; ++j) {
            auto placement = matrix;
            const float scale = .5f + float((j * 37u) % 64u) * .0625f;
            for (unsigned row = 0; row < 3; ++row)
                for (unsigned col = 0; col < 3; ++col)
                    placement.values[row * 4 + col] *= scale;
            geometry.instances.push_back({0, placement});
        }
    auto built = build_metal_geometry(geometry, library, {IntersectionProfile::native});
    available(built.status, built.diagnostic);
    std::vector<GeometryRay> rays{
        {{.25f, -.25f, 3}, {0, 0, -2}}, // ordinary interior
        {{0, 0, 3}, {0, 0, -2}},        // shared diagonal
        {{1, 1, 3}, {0, 0, -2}},        // shared vertex
        {{.25f, -.25f, -3}, {0, 0, 2}}, // back face, no culling
        {{0, 0, 3}, {0, 0, -2}, 0, 1.5f},
        {{0, 0, 3}, {0, 0, -2}, 0, std::nextafter(1.5f, 0.f)},
        {{0, 0, 3}, {0, 0, -2}, 1.5f, 2},
        {{0, 0, 3}, {0, 0, -2}, std::nextafter(1.5f, 2.f), 2},
        {{2, 2, 3}, {0, 0, -2}},
        {{0, 0, 3}, {1, 0, 0}},
        {{-.75f, .125f, .001f}, {.5f, 0, -.001f}},
        {{-.75f, -.25f, .001f}, {.5f, 0, -.001f}},
        {{0, 0, 0}, {1, -0.f, 0}},
        {{0, 0, 0}, {-0.f, 1, -0.f}},
        {{.25f, -.25f, 3}, {-0.f, 0, -2}, -0.f, INFINITY},
    };
    std::uint32_t stream = 0x6a09e667u;
    for (unsigned i = 0; i < 64; ++i) {
        const auto next = [&]() {
            stream = stream * 1664525u + 1013904223u;
            return float(stream >> 8) * 0x1p-24f;
        };
        const float x = 2.4f * next() - 1.2f, y = 2.4f * next() - 1.2f;
        rays.push_back({{x, y, 3}, {.13f, .07f, -2}});
    }
    std::vector<w::Ray> input;
    for (auto r : rays) {
        r.origin = transform(r.origin, matrix, true);
        r.direction = transform(r.direction, matrix, false);
        input.push_back({{r.origin.x, r.origin.y, r.origin.z},
                         {r.direction.x, r.direction.y, r.direction.z},
                         r.t_min,
                         r.t_max});
    }
    const auto invalid_begin = input.size();
    for (unsigned kind = 0; kind < 10; ++kind) {
        auto r = input[0];
        switch (kind) {
        case 0:
            r.origin[0] = NAN;
            break;
        case 1:
            r.direction[0] = r.direction[1] = r.direction[2] = 0;
            break;
        case 2:
            r.t_min = -1;
            break;
        case 3:
            r.t_max = NAN;
            break;
        case 4:
            r.direction[0] = std::numeric_limits<float>::denorm_min();
            break;
        case 5:
            r.origin[1] = INFINITY;
            break;
        case 6:
            r.t_min = INFINITY;
            r.t_max = 1;
            break;
        case 7:
            r.t_min = 2;
            r.t_max = 1;
            break;
        case 8:
            r.t_min = std::numeric_limits<float>::denorm_min();
            break;
        case 9:
            r.t_max = std::numeric_limits<float>::denorm_min();
            break;
        }
        input.push_back(r);
    }
    auto &scene = *built.scene;
    auto device = MetalGeometryAccess::device(scene);
    std::string why;
    auto lib = metal::load_library(device, library, why);
    need(lib != nil, why);
    auto constants = [[MTLFunctionConstantValues alloc] init];
    const bool native = true;
    [constants setConstantValue:&native type:MTLDataTypeBool atIndex:21];
    auto callback = metal::load_function(lib, @"rypath_stable_triangle", why);
    need(callback != nil, why);
    auto pipeline = metal::load_pipeline(device, lib, @"rypath_stable_intersector_probe", why,
                                         callback, constants);
    need(pipeline != nil, why);
    auto table = metal::make_intersection_table(pipeline, callback, why);
    need(table != nil, why);
    const auto count = static_cast<std::uint32_t>(input.size());
    auto source = [device newBufferWithBytes:input.data()
                                      length:input.size() * sizeof(w::Ray)
                                     options:MTLResourceStorageModeShared];
    auto output = [device newBufferWithLength:(count + 4) * sizeof(probe::Pair)
                                      options:MTLResourceStorageModeShared];
    need(source && output, "Closest probe buffers");
    std::memset(output.contents, 0xa5, output.length);
    auto command = [MetalGeometryAccess::queue(scene) commandBuffer];
    auto encoder = [command computeCommandEncoder];
    need(command && encoder, "Closest probe command");
    [encoder setComputePipelineState:pipeline];
    MetalGeometryAccess::bind(scene, encoder, 0);
    [encoder setBuffer:source offset:0 atIndex:1];
    [encoder setBuffer:output offset:0 atIndex:2];
    [encoder setBytes:&count length:sizeof(count) atIndex:3];
    [encoder setIntersectionFunctionTable:table atBufferIndex:4];
    [encoder dispatchThreads:MTLSizeMake(count + 4, 1, 1)
        threadsPerThreadgroup:MTLSizeMake(32, 1, 1)];
    [encoder endEncoding];
    const auto error = metal::complete(command, "stable callback differential");
    need(error.empty(), error);
    unsigned failures = 0, oracle_checks = 0, calls = 0, equal_offers = 0, equal_replacements = 0;
    const auto result = static_cast<const probe::Pair *>(output.contents);
    for (unsigned i = 0; i < count; ++i) {
        calls += result[i].calls;
        equal_offers += result[i].equal_offers;
        equal_replacements += result[i].equal_replacements;
        if (i >= invalid_begin)
            need(result[i].query.valid == 0, "Invalid-ray query witness must fail");
        // The independent world-space double oracle uses open endpoints. Check
        // ordinary interiors/misses across every transform; endpoint, shared-edge,
        // coplanar and grazing rays remain the strict native differential above.
        if (i < invalid_begin && (i == 0 || i == 3 || i == 8 || i == 9 || i == 14 || i >= 15)) {
            const auto &r = input[i];
            GeometryRay world{{r.origin[0], r.origin[1], r.origin[2]},
                              {r.direction[0], r.direction[1], r.direction[2]},
                              r.t_min,
                              r.t_max};
            const auto expected = test::reference_closest(geometry, world);
            for (const auto &h : {result[i].query, result[i].callback, result[i].unpruned}) {
                const float u = std::bit_cast<float>(h.u), v = std::bit_cast<float>(h.v);
                GeometryHit actual{
                    h.type != 0,      0, h.instance, h.primitive, std::bit_cast<float>(h.distance),
                    {1 - u - v, u, v}};
                test::GeometryErrors errors;
                const auto diagnostic =
                    test::compare_closest(geometry, world, expected, actual, errors);
                need(diagnostic.empty(), "Oracle fixture=" + std::to_string(fixture) +
                                             " transform=" + std::to_string(matrix_index) +
                                             " ray=" + std::to_string(i) + ": " + diagnostic);
                ++oracle_checks;
            }
        }
        if (std::memcmp(&result[i].query, &result[i].callback, sizeof(probe::Hit)) == 0)
            continue;
        ++failures;
        std::cout << "MISMATCH fixture=" << fixture << " transform=" << matrix_index << " ray=" << i
                  << " query=";
        show(result[i].query);
        std::cout << " callback=";
        show(result[i].callback);
        std::cout << " unpruned=";
        show(result[i].unpruned);
        std::cout << " ray=[" << std::hexfloat;
        for (float x : input[i].origin)
            std::cout << x << ',';
        for (float x : input[i].direction)
            std::cout << x << ',';
        std::cout << input[i].t_min << ',' << input[i].t_max << ']' << std::defaultfloat;
        std::cout << " query_winner_seen=" << result[i].watch_seen << " query_winner_callback_t=0x"
                  << std::hex << result[i].watch_distance << std::dec << '\n';
    }
    const auto guard =
        static_cast<const unsigned char *>(output.contents) + count * sizeof(probe::Pair);
    for (unsigned i = 0; i < 4 * sizeof(probe::Pair); ++i)
        need(guard[i] == 0xa5, "Closest probe guard");
    std::cout << "Fixture " << fixture << " transform " << matrix_index << ": " << count
              << " rays, " << oracle_checks << " independent oracle checks, " << failures
              << " full-field mismatches, callbacks=" << calls << " equal_offers=" << equal_offers
              << " equal_replacements=" << equal_replacements << "\n";
    return failures;
}
} // namespace
int main(int argc, char **argv) {
    @autoreleasepool {
        try {
            need(argc == 2 || (argc == 3 && std::string(argv[2]) == "--baseline"),
                 "Usage: rypath_stable_intersector_probe metallib [--baseline]");
            const unsigned fixture_count = argc == 3 ? 6 : 8;
            const std::array<GeometryTransform, 4> transforms{
                {{},
                 {{-1, 0, 0, 8, 0, 2, 0, -3, 0, 0, .5f, 2}},
                 {{1, .25f, 0, 0, 0, 1, .125f, 0, .25f, 0, 1, 0}},
                 {{0, 0, 2, 1, 1, 0, 0, 2, 0, .5f, 0, 3}}}};
            unsigned mismatches = 0;
            std::cout
                << "Fields: "
                   "type,instance,geometry,primitive,t_bits,u_bits,v_bits,valid,primitive_kind\n";
            for (unsigned fixture = 0; fixture < fixture_count; ++fixture)
                for (unsigned matrix = 0; matrix < transforms.size(); ++matrix)
                    mismatches += run_case(argv[1], fixture, transforms[matrix], matrix);
            std::cout << "SUMMARY rays=" << fixture_count * 4 * 89
                      << " full_field_mismatches=" << mismatches << '\n';
            need(mismatches == 0,
                 "Stable callback full-field mismatches: " + std::to_string(mismatches));
            return 0;
        } catch (int status) {
            return status;
        } catch (const std::exception &e) {
            std::cerr << e.what() << '\n';
            return 1;
        }
    }
}
