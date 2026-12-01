// SPDX-License-Identifier: GPL-3.0-only
#include "frame_session_test_access.hpp"
#include "frame_texture_graphs.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <iostream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string_view>
namespace {
using namespace rypath;
void need(bool ok, const std::string &message) {
    if (!ok)
        throw std::runtime_error(message);
}
RenderScene fixture() {
    RenderScene scene;
    scene.model = RenderModel::pbrt;
    scene.spectral_transport = SpectralTransport::hero;
    scene.max_depth = 4;
    scene.raster_camera = RasterCamera{{}, {-.05f, -.05f, 1}, {.1f, 0, 0}, {0, .1f, 0}};
    SpectralMaterial material;
    material.kind = SpectralMaterialKind::constant;
    material.constant = .6f;
    scene.materials.push_back(material);
    GeometryMesh mesh;
    mesh.positions = {{-8, -8, 3}, {8, -8, 3}, {8, 8, 3}, {-8, 8, 3}};
    mesh.triangles = {{0, 2, 1}, {0, 3, 2}};
    scene.geometry.meshes.push_back(std::move(mesh));
    scene.geometry.instances.push_back({0, {}});
    scene.instance_materials.push_back(0);
    scene.instance_emissions.push_back(no_area_emission);
    scene.instance_surface_transforms.emplace_back();
    scene.environment.fill(.2f);
    PointLight light;
    light.position = {.75f, .5f, 1};
    light.intensity.fill(4);
    scene.point_lights.push_back(light);
    return scene;
}
void exact_capture(const FrameCapture &a, const FrameCapture &b) {
    need(a.status == GeometryStatus::success && b.status == GeometryStatus::success,
         "Capture failed: " + a.diagnostic + " " + b.diagnostic);
    need(a.width == b.width && a.height == b.height && a.raw_xyz.size() == b.raw_xyz.size(),
         "Capture population differs");
    for (std::size_t pixel = 0; pixel < a.raw_xyz.size(); ++pixel)
        for (unsigned channel = 0; channel < 3; ++channel) {
            const auto x = a.raw_xyz[pixel][channel], y = b.raw_xyz[pixel][channel];
            need(std::isfinite(x) && std::isfinite(y) &&
                     std::bit_cast<std::uint32_t>(x) == std::bit_cast<std::uint32_t>(y),
                 "First raw mismatch pixel=" + std::to_string(pixel) +
                     " channel=" + std::to_string(channel) +
                     " generic_bits=" + std::to_string(std::bit_cast<std::uint32_t>(x)) +
                     " typed_bits=" + std::to_string(std::bit_cast<std::uint32_t>(y)));
        }
}
void selected_history(const EnhancedSessionSnapshot &a, const EnhancedSessionSnapshot &b) {
    need(a.status == GeometryStatus::success && b.status == GeometryStatus::success,
         "Enhanced snapshot failed: " + a.diagnostic + " " + b.diagnostic);
    need(a.history.size() == b.history.size() && a.front_bank == b.front_bank &&
             a.serial == b.serial && a.generation == b.generation,
         "History publication mismatch");
    const auto bits = [](float x) { return std::bit_cast<std::uint32_t>(x); };
    for (std::size_t pixel = 0; pixel < a.history.size(); ++pixel) {
        const auto &x = a.history[pixel], &y = b.history[pixel];
        need(x.valid == y.valid, "Selected validity mismatch");
        if (!x.valid)
            continue;
        need(x.selected_slot == y.selected_slot && x.confidence == y.confidence &&
                 x.record.bank == y.record.bank && x.record.pixel == y.record.pixel &&
                 bits(x.normalizer) == bits(y.normalizer) && bits(x.target) == bits(y.target) &&
                 bits(x.target_h_fraction) == bits(y.target_h_fraction) &&
                 x.target_h_exponent == y.target_h_exponent &&
                 x.normalizer_exponent == y.normalizer_exponent &&
                 x.target_exponent == y.target_exponent && bits(x.xyz.x) == bits(y.xyz.x) &&
                 bits(x.xyz.y) == bits(y.xyz.y) && bits(x.xyz.z) == bits(y.xyz.z),
             "Selected reservoir scalar mismatch");
        need(x.payload.version == y.payload.version &&
                 x.payload.wavelength == y.payload.wavelength &&
                 std::equal(std::begin(x.payload.tail_key), std::end(x.payload.tail_key),
                            std::begin(y.payload.tail_key)) &&
                 std::equal(std::begin(x.payload.film), std::end(x.payload.film),
                            std::begin(y.payload.film)) &&
                 std::equal(std::begin(x.payload.lens), std::end(x.payload.lens),
                            std::begin(y.payload.lens)),
             "Selected replay payload mismatch");
        if (enhanced_wire::valid(x.record, static_cast<std::uint32_t>(a.history.size()))) {
            const auto index = x.record.bank * a.history.size() + x.record.pixel;
            const auto &r = a.records.at(index), &t = b.records.at(index);
            need(r.version == t.version && r.tag == t.tag && r.light_id == t.light_id &&
                     r.event_ordinal == t.event_ordinal && r.instance == t.instance &&
                     r.primitive == t.primitive && r.kind == t.kind && r.reserved == t.reserved &&
                     std::equal(std::begin(r.coordinate_bits), std::end(r.coordinate_bits),
                                std::begin(t.coordinate_bits)),
                 "Selected owned light record mismatch");
        }
    }
}

RenderScene leaves(bool image) {
    auto scene = fixture();
    namespace g = texture_graph_wire;
    scene.texture_graph.nodes = {
        {.type = g::spectrum, .values = {.4f}}, {.values = {.5f}}, {.values = {1}}};
    auto &material = scene.materials[0];
    material.kind = SpectralMaterialKind::texture_graph;
    material.constant = 0;
    material.texture_root = 0;
    material.bump_root = 1;
    scene.instance_alpha_roots = {2};
    if (image) {
        scene.geometry.meshes[0].uvs = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
        DecodedImage pixels{.width = 4, .height = 4, .sample_format = ImageSampleFormat::float32};
        for (unsigned y = 0; y < 4; ++y)
            for (unsigned x = 0; x < 4; ++x)
                pixels.floating_rgb.insert(
                    pixels.floating_rgb.end(),
                    {.12f + .03f * x, .17f + .02f * y, .21f + .01f * (x + y)});
        auto pyramid = build_image_pyramid(pixels, ImageEncoding::linear, ImageWrap::repeat);
        need(pyramid.value.has_value(), pyramid.diagnostic);
        scene.image_textures.push_back(
            {.image = std::make_shared<ImagePyramid>(std::move(*pyramid.value)),
             .filter = ImageFilter::ewa});
        for (auto &node : scene.texture_graph.nodes) {
            node.kind = g::image;
            node.payload[0] = 0;
            node.mapping.values[0] = 53.7f;
            node.mapping.values[1] = -41.3f;
            node.mapping.values[2] = .17f;
            node.mapping.values[3] = -.23f;
        }
        material.scattering = ScatteringKind::coated_diffuse;
        material.eta.knots = {{360, 1.5f}, {830, 1.5f}};
        material.eta.extend_endpoints = true;
        material.u_roughness_root = material.v_roughness_root = 1;
    }
    scene.instance_texture_frames.resize(1);
    const auto &surface = scene.instance_surface_transforms[0];
    need(prepare_texture_triangle_frames(scene.geometry.meshes[0], surface.shape, surface.placement,
                                         scene.instance_texture_frames[0])
             .empty(),
         "Texture frames");
    need(validate_render_scene(scene).empty(), validate_render_scene(scene));
    return scene;
}
void proof_controls() {
    FrameConfig c;
    auto leaf = leaves(false);
    need(frame_proves_leaf_texture_graphs(leaf, c), "Leaf graph rejected");
    need(!frame_proves_leaf_texture_graphs(fixture(), c), "Empty graph admitted");
    auto composite = leaf;
    composite.texture_graph.nodes.push_back({.kind = texture_graph_wire::scale,
                                             .type = texture_graph_wire::spectrum,
                                             .children = {0, 1}});
    need(validate_render_scene(composite).empty(), "Composite fixture invalid");
    need(!frame_proves_leaf_texture_graphs(composite, c), "Dormant composite admitted");
    for (unsigned test = 0; test < 11; ++test) {
        auto scene = leaf;
        auto config = c;
        switch (test) {
        case 0:
            config.force_generic_texture_graphs = true;
            break;
        case 1:
            config.execution = FrameExecution::megakernel;
            break;
        case 2:
            config.packet_layout = FramePacketLayout::hot_cold;
            break;
        case 3:
            config.packet_events = 2;
            break;
        case 4:
            config.specialize_diffuse_events = true;
            break;
        case 5:
            config.coherent_film_jitter = true;
            break;
        case 6:
            config.intersection_profile = IntersectionProfile::compensated;
            break;
        case 7:
            scene.spectral_transport = SpectralTransport::packet;
            break;
        case 8:
            scene.texture_graph.nodes.back().kind = UINT32_MAX;
            break;
        case 9:
            scene.texture_graph.nodes.back().type = 2;
            break;
        case 10:
            config.estimator = FrameEstimator::area_replay;
            break;
        }
        need(!frame_proves_leaf_texture_graphs(scene, config), "Uncovered graph/route admitted");
    }
    c.estimator = FrameEstimator::area_replay;
    c.area_path_domain = FrameAreaPathDomain::enhanced;
    c.mutation_steps = 0;
    need(frame_proves_leaf_texture_graphs(leaf, c), "Enhanced zero-mutation route rejected");
    c.mutation_steps = 1;
    need(frame_proves_leaf_texture_graphs(leaf, c), "Enhanced one-mutation route rejected");
    need(!frame_proves_leaf_texture_graphs(fixture(), c), "Empty mutation graph admitted");
    need(!frame_proves_leaf_texture_graphs(composite, c), "Dormant mutation composite admitted");
    for (const unsigned count : {2u, 3u, 4u}) {
        c.mutation_steps = count;
        need(!frame_proves_leaf_texture_graphs(leaf, c), "Uncovered mutation count admitted");
    }
    c.mutation_steps = 1;
    for (const bool invalid_type : {false, true}) {
        auto invalid = leaf;
        if (invalid_type)
            invalid.texture_graph.nodes.back().type = 2;
        else
            invalid.texture_graph.nodes.back().kind = UINT32_MAX;
        need(!frame_proves_leaf_texture_graphs(invalid, c),
             "Invalid mutation graph kind/type admitted");
    }
    c.force_generic_texture_graphs = true;
    need(!frame_proves_leaf_texture_graphs(leaf, c), "Explicit generic mutation route admitted");
    c.force_generic_texture_graphs = false;
    c.area_path_domain = FrameAreaPathDomain::contribution;
    need(!frame_proves_leaf_texture_graphs(leaf, c), "Uncovered mutation domain admitted");
    leaves(true); // Validate image/coating/alpha payload before device admission.
    std::cout << "Leaf graph proof and fixture validation passed\n";
}
std::uint64_t paired(const RenderScene &scene, FrameConfig config,
                     const std::filesystem::path &library, bool legacy = false,
                     bool exact_mutations = false, bool moving = false) {
    auto oracle = config;
    oracle.force_generic_texture_graphs = true;
    oracle.exact_mutation_reuse = false;
    oracle.primary_hit_reuse = false;
    oracle.enhanced_shade_roles = false;
    oracle.shade_max_threads = 0;
    auto pair = FrameSessionTestAccess::build_shared_scene(scene, oracle, config, library);
    need(pair.status == GeometryStatus::success && pair.sessions[0] && pair.sessions[1],
         pair.diagnostic);
    need(pair.shared_renderer, "Sessions must share renderer/AS");
    if (config.estimator == FrameEstimator::area_replay)
        need(pair.independent_history && pair.independent_owned_records &&
                 pair.independent_suffix_storage,
             "Enhanced state must be independent");
    const bool expected = !legacy && frame_proves_leaf_texture_graphs(scene, config);
    const auto effective_mutation_policy = config.mutation_policy == FrameMutationPolicy::automatic
                                               ? FrameMutationPolicy::legacy
                                               : config.mutation_policy;
    std::uint64_t attempts = 0, accepts = 0, cached = 0, profiled_lens = 0, primary_hits = 0;
    for (const std::uint64_t index : {0ull, 1ull, 2ull, (1ull << 32) + 7}) {
        FrameInfo info[2];
        FrameCapture captures[2];
        for (unsigned arm = 0; arm < 2; ++arm) {
            FrameRequest request{.sample_index = index};
            if (moving) {
                request.camera = FrameCamera{.camera = scene.camera,
                                             .camera_medium = scene.camera_medium,
                                             .raster_camera = scene.raster_camera,
                                             .perspective_lens = scene.perspective_lens,
                                             .texture_camera = scene.texture_camera};
                request.camera->raster_camera->origin.x += .01f * float(index & 3u);
            }
            auto r = pair.sessions[arm]->submit(request);
            need(r.status == GeometryStatus::success && r.frame, r.diagnostic);
            info[arm] = r.frame->wait();
            need(info[arm].status == FrameStatus::complete, info[arm].diagnostic);
            captures[arm] = r.frame->capture();
        }
        need(!info[0].leaf_texture_graphs && info[1].leaf_texture_graphs == expected,
             "Actual leaf/generic selection differs from proof/capability");
        const auto &a = info[0], &b = info[1];
        if (config.estimator == FrameEstimator::area_replay && config.mutation_steps)
            need(a.mutation_policy == effective_mutation_policy &&
                     b.mutation_policy == effective_mutation_policy,
                 "Actual mutation policy differs from requested/resolved law");
        attempts += b.mutation_attempts;
        accepts += b.mutation_accepts;
        cached += b.mutation_cached_evaluations + b.primary_hit_counts[1];
        if (config.profile_stages) {
            need(a.path_work.complete && b.path_work.complete, "Incomplete work profile");
            std::uint64_t lens = 0;
            for (const auto &pass : b.path_work.passes) {
                if (pass.kind != "mutation")
                    continue;
                need(pass.imports.available, "Missing profiled mutation partition");
                lens += pass.imports.cached_mutations;
            }
            need(lens == b.mutation_cached_evaluations, "Cached owner missing from import profile");
            profiled_lens += lens;
            primary_hits += b.primary_hit_counts[1];
        }
        if (config.primary_hit_reuse) {
            need(b.primary_hit_counts[1] <= b.primary_hit_counts[0],
                 "Reuse cannot exceed eligible primary events");
            std::cout << "Primary reuse index=" << index << " eligible=" << b.primary_hit_counts[0]
                      << " hits=" << b.primary_hit_counts[1]
                      << " captures=" << b.primary_hit_counts[2]
                      << " queries=" << b.primary_hit_counts[3]
                      << " bytes=" << b.primary_hit_cache_bytes << std::endl;
        }
        if (exact_mutations)
            std::cout << "Exact lens cache index=" << index
                      << " hits=" << b.mutation_cached_evaluations
                      << " physical=" << b.completed_evaluations << std::endl;
        need(a.completed_samples == std::uint64_t(config.width) * config.height &&
                 a.completed_samples == b.completed_samples &&
                 a.logical_evaluations == b.logical_evaluations &&
                 (a.completed_evaluations ==
                  b.completed_evaluations + b.mutation_cached_evaluations) &&
                 (a.cached_evaluations + b.mutation_cached_evaluations == b.cached_evaluations) &&
                 a.analytic_null_evaluations == b.analytic_null_evaluations &&
                 (exact_mutations || (a.enhanced_suffix_hits == b.enhanced_suffix_hits &&
                                      a.enhanced_suffix_misses == b.enhanced_suffix_misses)) &&
                 a.area_stencil_offsets == b.area_stencil_offsets &&
                 a.mutation_attempts == b.mutation_attempts &&
                 a.mutation_accepts == b.mutation_accepts &&
                 a.mutation_attempts == std::uint64_t(config.width) * config.height *
                                            (config.estimator == FrameEstimator::area_replay
                                                 ? config.mutation_steps
                                                 : 0u),
             "Path/evaluation/cache accounting differs");
        exact_capture(captures[0], captures[1]);
        if (config.estimator == FrameEstimator::area_replay) {
            const auto x =
                FrameSessionTestAccess::snapshot_enhanced(*pair.sessions[0], a.area_serial);
            const auto y =
                FrameSessionTestAccess::snapshot_enhanced(*pair.sessions[1], b.area_serial);
            selected_history(x, y);
            if (exact_mutations || config.primary_hit_reuse)
                need(x.temporal.size() == y.temporal.size() &&
                         std::memcmp(x.temporal.data(), y.temporal.data(),
                                     x.temporal.size() * sizeof(area_wire::Temporal)) == 0,
                     "Mutation temporal tuple mismatch");
        }
    }
    if (config.estimator == FrameEstimator::area_replay && config.mutation_steps) {
        if (expected)
            need(accepts > 0, "Eligible fixture accepted no non-null mutation");
        std::cout << "Leaf mutation pair nodes=" << scene.texture_graph.nodes.size()
                  << " leaf=" << expected
                  << " law=" << frame_mutation_policy_name(effective_mutation_policy)
                  << " attempts=" << attempts << " accepts=" << accepts << '\n';
    }
    if (config.exact_mutation_reuse && config.primary_hit_reuse && config.profile_stages)
        need(profiled_lens && primary_hits, "Combined profile must exercise both exact shortcuts");
    return cached;
}
void gpu_controls(const std::filesystem::path &library, bool legacy) {
    FrameConfig c;
    c.width = 17;
    c.height = 9;
    c.seed = 61002;
    c.capacity = 5;
    c.quantum = 1;
    paired(fixture(), c, library, legacy);
    paired(leaves(false), c, library, legacy);
    paired(leaves(true), c, library, legacy);
    auto composite = leaves(false);
    composite.texture_graph.nodes.push_back({.kind = texture_graph_wire::scale,
                                             .type = texture_graph_wire::spectrum,
                                             .children = {0, 1}});
    paired(composite, c, library, legacy);
    if (legacy)
        return;
    c.coating_proposal = FrameCoatingProposal::shared_diffuse;
    paired(leaves(true), c, library);
    c.estimator = FrameEstimator::area_replay;
    c.area_path_domain = FrameAreaPathDomain::enhanced;
    c.contribution_replay = FrameContributionReplay::prefix;
    c.mutation_steps = 0;
    c.mutation_policy = FrameMutationPolicy::spectral_refresh;
    c.area_stencil = FrameAreaStencil::paired_gaussian16;
    c.spatial_mode = FrameSpatialMode::shared;
    for (auto law : {FrameCoatingProposal::hero_only, FrameCoatingProposal::shared_diffuse}) {
        c.coating_proposal = law;
        paired(leaves(true), c, library);
    }
    c.enhanced_suffix_cache = false;
    paired(leaves(true), c, library);
    std::cout << "Leaf transport same-AS raw/history/accounting controls passed\n";
}
void primary_hit_controls() {
    FrameConfig c;
    c.width = 17;
    c.height = 9;
    c.seed = 61002;
    c.capacity = 5;
    c.quantum = 1;
    c.estimator = FrameEstimator::area_replay;
    c.area_path_domain = FrameAreaPathDomain::enhanced;
    c.contribution_replay = FrameContributionReplay::prefix;
    c.primary_hit_reuse = true;
    c.area_stencil = FrameAreaStencil::paired_gaussian16;
    c.spatial_mode = FrameSpatialMode::shared;
    for (auto policy : {FrameMutationPolicy::legacy, FrameMutationPolicy::spectral_refresh}) {
        c.mutation_policy = policy;
        for (unsigned steps : {1u, 4u}) {
            c.mutation_steps = steps;
            need(paired(fixture(), c, {}) > 0, "Wavelength mutations must reuse primary queries");
        }
    }
    need(paired(fixture(), c, {}, false, false, true) > 0,
         "Moving camera primary reuse exact oracle");
    auto dispersive = fixture();
    dispersive.environment.fill(1.f);
    auto &glass = dispersive.materials[0];
    glass = SpectralMaterial{};
    glass.kind = SpectralMaterialKind::constant;
    glass.scattering = ScatteringKind::dielectric;
    glass.eta.knots = {{360, 1.65f}, {500, 1.52f}, {830, 1.45f}};
    glass.eta.extend_endpoints = true;
    dispersive.instance_texture_frames.resize(1);
    const auto &surface = dispersive.instance_surface_transforms[0];
    need(prepare_texture_triangle_frames(dispersive.geometry.meshes[0], surface.shape,
                                         surface.placement, dispersive.instance_texture_frames[0])
             .empty(),
         "Dielectric frames");
    dispersive.perspective_lens = PerspectiveLens{.1f, 4, {1, 0, 0}, {0, 1, 0}};
    need(paired(dispersive, c, {}) > 0,
         "Dispersive finite aperture must reuse geometric primary hits");
    auto combined = c;
    combined.exact_mutation_reuse = true;
    combined.enhanced_shade_roles = true;
    combined.compact_enhanced_pairs = true;
    combined.profile_stages = true;
    combined.shade_max_threads = 64;
    need(paired(fixture(), combined, {}, false, true) > 0,
         "Combined role, cache and import profile same-AS control");
    c.mutation_steps = 0;
    need(paired(fixture(), c, {}) == 0, "Zero mutation never reads primary cache");
    auto invalid_geometry = fixture();
    invalid_geometry.geometry.meshes[0].triangles[0][2] = UINT32_MAX;
    const auto invalid = build_frame_session(invalid_geometry, c);
    need(invalid.status != GeometryStatus::success &&
             invalid.diagnostic.find("out-of-range vertex index") != std::string::npos,
         "Validate geometry before proving primary-hit reuse");
    const auto masked = build_frame_session(leaves(false), c);
    need(masked.status != GeometryStatus::success &&
             masked.diagnostic.find("Primary hit reuse requires") != std::string::npos,
         "Alpha scene must fail the opaque proof before GPU submission");
    auto medium = fixture();
    medium.media.emplace_back();
    medium.camera_medium = 0;
    const auto volume = build_frame_session(medium, c);
    need(volume.status != GeometryStatus::success,
         "Assigned camera medium must reject primary hit reuse");
}
void exact_mutation_controls() {
    FrameConfig c;
    c.width = 17;
    c.height = 9;
    c.seed = 61002;
    c.capacity = 5;
    c.quantum = 1;
    c.estimator = FrameEstimator::area_replay;
    c.area_path_domain = FrameAreaPathDomain::enhanced;
    c.contribution_replay = FrameContributionReplay::prefix;
    c.mutation_steps = 4;
    c.compact_enhanced_pairs = true;
    c.exact_mutation_reuse = true;
    c.area_stencil = FrameAreaStencil::paired_gaussian16;
    c.spatial_mode = FrameSpatialMode::shared;
    paired(fixture(), c, {}, false, true);
    auto sky = fixture();
    sky.geometry = {};
    sky.instance_materials = {};
    sky.instance_emissions = {};
    sky.instance_surface_transforms = {};
    sky.environment.fill(1.f);
    need(paired(sky, c, {}, false, true) > 0, "Pinhole sky must exercise exact reuse");
    sky.perspective_lens = PerspectiveLens{.1f, 4, {1, 0, 0}, {0, 1, 0}};
    need(paired(sky, c, {}, false, true) == 0, "Finite aperture must replay all lens proposals");
}
void mutation_controls() {
    FrameConfig c;
    c.width = 17;
    c.height = 9;
    c.seed = 61002;
    c.capacity = 5;
    c.quantum = 1;
    c.estimator = FrameEstimator::area_replay;
    c.area_path_domain = FrameAreaPathDomain::enhanced;
    c.contribution_replay = FrameContributionReplay::prefix;
    c.mutation_steps = 1;
    c.mutation_policy = FrameMutationPolicy::spectral_refresh;
    c.area_stencil = FrameAreaStencil::paired_gaussian16;
    c.spatial_mode = FrameSpatialMode::shared;
    paired(leaves(false), c, {});
    auto automatic = c;
    automatic.mutation_policy = FrameMutationPolicy::automatic;
    paired(leaves(false), automatic, {});
    paired(leaves(true), c, {});
    c.coating_proposal = FrameCoatingProposal::shared_diffuse;
    paired(leaves(true), c, {});
    c.enhanced_suffix_cache = false;
    paired(leaves(true), c, {});
    auto composite = leaves(false);
    composite.texture_graph.nodes.push_back({.kind = texture_graph_wire::scale,
                                             .type = texture_graph_wire::spectrum,
                                             .children = {0, 1}});
    paired(composite, c, {});
    paired(fixture(), c, {});
    std::cout << "One-mutation leaf same-AS raw/history/acceptance/accounting controls passed\n";
}
} // namespace
int main(int argc, char **argv) try {
    proof_controls();
    if (argc == 2 && std::string_view(argv[1]) == "--proof-only")
        return 0;
    const bool legacy = argc == 3 && std::string_view(argv[1]) == "--legacy-library";
    const bool primary_hits = argc == 2 && std::string_view(argv[1]) == "--primary-hits";
    const bool exact_mutations = argc == 2 && std::string_view(argv[1]) == "--exact-mutations";
    const bool mutations = argc == 2 && std::string_view(argv[1]) == "--mutations";
    need(argc == 1 || legacy || mutations || exact_mutations || primary_hits,
         "Only --proof-only, --mutations or --legacy-library PATH is accepted");
    const auto device = query_metal_device();
#ifdef RYPATH_ALLOW_NO_METAL_DEVICE
    if (device.status == MetalStatus::no_device)
        return 77;
#endif
    need(device.status == MetalStatus::success, device.diagnostic);
#ifdef RYPATH_ALLOW_NO_METAL_RAY_TRACING
    if (!device.device.compute_ray_tracing)
        return 77;
#endif
    need(device.device.compute_ray_tracing, "Compute ray tracing unavailable");
    if (primary_hits) {
        primary_hit_controls();
        return 0;
    }
    if (exact_mutations) {
        exact_mutation_controls();
        return 0;
    }
    if (mutations)
        mutation_controls();
    else
        gpu_controls(legacy ? std::filesystem::path(argv[2]) : std::filesystem::path{}, legacy);
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
