// SPDX-License-Identifier: GPL-3.0-only
#include "viewer_measurement.hpp"
#include "viewer_options.hpp"

#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace rypath;
namespace fs = std::filesystem;
void require(bool condition, const std::string &message) {
    if (!condition)
        throw std::runtime_error(message);
}
struct Parsed {
    viewer::Options options;
    std::string diagnostic;
};
Parsed parse(std::vector<std::string> arguments) {
    std::vector<std::string> storage{"rypath-viewer"};
    storage.insert(storage.end(), arguments.begin(), arguments.end());
    std::vector<char *> argv;
    for (auto &argument : storage)
        argv.push_back(argument.data());
    Parsed result;
    result.diagnostic =
        viewer::parse_options(static_cast<int>(argv.size()), argv.data(), result.options);
    return result;
}
viewer::Options accepted(std::initializer_list<std::string> arguments) {
    auto result = parse(arguments);
    require(result.diagnostic.empty(), "Expected accepted options: " + result.diagnostic);
    return result.options;
}
void rejected(std::initializer_list<std::string> arguments, const std::string &reason) {
    require(!parse(arguments).diagnostic.empty(), "Invalid options accepted: " + reason);
}
void execution_options() {
    const auto defaults = accepted({"--demo"});
    const auto baseline = viewer::frame_configuration(defaults);
    require(!baseline.enhanced_shade_roles && !baseline.exact_mutation_reuse &&
                !baseline.primary_hit_reuse,
            "Viewer keeps canonical execution defaults");
    const std::vector<std::string> enhanced{"--scene",     "fixture.pbrt",       "--estimator",
                                            "area-replay", "--area-path-domain", "enhanced"};
    for (const auto key : {"--route-replay-classes", "--enhanced-shade-roles",
                           "--exact-mutation-reuse", "--primary-hit-reuse"}) {
        auto args = enhanced;
        args.insert(args.end(), {key, "on"});
        const auto parsed = parse(args);
        require(parsed.diagnostic.empty(), "Valid Enhanced execution option");
        const auto config = viewer::frame_configuration(parsed.options);
        const auto receipt = viewer::measurement_report(parsed.options, {}, {}, "empty", 0);
        std::string field = std::string(key).substr(2);
        std::replace(field.begin(), field.end(), '-', '_');
        require(receipt.find("\"requested_" + field + "\":true") != std::string::npos,
                "Enabled request receipt survives even without completed frames");
        require(config.route_replay_classes ==
                        (std::string_view(key) == "--route-replay-classes") &&
                    config.enhanced_shade_roles ==
                        (std::string_view(key) == "--enhanced-shade-roles") &&
                    config.exact_mutation_reuse ==
                        (std::string_view(key) == "--exact-mutation-reuse") &&
                    config.primary_hit_reuse == (std::string_view(key) == "--primary-hit-reuse"),
                "Each option reaches exactly its actual FrameConfig field");
        require(parse({"--demo", key, "off"}).diagnostic.empty(),
                "Explicit off is compatible with demo");
        require(!parse({"--demo", key, "on"}).diagnostic.empty(), "On requires Enhanced PBRT");
        require(!parse({"--demo", key, "invalid"}).diagnostic.empty(),
                "Execution option value bound");
        require(!parse({"--demo", key}).diagnostic.empty(), "Execution option requires value");
        require(!parse({"--demo", key, "off", key, "off"}).diagnostic.empty(),
                "No duplicate flags");
        args.insert(args.end(), {"--selective-reuse", "half", "--area-stencil", "paired-gaussian16",
                                 "--area-spatial-mode", "stochastic-shared", "--mutations", "0"});
        require(!parse(args).diagnostic.empty(), "Execution option rejects selective route");
    }
    auto all = enhanced;
    all.insert(all.end(), {"--enhanced-shade-roles", "on", "--exact-mutation-reuse", "on",
                           "--primary-hit-reuse", "on", "--mutations", "0"});
    require(parse(all).diagnostic.empty(), "Combined options admit zero mutation control");
    all.back() = "4";
    require(parse(all).diagnostic.empty(), "Combined options retain supported mutation counts");
    all.insert(all.end(), {"--area-temporal-reprojection", "dual"});
    require(!parse(all).diagnostic.empty(), "Primary hit reuse rejects motion reconstruction");
    auto split = enhanced;
    split.insert(split.end(), {"--area-contribution-replay", "prefix", "--mutations", "0",
                               "--area-direct-split", "on", "--enhanced-shade-roles", "on"});
    require(parse(split).diagnostic.empty(), "Role specialization retains canonical direct split");
    for (const auto key : {"--exact-mutation-reuse", "--primary-hit-reuse"}) {
        auto invalid = split;
        invalid.insert(invalid.end(), {key, "on"});
        require(!parse(invalid).diagnostic.empty(), "Reuse rejects direct split");
    }
    split.insert(split.end(), {"--area-direct-continuation", "compact"});
    require(!parse(split).diagnostic.empty(), "Roles reject compact direct continuation");
}
void spectral_and_area_policies() {
    const auto coherent = accepted(
        {"--scene", "fixture.pbrt", "--spectral-transport", "hero", "--film-jitter", "coherent"});
    require(viewer::frame_configuration(coherent).coherent_film_jitter &&
                !viewer::frame_configuration(accepted({"--demo"})).coherent_film_jitter &&
                !viewer::frame_configuration(accepted({"--demo", "--film-jitter", "independent"}))
                     .coherent_film_jitter,
            "Film jitter mode reaches the production frame configuration and defaults off");
    rejected({"--demo", "--film-jitter", "invalid"}, "unknown film jitter");
    rejected({"--demo", "--film-jitter", "coherent", "--spectral-transport", "scalar"},
             "coherent scalar film sampling");
    rejected({"--demo", "--film-jitter", "coherent", "--spectral-transport", "hero", "--estimator",
              "area-replay"},
             "coherent Area film sampling");
    const auto shared = accepted({"--scene", "fixture.pbrt", "--spectral-transport", "hero",
                                  "--coating-proposal", "shared-diffuse"});
    require(viewer::frame_configuration(shared).coating_proposal ==
                FrameCoatingProposal::shared_diffuse,
            "Viewer shared spectral coating policy");
    require(viewer::frame_configuration(accepted({"--demo"})).coating_proposal ==
                FrameCoatingProposal::hero_only,
            "Viewer default coating policy");
    rejected({"--demo", "--coating-proposal", "invalid"}, "unknown coating proposal");
    rejected({"--demo", "--spectral-transport", "hero", "--coating-proposal", "shared-diffuse"},
             "shared coating on a demo");
    rejected({"--scene", "fixture.pbrt", "--spectral-transport", "scalar", "--coating-proposal",
              "shared-diffuse"},
             "shared coating with scalar transport");
    const auto o =
        accepted({"--demo", "--spectral-transport", "hero", "--hero-wavelengths", "uniform",
                  "--area-mutation-policy", "spectral-refresh", "--area-stencil", "reciprocal16"});
    require(o.spectral_transport == SpectralTransportSelection::hero &&
                o.hero_wavelengths == HeroWavelengthSampling::uniform &&
                o.mutation_policy == FrameMutationPolicy::spectral_refresh &&
                o.area_stencil == FrameAreaStencil::reciprocal16,
            "Spectral and Area policy selections preserved");
    const auto defaults = accepted({"--demo"});
    require(!defaults.hero_wavelengths &&
                defaults.mutation_policy == FrameMutationPolicy::automatic &&
                defaults.area_stencil == FrameAreaStencil::automatic,
            "Spectral and Area defaults remain explicit");
    rejected({"--demo", "--hero-wavelengths", "invalid"}, "Invalid wavelength sampler");
    rejected({"--demo", "--area-mutation-policy", "invalid"}, "Invalid mutation policy");
    rejected({"--demo", "--area-stencil", "invalid"}, "Invalid area stencil");
}
void enhanced_configuration() {
    const auto o = accepted({"--scene",
                             "fixture.pbrt",
                             "--estimator",
                             "area-replay",
                             "--spectral-transport",
                             "hero",
                             "--hero-wavelengths",
                             "visible",
                             "--area-path-domain",
                             "enhanced",
                             "--area-contribution-replay",
                             "prefix",
                             "--area-stencil",
                             "paired-gaussian16",
                             "--area-spatial-mode",
                             "stochastic-shared",
                             "--area-history-cap",
                             "3",
                             "--mutations",
                             "0",
                             "--resource-profile",
                             "large",
                             "--variance-policy",
                             "conservative"});
    const auto c = viewer::frame_configuration(o);
    require(c.area_path_domain == FrameAreaPathDomain::enhanced &&
                c.contribution_replay == FrameContributionReplay::prefix &&
                c.area_stencil == FrameAreaStencil::paired_gaussian16 &&
                c.spatial_mode == FrameSpatialMode::shared && c.enhanced_history_cap == 3 &&
                c.mutation_steps == 0 && c.width == 1920 && c.height == 1080 && c.seed == 1 &&
                c.footprint_samples == 1 && c.execution == FrameExecution::wavefront &&
                c.intersection_profile == IntersectionProfile::native,
            "Actual viewer FrameConfig preserves Enhanced shared0 and scheduling defaults");
    require(o.resource_profile == ResourceProfile::large, "Large scene parsing profile preserved");
    const auto r = viewer::reconstruction_configuration(o, ReconstructionMode::temporal);
    require(r.mode == ReconstructionMode::temporal &&
                r.spatial_variance_policy == SpatialVariancePolicy::conservative &&
                r.near_plane == o.near_plane && r.cache_surface_guides,
            "Actual viewer reconstruction preserves conservative variance");
    for (const auto mode : {"all", "stochastic-pairs", "stochastic-shared"}) {
        const auto chosen = accepted({"--scene", "fixture.pbrt", "--estimator", "area-replay",
                                      "--area-path-domain", "enhanced", "--area-stencil",
                                      "paired-gaussian16", "--area-spatial-mode", mode});
        require(std::string(frame_spatial_mode_name(
                    viewer::frame_configuration(chosen).spatial_mode)) == mode,
                "All spatial modes reach native viewer configuration");
    }
    const auto delta =
        accepted({"--scene", "fixture.pbrt", "--estimator", "area-replay", "--area-path-domain",
                  "enhanced", "--area-discovery", "delta-unit"});
    require(c.area_discovery == FrameAreaDiscovery::canonical &&
                viewer::frame_configuration(delta).area_discovery == FrameAreaDiscovery::delta_unit,
            "Viewer selects canonical and opt-in delta discovery");
    rejected({"--scene", "fixture.pbrt", "--area-discovery", "delta-unit"},
             "Delta-unit discovery requires");
    rejected({"--scene", "fixture.pbrt", "--area-discovery", "invalid"}, "unknown Area discovery");
    const auto direct = viewer::frame_configuration(accepted(
        {"--scene", "fixture.pbrt", "--estimator", "area-replay", "--area-path-domain", "enhanced",
         "--area-contribution-replay", "prefix", "--mutations", "0", "--area-direct-split", "on"}));
    require(direct.enhanced_direct_split && !direct.enhanced_suffix_cache,
            "Viewer uses the direct domain and its bounded replay contract");
    const auto selective_direct = viewer::frame_configuration(
        accepted({"--scene", "fixture.pbrt", "--estimator", "area-replay", "--area-path-domain",
                  "enhanced", "--area-contribution-replay", "prefix", "--area-stencil",
                  "paired-gaussian16", "--area-spatial-mode", "stochastic-shared", "--mutations",
                  "0", "--selective-reuse", "eighth", "--area-direct-split", "on"}));
    require(selective_direct.enhanced_direct_split &&
                selective_direct.selective_reuse == rypath_selective::Mode::eighth,
            "Viewer combines direct and selective domains");
    auto compact_options = accepted({"--scene",
                                     "fixture.pbrt",
                                     "--estimator",
                                     "area-replay",
                                     "--area-path-domain",
                                     "enhanced",
                                     "--area-contribution-replay",
                                     "prefix",
                                     "--mutations",
                                     "0",
                                     "--area-direct-split",
                                     "on",
                                     "--area-direct-continuation",
                                     "compact",
                                     "--selective-reuse",
                                     "eighth",
                                     "--area-stencil",
                                     "paired-gaussian16",
                                     "--area-spatial-mode",
                                     "stochastic-shared"});
    compact_options.compact_selective = true;
    compact_options.selective_tile_size = 64;
    const auto combined = viewer::frame_configuration(compact_options);
    require(combined.compact_selective && combined.selective_tile_size == 64 &&
                combined.compact_direct_residual && combined.enhanced_direct_split,
            "Viewer retains both compact execution policies and mask layout");
    const auto pure_selective = viewer::frame_configuration(accepted({"--scene",
                                                                      "fixture.pbrt",
                                                                      "--estimator",
                                                                      "area-replay",
                                                                      "--area-path-domain",
                                                                      "enhanced",
                                                                      "--area-contribution-replay",
                                                                      "prefix",
                                                                      "--mutations",
                                                                      "0",
                                                                      "--area-stencil",
                                                                      "paired-gaussian16",
                                                                      "--area-spatial-mode",
                                                                      "stochastic-shared",
                                                                      "--selective-reuse",
                                                                      "eighth",
                                                                      "--selective-execution",
                                                                      "compact",
                                                                      "--selective-layout",
                                                                      "blocks64"}));
    require(pure_selective.compact_selective && pure_selective.selective_tile_size == 64 &&
                !pure_selective.enhanced_direct_split,
            "Viewer parser routes pure compact selective execution");
    rejected({"--demo", "--selective-execution", "compact"}, "Compact needs selective mask");
    rejected({"--demo", "--selective-layout", "blocks64"}, "Layout needs selective mask");
    rejected({"--demo", "--selective-execution", "fast"}, "Invalid selective execution");
    rejected({"--demo", "--selective-layout", "blocks16"}, "Invalid selective layout");
    require(viewer::frame_configuration(compact_options).compact_direct_residual,
            "Viewer exposes combined compact continuation");
    const auto collector = viewer::frame_configuration(
        accepted({"--scene", "fixture.pbrt", "--estimator", "area-replay", "--area-path-domain",
                  "enhanced", "--area-contribution-replay", "prefix", "--mutations", "0",
                  "--area-direct-split", "on", "--area-direct-continuation", "collector"}));
    require(collector.fresh_direct_collector && collector.enhanced_direct_split &&
                !collector.compact_direct_residual && !collector.compact_enhanced_pairs &&
                collector.selective_reuse == rypath_selective::Mode::full,
            "Viewer exposes the full-coverage ordinary-path direct collector");
    rejected({"--demo", "--area-direct-continuation", "collector"}, "Collector needs direct split");
    require(viewer::frame_configuration(accepted({"--scene",
                                                  "fixture.pbrt",
                                                  "--estimator",
                                                  "area-replay",
                                                  "--area-path-domain",
                                                  "enhanced",
                                                  "--area-contribution-replay",
                                                  "prefix",
                                                  "--mutations",
                                                  "0",
                                                  "--area-direct-split",
                                                  "on",
                                                  "--area-direct-continuation",
                                                  "collector",
                                                  "--selective-reuse",
                                                  "eighth",
                                                  "--area-stencil",
                                                  "paired-gaussian16",
                                                  "--area-spatial-mode",
                                                  "stochastic-shared"}))
                .fresh_direct_collector,
            "Collector supports selective ordinary paths");
    rejected({"--scene", "fixture.pbrt", "--estimator", "area-replay", "--area-path-domain",
              "enhanced", "--area-contribution-replay", "prefix", "--mutations", "0",
              "--area-direct-split", "on", "--area-direct-continuation", "collector",
              "--area-temporal-reprojection", "dual"},
             "Collector rejects reprojection");
    rejected({"--demo", "--area-direct-continuation", "compact"}, "Compact needs direct split");
    rejected({"--demo", "--area-direct-continuation", "fast"}, "Invalid continuation");
    require(!direct.compact_direct_residual, "Canonical continuation remains default");
    rejected({"--demo", "--selective-reuse", "guide"}, "Guide selection needs Enhanced");
    rejected({"--demo", "--area-direct-split", "on"}, "Direct split needs Enhanced prefix");
    rejected({"--scene", "fixture.pbrt", "--estimator", "area-replay", "--area-path-domain",
              "enhanced", "--area-contribution-replay", "prefix", "--area-direct-split", "on"},
             "Direct split needs zero mutations");
    const auto defaults = viewer::frame_configuration(accepted({"--demo"}));
    require(!defaults.enhanced_direct_split && defaults.enhanced_suffix_cache,
            "Viewer keeps standard suffix and estimator defaults");
    require(defaults.area_path_domain == FrameAreaPathDomain::summed &&
                defaults.contribution_replay == FrameContributionReplay::full &&
                defaults.spatial_mode == FrameSpatialMode::all &&
                defaults.enhanced_history_cap == 20 && defaults.mutation_steps == 0 &&
                defaults.history_cap_policy == FrameHistoryCapPolicy::fixed,
            "New opt-ins preserve independent and full-replay defaults");
    for (const auto cap : {"0", "21", "-1", "4294967296", "1x"})
        rejected({"--scene", "fixture.pbrt", "--estimator", "area-replay", "--area-path-domain",
                  "enhanced", "--area-history-cap", cap},
                 "Invalid Enhanced history cap");
    for (const auto cap : {"1", "20"}) {
        const auto bounded =
            accepted({"--scene", "fixture.pbrt", "--estimator", "area-replay", "--area-path-domain",
                      "enhanced", "--area-history-cap", cap});
        require(viewer::frame_configuration(bounded).enhanced_history_cap == std::stoul(cap),
                "Both fixed-cap endpoints reach native configuration");
    }
    rejected({"--demo", "--area-spatial-mode", "invalid"}, "Unknown spatial policy");
    rejected({"--demo", "--area-path-domain", "invalid"}, "Unknown path domain");
    rejected({"--demo", "--area-contribution-replay", "invalid"}, "Unknown replay policy");
    rejected({"--demo", "--area-history-cap", "1"}, "Cap needs Enhanced");
    const auto adaptive =
        accepted({"--scene", "fixture.pbrt", "--estimator", "area-replay", "--area-path-domain",
                  "enhanced", "--area-history-cap-policy", "duplication"});
    require(viewer::frame_configuration(adaptive).history_cap_policy ==
                FrameHistoryCapPolicy::duplication,
            "Opt-in duplication policy reaches the viewer session");
    rejected({"--demo", "--area-history-cap-policy", "duplication"}, "Policy needs Enhanced");
    rejected({"--scene", "fixture.pbrt", "--estimator", "area-replay", "--area-path-domain",
              "enhanced", "--area-history-cap-policy", "automatic"},
             "Unsupported cap policy");
    rejected({"--scene", "fixture.pbrt", "--area-path-domain", "enhanced"},
             "Path domain needs Area estimator");
    rejected({"--demo", "--estimator", "area-replay", "--area-path-domain", "enhanced"},
             "Enhanced needs PBRT");
    rejected({"--scene", "fixture.pbrt", "--estimator", "area-replay", "--area-path-domain",
              "enhanced", "--area-spatial-mode", "stochastic-shared"},
             "Shared needs paired atlas");
    rejected({"--demo", "--area-contribution-replay", "prefix"},
             "Prefix needs contribution domain");
    rejected({"--demo", "--resource-profile", "invalid"}, "Unknown resource budget");
    rejected({"--demo", "--variance-policy", "invalid"}, "Unknown variance policy");
    rejected({"--demo", "--mode", "metalfx", "--variance-policy", "conservative"},
             "Variance option needs temporal mode");
}
void defaults_and_modes() {
    const auto defaults = accepted({"--demo"});
    require(defaults.demo && defaults.scene.empty() && !defaults.help, "Demo selection defaults");
    require(defaults.width == 1920 && defaults.height == 1080,
            "Viewer defaults to fixed native 1080p internal resolution");
    require(
        defaults.estimator == FrameEstimator::independent && defaults.mutation_steps == 1 &&
            defaults.reconstruction == ReconstructionMode::temporal,
        "Viewer defaults to independent/temporal while retaining one mutation as Area preference");
    require(defaults.frames == 0 && defaults.seed == 1 && defaults.exposure_ev == 0 &&
                defaults.near_plane == .001 && defaults.capture_directory.empty(),
            "Default frame limit, seed, presentation, and capture path");
    const auto area_default = accepted({"--demo", "--estimator", "area-replay"});
    require(area_default.estimator == FrameEstimator::area_replay &&
                area_default.mutation_steps == 1 &&
                area_default.reconstruction == ReconstructionMode::temporal,
            "Explicit Area opt-in retains its default one mutation");
    for (const auto steps : {0u, 1u, 2u, 4u}) {
        const auto area = accepted(
            {"--demo", "--estimator", "area-replay", "--mutations", std::to_string(steps)});
        require(area.estimator == FrameEstimator::area_replay && area.mutation_steps == steps,
                "Supported Area mutation count preserved");
    }
    const auto independent = accepted({"--demo", "--estimator", "independent", "--mutations", "4",
                                       "--reconstruction", "raw-rgb"});
    require(
        independent.estimator == FrameEstimator::independent &&
            independent.reconstruction == ReconstructionMode::raw_rgb,
        "Independent/raw-RGB options are accepted; effective mutation policy belongs to rendering");
    rejected({}, "scene selection is required");
    rejected({"--scene", ""}, "empty scene is not a source");
    rejected({"--demo", "--scene", "scene.pbrt"}, "scene/demo are mutually exclusive");
    rejected({"--scene", "scene.pbrt", "--demo"}, "source XOR is independent of option order");
    rejected({"--demo", "--estimator", "bdpt"}, "unknown estimator");
    rejected({"--demo", "--reconstruction", "none"}, "unknown reconstruction mode");
    for (const auto value : {"3", "5", "-1", "4294967296", "1x"})
        rejected({"--demo", "--mutations", value}, "unsupported or malformed mutation count");
}
void denoiser_selection_and_comparison() {
    const std::array<std::pair<const char *, ReconstructionMode>, 3> modes{
        {{"temporal", ReconstructionMode::temporal},
         {"metalfx", ReconstructionMode::metalfx},
         {"raw", ReconstructionMode::raw_rgb}}};
    for (const auto &[name, mode] : modes) {
        const auto selected = accepted({"--demo", "--mode", name});
        require(selected.reconstruction == mode, "Explicit mode preserved");
        const auto preferred = viewer::preferred_denoiser(mode);
        require(
            preferred ==
                (mode == ReconstructionMode::raw_rgb ? ReconstructionMode::temporal : mode),
            "Initially raw comparison explicitly selects temporal; denoiser selections persist");
        const auto once = viewer::toggle_comparison(mode, preferred);
        require(once ==
                    (mode == ReconstructionMode::raw_rgb ? preferred : ReconstructionMode::raw_rgb),
                "R compares raw with the selected denoiser");
        require(viewer::toggle_comparison(once, preferred) == mode,
                "Repeated R restores the selected mode");
    }
    require(accepted({"--demo", "--reconstruction", "temporal"}).reconstruction ==
                ReconstructionMode::temporal,
            "Existing reconstruction option accepts temporal");
    rejected({"--demo", "--mode", "none"}, "Unknown mode");
    rejected({"--demo", "--mode", "raw-rgb"}, "Mode spelling uses raw");
    rejected({"--demo", "--mode", "temporal", "--reconstruction", "metalfx"},
             "Aliases cannot select conflicting modes");
    rejected({"--demo", "--reconstruction", "raw-rgb", "--mode", "temporal"},
             "Alias conflict independent of order");
}
void capacity_options() {
    const auto defaults = accepted({"--demo"});
    require(defaults.capacity == FrameConfig{}.capacity &&
                viewer::frame_configuration(defaults).capacity == FrameConfig{}.capacity,
            "Viewer preserves the frame pool default");
    for (const auto value : {"1", "65536", "98304", "131072"}) {
        const auto selected = accepted({"--demo", "--capacity", value});
        require(selected.capacity == std::stoul(value) &&
                    viewer::frame_configuration(selected).capacity == selected.capacity,
                "Viewer forwards the requested pool capacity");
    }
    for (const auto value : {"0", "131073", "-1", "4294967296", "12x"})
        rejected({"--demo", "--capacity", value}, "Invalid pool capacity");
    rejected({"--demo", "--capacity"}, "Missing capacity");
    rejected({"--demo", "--capacity", "1", "--capacity", "2"}, "Duplicate capacity");
    require(std::string(viewer::usage()).find("--capacity N") != std::string::npos,
            "Help exposes the pool option");
    auto options = accepted({"--demo", "--capacity", "131072"});
    viewer::PipelineObservation frame;
    frame.effective.width = 64;
    frame.effective.height = 32;
    frame.output_width = 1920;
    frame.output_height = 1080;
    const auto report = viewer::measurement_report(options, {frame}, {}, "complete", 1);
    const std::string capacities = "\"requested_capacity\":131072,\"effective_capacity\":2048";
    const auto first = report.find(capacities);
    require(first != std::string::npos && report.find(capacities, first + 1) != std::string::npos,
            "Top-level and per-frame capacity use transport pixels rather than output pixels");
    frame.effective.width = 960;
    frame.effective.height = 540;
    require(viewer::effective_capacity(options, frame.effective) == 131072,
            "Native transport can admit the entire requested pool");
}
void integer_boundaries() {
    const auto maximum = accepted({"--demo", "--width", "16384", "--height", "16384"});
    require(maximum.width == reconstruction_dimension_limit &&
                maximum.height == reconstruction_dimension_limit,
            "Supported dimension endpoints are accepted without allocating an image");
    const auto minimum =
        accepted({"--demo", "--width", "1", "--height", "1", "--frames", "1", "--seed", "0"});
    require(minimum.width == 1 && minimum.height == 1 && minimum.frames == 1 && minimum.seed == 0,
            "Positive dimension/frame minimum and zero seed");
    for (const auto key : {"--width", "--height"})
        for (const auto value : {"0", "-1", "16385", "4294967296", "12x"})
            rejected({"--demo", key, value}, "invalid or oversized dimension");
    const auto wide =
        accepted({"--demo", "--frames", "18446744073709551615", "--seed", "18446744073709551615"});
    require(wide.frames == std::numeric_limits<std::uint64_t>::max() &&
                wide.seed == std::numeric_limits<std::uint64_t>::max(),
            "Full uint64 frame/seed domain is preserved by parsing");
    for (const auto value : {"0", "-1", "18446744073709551616", "2.5", "8x"})
        rejected({"--demo", "--frames", value},
                 "explicit frame limits must be positive uint64 values");
    rejected({"--demo", "--seed", "-1"}, "negative unsigned seed");
    rejected({"--demo", "--seed", "18446744073709551616"}, "seed overflow");
}
void real_boundaries() {
    for (const auto value : {"-24", "0", "24"})
        (void)accepted({"--demo", "--exposure", value});
    for (const auto value : {"-24.01", "24.01", "nan", "inf", "1e309", "1x"})
        rejected({"--demo", "--exposure", value},
                 "exposure must be finite and within its EV range");
    const auto normal_minimum = accepted({"--demo", "--near-plane", "1.17549435e-38"});
    require(std::isnormal(static_cast<float>(normal_minimum.near_plane)),
            "The smallest normal float near plane survives double parsing");
    (void)accepted({"--demo", "--near-plane", "3.4028234e38"});
    for (const auto value : {"0", "-0.01", "1e-45", "1e-100", "1e100", "nan", "inf", "0.1x"})
        rejected({"--demo", "--near-plane", value},
                 "near plane must pack to a positive normal float");
}
void syntax_and_help() {
    const auto help = accepted({"--help"});
    require(help.help, "Help does not require a scene");
    const std::string usage = viewer::usage();
    require(usage.find("--scene") != std::string::npos &&
                usage.find("--demo") != std::string::npos &&
                usage.find("--frames") != std::string::npos &&
                usage.find("--mode temporal|metalfx|raw") != std::string::npos &&
                usage.find("raw/selected denoiser") != std::string::npos,
            "Help describes source selection and the finite frame limit");
    require(usage.find("default: temporal, native resolution") != std::string::npos &&
                usage.find("default: independent") != std::string::npos &&
                usage.find("default: 1 for Area") != std::string::npos,
            "Help distinguishes viewer defaults from opt-in Area mutation preference");
    rejected({"--demo", "--demo"}, "duplicate flag");
    rejected({"--demo", "--width", "1", "--width", "2"}, "duplicate valued option");
    rejected({"--demo", "--not-an-option", "1"}, "unknown option");
    rejected({"--demo", "--frames"}, "missing final value");
    rejected({"--width", "--demo"}, "another option cannot supply a missing value");
    rejected({"--demo", "--capture-dir", ""}, "empty capture directory");
}
void measurement_contracts() {
    require(!accepted({"--demo"}).completion_wakeup &&
                !accepted({"--demo", "--frame-scheduling", "timer"}).completion_wakeup &&
                accepted({"--demo", "--frame-scheduling", "completion"}).completion_wakeup,
            "Explicit stage completion scheduling");
    rejected({"--demo", "--frame-scheduling", "unknown"}, "unknown frame scheduling");
    const auto native = accepted({"--demo"});
    require(native.output_width == native.width && native.output_height == native.height,
            "Default output retains internal dimensions");
    const auto scaled = accepted({"--demo", "--width", "64", "--height", "36", "--mode", "metalfx",
                                  "--output-width", "128", "--output-height", "72"});
    const auto config = viewer::reconstruction_configuration(scaled, ReconstructionMode::metalfx);
    require(config.output_width == 128 && config.output_height == 72,
            "Output sizing reaches actual reconstruction creation");
    rejected({"--demo", "--output-width", "3840"}, "temporal cannot upscale");
    rejected({"--demo", "--mode", "raw", "--output-height", "2160"}, "raw cannot upscale");
    rejected({"--demo", "--mode", "metalfx", "--output-width", "100"}, "MetalFX cannot downscale");
    rejected({"--demo", "--output-width", "16385"}, "output dimension bound");
    rejected({"--demo", "--measurement-json", "report.json"}, "report requires finite frames");
    rejected({"--demo", "--frames", "8", "--warmup", "8"}, "measured frames must remain");
    rejected({"--demo", "--frames", "9", "--workload", "motion"}, "motion quarters must be equal");
    rejected({"--demo", "--workload", "unknown", "--frames", "8"}, "unknown workload");
    const auto o = accepted({"--demo", "--frames", "10", "--warmup", "2", "--workload", "motion",
                             "--motion-distance", ".2", "--rotation-radians", ".4"});
    require(std::string(viewer::workload_pose(o, 0).phase) == "startup" &&
                std::string(viewer::workload_pose(o, 2).phase) == "static" &&
                viewer::workload_pose(o, 5).translation == .2 &&
                viewer::workload_pose(o, 7).rotation == .4 && viewer::workload_pose(o, 8).cut &&
                !viewer::workload_pose(o, 9).cut &&
                std::string(viewer::workload_pose(o, 9).phase) == "settled",
            "Absolute workload has startup, translation, rotation, one cut, and settled frames");
    require(viewer::frame_configuration(
                accepted({"--scene", "fixture.pbrt", "--spectral-transport", "hero", "--estimator",
                          "area-replay", "--area-path-domain", "enhanced", "--area-mutation-policy",
                          "spectral-refresh", "--area-stencil", "paired-gaussian16",
                          "--area-contribution-replay", "prefix", "--area-temporal-reprojection",
                          "dual"}))
                .enhanced_temporal_reprojection,
            "Viewer passes Enhanced motion donor policy to frame session");
    rejected({"--demo", "--area-temporal-reprojection", "dual"}, "dual with independent tracing");
    rejected({"--demo", "--area-temporal-reprojection", "bad"}, "unknown reprojection");
    const auto loop = accepted({"--demo", "--frames", "20", "--warmup", "3", "--workload",
                                "translation", "--motion-period", "8", "--motion-distance", "1"});
    for (unsigned i = 3; i < 19; ++i) {
        const auto a = viewer::workload_pose(loop, i), b = viewer::workload_pose(loop, i + 1);
        require(std::abs(a.translation - b.translation) == .25 && !a.cut && !b.cut,
                "Sustained camera movement has a fixed speed through each reversal");
    }
    require(viewer::workload_pose(loop, 7).translation == 1 &&
                viewer::workload_pose(loop, 11).translation == 0,
            "Camera repeats the bounded excursion without accumulated drift");
    rejected({"--demo", "--frames", "10", "--workload", "static", "--motion-period", "8"},
             "camera period on static workload");
    rejected({"--demo", "--frames", "10", "--workload", "rotation", "--motion-period", "3"},
             "invalid camera period");
    std::vector<viewer::PipelineObservation> frames{
        {0, .1, .1, "startup", true},   {1, .2, .1, "static", false},
        {2, .3, .1, "static", false},   {3, .4, .1, "rotation", false},
        {4, .5, .1, "rotation", false}, {5, .6, .1, "rotation", false},
        {6, .7, .1, "rotation", false}};
    frames[0].qualification_identity_verified = true;
    frames[0].effective.mutation_cached_evaluations = 7;
    frames[0].effective.primary_hit_cache_bytes = 128;
    frames[0].effective.primary_hit_counts = {10, 9, 2, 3};
    frames[0].effective.enhanced_pair_compaction = true;
    frames[0].effective.enhanced_direct_split = true;
    frames[0].effective.fresh_direct_collector = true;
    frames[0].effective.direct_collector_law = 1;
    frames[0].effective.direct_collector_state_bytes = 48;
    frames[0].effective.coherent_film_jitter = true;
    frames[0].effective.film_jitter = {.25f, -.375f};
    frames[0].effective.gpu_time_valid = true;
    frames[0].effective.gpu_seconds = .125;
    frames[0].reconstruction_gpu_seconds = 0;
    const std::vector<viewer::DrawableObservation> drawables{
        {0, .1, 1, true}, {1, .2, 2, true}, {1, .25, 2.5, true}, {2, .3, 3, true},
        {3, .4, 4, true}, {4, .5, 0, true}, {5, .6, 0, false}};
    const auto report = viewer::measurement_report(o, frames, drawables, "complete", 7);
    require(
        report.find("\"requested_enhanced_shade_roles\":false") != std::string::npos &&
            report.find("\"requested_exact_mutation_reuse\":false") != std::string::npos &&
            report.find("\"requested_primary_hit_reuse\":false") != std::string::npos &&
            report.find("\"mutation_cached_evaluations\":7,\"primary_hit_cache_bytes\":128,"
                        "\"primary_hit_eligible\":10,\"primary_hit_reused_queries\":9,\"primary_"
                        "hit_captures\":2,"
                        "\"primary_hit_physical_queries\":3,\"enhanced_pair_compaction\":true") !=
                std::string::npos &&
            report.find("\"qualification_identity_verified\":true") != std::string::npos &&
            report.find("\"qualification_identity_verified\":false") != std::string::npos,
        "Requests and actual frame receipts remain distinct, including zero/unverified frames");
    require(report.find("\"fresh_direct_collector\":true,\"direct_collector_law\":1,\"direct_"
                        "collector_state_bytes\":48") != std::string::npos,
            "Viewer measurement records effective collector law and state bytes");
    require(report.find("\"film_jitter_requested\":\"independent\"") != std::string::npos &&
                report.find("\"coherent_film_jitter\":true,\"film_jitter\":[0.25,-0.375]") !=
                    std::string::npos,
            "Viewer receipts distinguish requested mode and actual submitted film offsets");
    require(report.find("\"raw_gpu_seconds\":0.125,\"reconstruction_gpu_seconds\":0,") !=
                    std::string::npos &&
                report.find("\"raw_gpu_seconds\":null,\"reconstruction_gpu_seconds\":null,") !=
                    std::string::npos,
            "Only available command timestamps produce per-stage GPU durations");
    require(report.find("\"distinct_displayed_frames\":4") != std::string::npos &&
                report.find("\"missing_callbacks\":1") != std::string::npos &&
                report.find("\"zero_time_callbacks\":1") != std::string::npos &&
                report.find("\"repeated_source_callbacks\":1") != std::string::npos &&
                report.find("\"unsubmitted_sources\":1") != std::string::npos &&
                report.find("\"undisplayed_sources\":3") != std::string::npos,
            "Report accounts for repeated, dropped, missing, and unsubmitted sources");
    require(
        report.find("\"static\":{\"interval_count\":1,\"mean_ms\":1000,\"p95_ms\":1000}") !=
                std::string::npos &&
            report.find("\"rotation\":{\"interval_count\":0,\"mean_ms\":null,\"p95_ms\":null}") !=
                std::string::npos,
        "Phase intervals exclude startup, repeated redraws, and phase boundaries");
    auto unordered = drawables;
    std::reverse(unordered.begin(), unordered.end());
    const auto reordered_report = viewer::measurement_report(o, frames, unordered, "complete", 7);
    require(reordered_report.find(
                "\"static\":{\"interval_count\":1,\"mean_ms\":1000,\"p95_ms\":1000}") !=
                    std::string::npos &&
                reordered_report.find("\"distinct_displayed_frames\":4") != std::string::npos,
            "Callback arrival order does not change presentation interval accounting");
    require(viewer::json_string("a\n").find("\\u000a") != std::string::npos,
            "JSON escapes control characters");
}
void paths_are_only_parsed() {
    const auto root = fs::temp_directory_path() /
                      ("rypath-viewer-options-" +
                       std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    require(fs::create_directory(root), "Create isolated path-test directory");
    struct Cleanup {
        fs::path root;
        ~Cleanup() {
            std::error_code error;
            fs::remove_all(root, error);
        }
    } cleanup{root};
    const auto scene = root / "missing scene.pbrt";
    const auto captures = root / "not-created" / "capture folder";
    const auto options = accepted({"--scene", scene.string(), "--capture-dir", captures.string()});
    require(options.scene == scene && options.capture_directory == captures && !options.demo,
            "Scene and capture paths preserve argv strings including spaces");
    require(!fs::exists(scene) && !fs::exists(captures.parent_path()) && fs::is_empty(root),
            "Parsing must not open the missing scene or create capture directories/files");
}
} // namespace
int main() {
    try {
        execution_options();
        spectral_and_area_policies();
        enhanced_configuration();
        defaults_and_modes();
        denoiser_selection_and_comparison();
        capacity_options();
        integer_boundaries();
        real_boundaries();
        syntax_and_help();
        paths_are_only_parsed();
        measurement_contracts();
        std::cout << "Viewer option parsing checks passed\n";
        return 0;
    } catch (const std::exception &error) {
        std::cerr << "Viewer option parsing: " << error.what() << '\n';
        return 1;
    }
}
