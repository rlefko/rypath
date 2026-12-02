// SPDX-License-Identifier: GPL-3.0-only
#include "area_evaluation_context.hpp"
#include "area_wire.h"
#include "coherent_film_jitter.hpp"
#include "frame_benchmark_contract.hpp"
#include "frame_benchmark_motion.hpp"
#include "frame_sampling_identity.hpp"
#include "frame_session.hpp"
#include "frame_statistics.hpp"
#include "gpu_capture.hpp"
#include "image_output.hpp"
#include "mutation_shared.h"
#include "pbrt_render.hpp"
#include "reconstruction.hpp"
#include "render_identity.hpp"
#include "resource_limits.hpp"
#include "stochastic_spatial_shared.h"
#include "wavefront_wire.h"

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cmath>
#include <fcntl.h>
#include <iostream>
#include <limits>
#include <locale>
#include <numeric>
#include <set>
#include <sstream>
#include <stdexcept>
#include <sys/stat.h>
#include <sys/utsname.h>
#include <unistd.h>

#ifndef RYPATH_BUILD_DESCRIPTION
#define RYPATH_BUILD_DESCRIPTION "unknown"
#endif

namespace {
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
double seconds(Clock::time_point start) {
    return std::chrono::duration<double>(Clock::now() - start).count();
}
std::string quote(std::string_view value) {
    constexpr char hex[] = "0123456789abcdef";
    std::string result = "\"";
    for (unsigned char c : value) {
        if (c == '"' || c == '\\') {
            result += '\\';
            result += char(c);
        } else if (c < 32) {
            result += "\\u00";
            result += hex[c >> 4];
            result += hex[c & 15];
        } else
            result += char(c);
    }
    return result + '"';
}
template <typename T> bool integer(std::string_view value, T &result) {
    const auto parsed = std::from_chars(value.data(), value.data() + value.size(), result);
    return parsed.ec == std::errc{} && parsed.ptr == value.data() + value.size();
}
struct Options {
    fs::path scene, output, capture, preview, reconstructed_capture;
    bool demo = false, profile_stages = false;
    bool cache_temporal_evaluations = true;
    bool exact_mutation_reuse = false;
    bool primary_hit_reuse = false;
    bool enhanced_suffix_cache = true;
    bool enhanced_direct_split = false;
    bool compact_direct_residual = false;
    bool fresh_direct_collector = false;
    bool route_replay_classes = false;
    bool enhanced_shade_roles = false;
    std::uint32_t shade_max_threads = 0;
    bool compact_enhanced_pairs = false;
    rypath::FrameAreaReuse area_reuse = rypath::FrameAreaReuse::full;
    rypath_selective::Mode selective_reuse = rypath_selective::Mode::full;
    bool compact_selective = false;
    std::uint32_t selective_tile_size = 1;
    std::uint32_t selective_area_pixels = 0, selective_pair_pixels = 0;
    std::uint32_t selective_pt_paths = 0, selective_area_paths = 0;
    rypath::FrameSpatialMode spatial_mode = rypath::FrameSpatialMode::all;
    bool enhanced_temporal_reprojection = false;
    rypath::FrameAreaDuplication area_duplication = rypath::FrameAreaDuplication::off;
    rypath::FrameHistoryCapPolicy history_cap_policy = rypath::FrameHistoryCapPolicy::fixed;
    rypath::ResourceProfile resource_profile = rypath::ResourceProfile::standard;
    std::optional<float> motion_offset;
    std::optional<std::uint64_t> capture_frame;
    std::set<std::uint64_t> reconstructed_samples;
    fs::path capture_path;
    std::optional<rypath::ReconstructionMode> reconstruction;
    bool guide_cache = false;
    rypath::SpatialVariancePolicy variance_policy = rypath::SpatialVariancePolicy::paired;
    bool variance_prefilter = false, strict_spatial_segments = false;
    std::uint32_t history_limit = rypath::ReconstructionConfig{}.history_limit;
    rypath::MetalFXGuidePolicy metalfx_guide_policy = rypath::MetalFXGuidePolicy::primary_surface;
    float metalfx_exposure = 1;
    std::uint32_t output_width = 0, output_height = 0;
    bool coherent_film_jitter = false;
    rypath::FrameExecution execution = rypath::FrameConfig{}.execution;
    std::optional<rypath::HeroWavelengthSampling> hero_wavelengths;
    rypath::FrameMutationPolicy mutation_policy = rypath::FrameMutationPolicy::automatic;
    rypath::FrameAreaStencil area_stencil = rypath::FrameAreaStencil::automatic;
    rypath::SpectralTransportSelection spectral_transport =
        rypath::SpectralTransportSelection::automatic;
    rypath::FrameEstimator estimator = rypath::FrameEstimator::independent;
    rypath::FrameAreaPathDomain area_path_domain = rypath::FrameAreaPathDomain::summed;
    rypath::FrameAreaDiscovery area_discovery = rypath::FrameAreaDiscovery::canonical;
    rypath::FrameContributionReplay contribution_replay = rypath::FrameContributionReplay::full;
    rypath::FrameAreaOutput area_output = rypath::FrameAreaOutput::conditional_mean;
    float target_scale = 1.f;
    std::uint32_t mutation_steps = 1, enhanced_history_cap = 20;
    std::uint32_t capacity = rypath::FrameConfig{}.capacity;
    std::uint32_t quantum = rypath::FrameConfig{}.quantum;
    std::uint32_t group_width = rypath::FrameConfig{}.group_width;
    bool specialize_diffuse_events = false;
    rypath::FrameCoatingProposal coating_proposal = rypath::FrameCoatingProposal::hero_only;
    bool force_generic_texture_graphs = false;
    std::uint32_t packet_events = 1;
    rypath::FramePacketLayout packet_layout = rypath::FramePacketLayout::packed;
    std::uint32_t width = 1920, height = 1080;
    std::uint64_t frames = 120, warmup = 8, seed = 1;
    std::int32_t material_seed = 0;
    rypath::IntersectionProfile intersection_profile = rypath::IntersectionProfile::native;
    rypath::ShadowTraversal shadow_traversal = rypath::ShadowTraversal::query;
    rypath::AccelerationBuildPolicy as_build = rypath::AccelerationBuildPolicy::default_build;
};
const char *variance_policy_name(rypath::SpatialVariancePolicy policy) {
    return policy == rypath::SpatialVariancePolicy::center         ? "center"
           : policy == rypath::SpatialVariancePolicy::conservative ? "conservative"
                                                                   : "paired";
}
const char *metalfx_guide_policy_name(rypath::MetalFXGuidePolicy policy) {
    return policy == rypath::MetalFXGuidePolicy::appearance ? "appearance" : "primary";
}
const char *shadow_name(rypath::ShadowTraversal mode) {
    return mode == rypath::ShadowTraversal::opaque_auto ? "opaque-auto" : "query";
}
const char *packet_layout_name(rypath::FramePacketLayout layout) {
    return layout == rypath::FramePacketLayout::hot_cold      ? "hot-cold"
           : layout == rypath::FramePacketLayout::split_trace ? "split-trace"
                                                              : "packed";
}
const char *profile_name(rypath::IntersectionProfile profile) {
    return profile == rypath::IntersectionProfile::native ? "native" : "compensated";
}
const char *execution_name(rypath::FrameExecution execution) {
    return execution == rypath::FrameExecution::wavefront ? "wavefront" : "megakernel";
}
const char *area_output_name(rypath::FrameAreaOutput output) {
    return output == rypath::FrameAreaOutput::selected ? "selected" : "conditional-mean";
}
const char *estimator_name(rypath::FrameEstimator estimator) {
    return estimator == rypath::FrameEstimator::area_replay ? "area-replay" : "independent";
}
const char *reconstruction_name(const std::optional<rypath::ReconstructionMode> &mode) {
    if (!mode)
        return "none";
    return *mode == rypath::ReconstructionMode::metalfx    ? "metalfx"
           : *mode == rypath::ReconstructionMode::temporal ? "temporal"
                                                           : "raw-rgb";
}
std::string precise_float(float value) {
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out.precision(std::numeric_limits<float>::max_digits10);
    out << value;
    return out.str();
}
std::string temporal_cap_value(rypath::FrameHistoryCapPolicy policy,
                               rypath::FrameEstimator estimator, rypath::FrameAreaReuse reuse,
                               std::uint32_t maximum, bool json = true) {
    if (policy == rypath::FrameHistoryCapPolicy::duplication)
        return json ? "null" : "adaptive-duplication";
    return std::to_string(rypath::frame_temporal_reuse_cap(estimator, reuse, maximum));
}
const char *usage =
    "Usage: rypath-frame-benchmark (--scene SCENE.pbrt | --demo) --output REPORT.json\n"
    "  [--film-jitter independent|coherent (independent hero box-filter frames only)]\n"
    "  [--width 1920] [--height 1080] [--frames 120] [--warmup 8]\n"
    "  [--as-build default|fast-blas|fast-tlas|fast-all (default: default)]\n"
    "  [--seed 1] [--material-seed 0] [--intersections native|compensated (default: native)]\n"
    "  [--resource-profile standard|large (default: standard)]\n"
    "  [--shadow-traversal query|opaque-auto (default: query)]\n"
    "  [--execution wavefront|megakernel (default: wavefront)]\n"
    "  [--estimator independent|area-replay (default: independent)] [--target-scale 1]\n"
    "  [--area-history-cap N (Enhanced maximum temporal confidence, 1 through 20)]\n"
    "  [--area-history-cap-policy fixed|duplication (default: fixed; duplication implies "
    "initial-seed)]\n"
    "  [--area-discovery canonical|delta-unit (experimental sampling law; default: canonical)]\n"
    "  [--area-path-domain summed|contribution|enhanced (Area only; default: summed)]\n"
    "  [--area-output selected|conditional-mean (Area only; default: conditional-mean)]\n"
    "  [--area-contribution-replay full|prefix (contribution only; default: full)]\n"
    "  [--spectral-transport auto|scalar|packet|hero (default: auto)]\n"
    "  --hero-wavelengths uniform|visible (hero only; default: visible)\n"
    "  --area-mutation-policy auto|legacy|spectral-refresh --area-stencil "
    "auto|adjacent|reciprocal16|paired-gaussian16\n"
    "  [--area-duplication off|initial-seed|initial-atom|current (diagnostic only; default: off)]\n"
    "  [--mutations 0|1|2|4 (default: 1)]\n"
    "  [--primary-hit-reuse on|off (opaque vacuum wavelength mutations)]\n"
    "  [--exact-mutation-reuse on|off (generic pinhole lens; enables compact admission)]\n"
    "  [--area-temporal-cache on|off (exact memoization; default: on)]\n"
    "  [--area-direct-continuation canonical|compact|collector (experimental; default: "
    "canonical)]\n"
    "  [--route-replay-classes on|off]\n"
    "  [--enhanced-shade-roles on|off] [--shade-max-threads 0..1024 (experimental)]\n"
    "  [--area-direct-split on|off (experimental N0/E1 reuse plus fresh residual)]\n"
    "  [--area-suffix-cache on|off (Enhanced sequential suffix replay; default: on)]\n"
    "  [--selective-layout interleaved|blocks64|surface-pairs (default: interleaved)]\n"
    "  [--selective-execution mixed|compact (default: mixed)]\n"
    "  [--selective-reuse full|eighth|quarter|half|guide (experimental Area routing)]\n"
    "  [--area-reuse full|fresh (Enhanced fresh diagnostic; default: full)]\n"
    "  [--area-spatial-mode all|stochastic-pairs|stochastic-shared (default: all)]\n"
    "  [--area-pair-compaction on|off (experimental Enhanced null admission; default: off)]\n"
    "  [--area-temporal-reprojection off|dual (experimental camera-only Enhanced motion; default: "
    "off)]\n"
    "  [--diffuse-events auto|generic (default: generic)]\n"
    "  [--texture-graphs auto|generic (default: auto)]\n"
    "  [--packet-events 1|2|4 (default: 1)] [--packet-layout "
    "packed|hot-cold|split-trace]\n"
    "  [--capacity 65536] [--quantum 8] [--group-width 32]\n"
    "  [--motion-offset WORLD_X (measured quarters: hold A, translate, hold B, cut A)]\n"
    "  [--profile-stages] [--capture-frame N --capture-path FRAME.gputrace]\n"
    "  [--coating-proposal hero-only|shared-diffuse]\n"
    "  [--capture FLOAT.exr] [--preview IMAGE.png]\n"
    "  [--reconstruction none|raw-rgb|metalfx|temporal (default: none)]\n"
    "  [--history-limit N (signed temporal reconstruction, 1 through 64)]\n"
    "  [--variance-policy paired|center|conservative (temporal only)]\n"
    "  [--variance-prefilter on|off (center variance only)]\n"
    "  [--strict-spatial-segments on|off (temporal only)]\n"
    "  [--metalfx-guide-policy primary|appearance (MetalFX only)]\n"
    "  [--metalfx-exposure POSITIVE_HALF (MetalFX metadata only)]\n"
    "  [--guide-cache on|off (default: on for temporal/metalfx, off otherwise)]\n"
    "  [--output-width WIDTH] [--output-height HEIGHT] [--reconstructed-capture FLOAT.exr]\n"
    "  [--reconstructed-samples LIST (additional earlier zero-based samples, comma separated)]\n"
    "Fresh output paths required. One fresh path/pixel/frame; Area reuse adds complete replays.\n";
std::string parse(int argc, char **argv, Options &o) {
    std::set<std::string_view> seen;
    for (int i = 1; i < argc; ++i) {
        const std::string_view key = argv[i];
        if (!seen.insert(key).second)
            return "duplicate option: " + std::string(key);
        if (key == "--profile-stages") {
            o.profile_stages = true;
            continue;
        }
        if (key == "--demo") {
            o.demo = true;
            continue;
        }
        if (i + 1 == argc || std::string_view(argv[i + 1]).starts_with("--"))
            return "missing value for " + std::string(key);
        const std::string_view value = argv[++i];
        if (key == "--scene")
            o.scene = value;
        else if (key == "--resource-profile") {
            const auto profile = rypath::parse_resource_profile(value);
            if (!profile)
                return "invalid resource profile: expected standard or large";
            o.resource_profile = *profile;
        } else if (key == "--output")
            o.output = value;
        else if (key == "--capture-frame") {
            std::uint64_t frame = 0;
            if (!integer(value, frame))
                return "invalid capture frame";
            o.capture_frame = frame;
        } else if (key == "--capture-path")
            o.capture_path = value;
        else if (key == "--capture")
            o.capture = value;
        else if (key == "--preview")
            o.preview = value;
        else if (key == "--reconstructed-capture")
            o.reconstructed_capture = value;
        else if (key == "--reconstructed-samples") {
            auto remaining = value;
            while (true) {
                const auto comma = remaining.find(',');
                std::uint64_t sample;
                if (!integer(remaining.substr(0, comma), sample) ||
                    !o.reconstructed_samples.insert(sample).second)
                    return "invalid or duplicate reconstructed sample";
                if (comma == std::string_view::npos)
                    break;
                remaining.remove_prefix(comma + 1);
            }
        } else if (key == "--output-width") {
            if (!integer(value, o.output_width) || !o.output_width)
                return "invalid output width";
        } else if (key == "--output-height") {
            if (!integer(value, o.output_height) || !o.output_height)
                return "invalid output height";
        } else if (key == "--history-limit") {
            if (!integer(value, o.history_limit) || !o.history_limit || o.history_limit > 64)
                return "history limit must be 1 through 64";
        } else if (key == "--variance-policy") {
            if (value == "paired")
                o.variance_policy = rypath::SpatialVariancePolicy::paired;
            else if (value == "center")
                o.variance_policy = rypath::SpatialVariancePolicy::center;
            else if (value == "conservative")
                o.variance_policy = rypath::SpatialVariancePolicy::conservative;
            else
                return "variance policy must be paired, center, or conservative";
        } else if (key == "--variance-prefilter" || key == "--strict-spatial-segments") {
            if (value != "on" && value != "off")
                return std::string(key) + " must be on or off";
            (key == "--variance-prefilter" ? o.variance_prefilter : o.strict_spatial_segments) =
                value == "on";
        } else if (key == "--metalfx-guide-policy") {
            if (value == "primary")
                o.metalfx_guide_policy = rypath::MetalFXGuidePolicy::primary_surface;
            else if (value == "appearance")
                o.metalfx_guide_policy = rypath::MetalFXGuidePolicy::appearance;
            else
                return "metalfx guide policy must be primary or appearance";
        } else if (key == "--metalfx-exposure") {
            std::istringstream input{std::string(value)};
            input.imbue(std::locale::classic());
            input >> o.metalfx_exposure;
            if (!input || !input.eof() || !std::isfinite(o.metalfx_exposure) ||
                o.metalfx_exposure < 0x1p-24f || o.metalfx_exposure > 65504.f)
                return "metalfx exposure must be positive finite half-float metadata";
        } else if (key == "--guide-cache") {
            if (value != "on" && value != "off")
                return "guide cache must be on or off";
            o.guide_cache = value == "on";
        } else if (key == "--reconstruction") {
            if (value == "none")
                o.reconstruction.reset();
            else if (value == "raw-rgb")
                o.reconstruction = rypath::ReconstructionMode::raw_rgb;
            else if (value == "metalfx")
                o.reconstruction = rypath::ReconstructionMode::metalfx;
            else if (value == "temporal")
                o.reconstruction = rypath::ReconstructionMode::temporal;
            else
                return "invalid reconstruction mode: " + std::string(value);
        } else if (key == "--hero-wavelengths") {
            o.hero_wavelengths = rypath::parse_hero_wavelength_sampling(value);
            if (!o.hero_wavelengths)
                throw std::runtime_error("Hero wavelengths must be uniform or visible");
        } else if (key == "--area-mutation-policy") {
            if (value == "auto")
                o.mutation_policy = rypath::FrameMutationPolicy::automatic;
            else if (value == "legacy")
                o.mutation_policy = rypath::FrameMutationPolicy::legacy;
            else if (value == "spectral-refresh")
                o.mutation_policy = rypath::FrameMutationPolicy::spectral_refresh;
            else
                throw std::runtime_error(
                    "Area mutation policy must be auto, legacy, or spectral-refresh");
        } else if (key == "--area-stencil") {
            if (value == "auto")
                o.area_stencil = rypath::FrameAreaStencil::automatic;
            else if (value == "adjacent")
                o.area_stencil = rypath::FrameAreaStencil::adjacent;
            else if (value == "reciprocal16")
                o.area_stencil = rypath::FrameAreaStencil::reciprocal16;
            else if (value == "paired-gaussian16")
                o.area_stencil = rypath::FrameAreaStencil::paired_gaussian16;
            else
                throw std::runtime_error(
                    "Area stencil must be auto, adjacent, reciprocal16, or paired-gaussian16");
        } else if (key == "--spectral-transport") {
            const auto selection = rypath::parse_spectral_transport(value);
            if (!selection)
                return "spectral transport must be auto, scalar, packet, or hero";
            o.spectral_transport = *selection;
        } else if (key == "--estimator") {
            if (value == "independent")
                o.estimator = rypath::FrameEstimator::independent;
            else if (value == "area-replay")
                o.estimator = rypath::FrameEstimator::area_replay;
            else
                return "invalid estimator: " + std::string(value);
        } else if (key == "--area-path-domain") {
            if (value == "summed")
                o.area_path_domain = rypath::FrameAreaPathDomain::summed;
            else if (value == "contribution")
                o.area_path_domain = rypath::FrameAreaPathDomain::contribution;
            else if (value == "enhanced")
                o.area_path_domain = rypath::FrameAreaPathDomain::enhanced;
            else
                return "area path domain must be summed, contribution, or enhanced";
        } else if (key == "--area-discovery") {
            const auto policy = rypath::parse_frame_area_discovery(value);
            if (!policy)
                return "area discovery must be canonical or delta-unit";
            o.area_discovery = *policy;
        } else if (key == "--area-contribution-replay") {
            if (value == "full")
                o.contribution_replay = rypath::FrameContributionReplay::full;
            else if (value == "prefix")
                o.contribution_replay = rypath::FrameContributionReplay::prefix;
            else
                return "area contribution replay must be full or prefix";
        } else if (key == "--area-output") {
            if (value == "selected")
                o.area_output = rypath::FrameAreaOutput::selected;
            else if (value == "conditional-mean")
                o.area_output = rypath::FrameAreaOutput::conditional_mean;
            else
                return "area output must be selected or conditional-mean";
        } else if (key == "--primary-hit-reuse") {
            if (value != "on" && value != "off")
                return "primary hit reuse must be on or off";
            o.primary_hit_reuse = value == "on";
        } else if (key == "--exact-mutation-reuse") {
            if (value != "on" && value != "off")
                return "exact mutation reuse must be on or off";
            o.exact_mutation_reuse = value == "on";
        } else if (key == "--area-temporal-cache") {
            if (value != "on" && value != "off")
                return "area temporal cache must be on or off";
            o.cache_temporal_evaluations = value == "on";
        } else if (key == "--area-suffix-cache") {
            if (value != "on" && value != "off")
                return "area suffix cache must be on or off";
            o.enhanced_suffix_cache = value == "on";
        } else if (key == "--route-replay-classes") {
            if (value != "on" && value != "off")
                return "replay class routing must be on or off";
            o.route_replay_classes = value == "on";
        } else if (key == "--enhanced-shade-roles") {
            if (value != "on" && value != "off")
                return "enhanced shade roles must be on or off";
            o.enhanced_shade_roles = value == "on";
        } else if (key == "--shade-max-threads") {
            if (!integer(value, o.shade_max_threads) || o.shade_max_threads > 1024)
                return "shade max threads must be 0 through 1024";
        } else if (key == "--area-direct-continuation") {
            if (value != "canonical" && value != "compact" && value != "collector")
                return "area direct continuation must be canonical, compact or collector";
            o.compact_direct_residual = value == "compact";
            o.fresh_direct_collector = value == "collector";
        } else if (key == "--area-direct-split") {
            if (value != "on" && value != "off")
                return "area direct split must be on or off";
            o.enhanced_direct_split = value == "on";
        } else if (key == "--selective-layout") {
            if (!rypath_selective::parse_layout(value))
                return "selective layout must be interleaved, blocks64 or surface-pairs";
            o.selective_tile_size = rypath_selective::parse_layout(value);
        } else if (key == "--selective-execution") {
            if (value != "mixed" && value != "compact")
                return "selective execution must be mixed or compact";
            o.compact_selective = value == "compact";
        } else if (key == "--selective-reuse") {
            if (value == "full")
                o.selective_reuse = rypath_selective::Mode::full;
            else if (value == "eighth")
                o.selective_reuse = rypath_selective::Mode::eighth;
            else if (value == "quarter")
                o.selective_reuse = rypath_selective::Mode::quarter;
            else if (value == "half")
                o.selective_reuse = rypath_selective::Mode::half_coverage;
            else if (value == "guide")
                o.selective_reuse = rypath_selective::Mode::guide;
            else
                return "selective reuse must be full, eighth, quarter, half, or guide";
        } else if (key == "--area-reuse") {
            if (value != "full" && value != "fresh")
                return "area reuse must be full or fresh";
            o.area_reuse =
                value == "fresh" ? rypath::FrameAreaReuse::fresh : rypath::FrameAreaReuse::full;
        } else if (key == "--area-spatial-mode") {
            if (value != "all" && value != "stochastic-pairs" && value != "stochastic-shared")
                return "area spatial mode must be all, stochastic-pairs, or stochastic-shared";
            o.spatial_mode = value == "all"                ? rypath::FrameSpatialMode::all
                             : value == "stochastic-pairs" ? rypath::FrameSpatialMode::independent
                                                           : rypath::FrameSpatialMode::shared;
        } else if (key == "--area-pair-compaction") {
            if (value != "on" && value != "off")
                return "area pair compaction must be on or off";
            o.compact_enhanced_pairs = value == "on";
        } else if (key == "--area-temporal-reprojection") {
            if (value != "off" && value != "dual")
                return "area temporal reprojection must be off or dual";
            o.enhanced_temporal_reprojection = value == "dual";
        } else if (key == "--area-duplication") {
            if (value == "off")
                o.area_duplication = rypath::FrameAreaDuplication::off;
            else if (value == "initial-seed")
                o.area_duplication = rypath::FrameAreaDuplication::initial_seed;
            else if (value == "initial-atom")
                o.area_duplication = rypath::FrameAreaDuplication::initial_atom;
            else if (value == "current")
                o.area_duplication = rypath::FrameAreaDuplication::current;
            else
                return "area duplication must be off, initial-seed, initial-atom, or current";
        } else if (key == "--area-history-cap-policy") {
            const auto policy = rypath::parse_frame_history_cap_policy(value);
            if (!policy)
                return "area history cap policy must be fixed or duplication";
            o.history_cap_policy = *policy;
        } else if (key == "--area-history-cap") {
            if (!integer(value, o.enhanced_history_cap) || o.enhanced_history_cap < 1 ||
                o.enhanced_history_cap > 20)
                return "area history cap must be 1 through 20";
        } else if (key == "--mutations") {
            if (!integer(value, o.mutation_steps) ||
                !rypath_mutation::valid_step_count(o.mutation_steps))
                return "mutations must be 0, 1, 2, or 4";
        } else if (key == "--film-jitter") {
            if (value != "independent" && value != "coherent")
                return "film jitter must be independent or coherent";
            o.coherent_film_jitter = value == "coherent";
        } else if (key == "--motion-offset") {
            float offset = 0;
            std::istringstream input{std::string(value)};
            input.imbue(std::locale::classic());
            input >> offset;
            if (!input || !input.eof() || !std::isfinite(offset) || offset == 0)
                return "motion offset must be finite and nonzero";
            o.motion_offset = offset;
        } else if (key == "--target-scale") {
            std::istringstream input{std::string(value)};
            input.imbue(std::locale::classic());
            input >> o.target_scale;
            if (!input || !input.eof() || !std::isnormal(o.target_scale) || o.target_scale <= 0)
                return "target scale must be positive, finite and normal";
        } else if (key == "--execution") {
            if (value == "wavefront")
                o.execution = rypath::FrameExecution::wavefront;
            else if (value == "megakernel")
                o.execution = rypath::FrameExecution::megakernel;
            else
                return "invalid execution mode: " + std::string(value);
        } else if (key == "--capacity") {
            if (!integer(value, o.capacity) || !o.capacity ||
                o.capacity > rypath::wavefront_wire::maximum_capacity)
                return "capacity must be in [1,131072] (above 65536 is experimental)";
        } else if (key == "--quantum") {
            if (!integer(value, o.quantum) || !o.quantum || o.quantum > 1024)
                return "quantum must be in [1,1024]";
        } else if (key == "--packet-layout") {
            if (value == "packed")
                o.packet_layout = rypath::FramePacketLayout::packed;
            else if (value == "hot-cold")
                o.packet_layout = rypath::FramePacketLayout::hot_cold;
            else if (value == "split-trace")
                o.packet_layout = rypath::FramePacketLayout::split_trace;
            else
                return "invalid packet layout";
        } else if (key == "--packet-events") {
            if (!integer(value, o.packet_events) ||
                (o.packet_events != 1 && o.packet_events != 2 && o.packet_events != 4))
                return "packet events must be 1, 2, or 4";
        } else if (key == "--coating-proposal") {
            const auto policy = rypath::parse_frame_coating_proposal(value);
            if (!policy)
                return "coating proposal must be hero-only or shared-diffuse";
            o.coating_proposal = *policy;
        } else if (key == "--texture-graphs") {
            if (value != "auto" && value != "generic")
                return "texture graphs must be auto or generic";
            o.force_generic_texture_graphs = value == "generic";
        } else if (key == "--diffuse-events") {
            if (value != "auto" && value != "generic")
                return "diffuse events must be auto or generic";
            o.specialize_diffuse_events = value == "auto";
        } else if (key == "--group-width") {
            if (!integer(value, o.group_width) || !o.group_width || o.group_width > 256)
                return "group width must be in [1,256]";
        } else if (key == "--shadow-traversal") {
            if (value == "query")
                o.shadow_traversal = rypath::ShadowTraversal::query;
            else if (value == "opaque-auto")
                o.shadow_traversal = rypath::ShadowTraversal::opaque_auto;
            else
                return "invalid shadow traversal: " + std::string(value);
        } else if (key == "--as-build") {
            const auto policy = rypath::parse_acceleration_build_policy(value);
            if (!policy)
                return "invalid acceleration build policy: " + std::string(value);
            o.as_build = *policy;
        } else if (key == "--intersections") {
            if (value == "native")
                o.intersection_profile = rypath::IntersectionProfile::native;
            else if (value == "compensated")
                o.intersection_profile = rypath::IntersectionProfile::compensated;
            else
                return "invalid intersections profile: " + std::string(value);
        } else if (key == "--width") {
            if (!integer(value, o.width) || !o.width)
                return "invalid width";
        } else if (key == "--height") {
            if (!integer(value, o.height) || !o.height)
                return "invalid height";
        } else if (key == "--frames") {
            if (!integer(value, o.frames) || !o.frames)
                return "invalid frames";
        } else if (key == "--warmup") {
            if (!integer(value, o.warmup))
                return "invalid warmup";
        } else if (key == "--seed") {
            if (!integer(value, o.seed))
                return "invalid seed";
        } else if (key == "--material-seed") {
            if (!integer(value, o.material_seed))
                return "invalid material seed";
        } else
            return "unknown option: " + std::string(key);
    }
    if (seen.contains("--area-output") && o.estimator != rypath::FrameEstimator::area_replay)
        return "area output requires area-replay estimator";
    if ((seen.contains("--area-history-cap") || seen.contains("--area-history-cap-policy")) &&
        (o.estimator != rypath::FrameEstimator::area_replay ||
         o.area_path_domain != rypath::FrameAreaPathDomain::enhanced))
        return "area history cap and policy require Enhanced Area replay";
    if (o.history_cap_policy == rypath::FrameHistoryCapPolicy::duplication) {
        if (o.execution != rypath::FrameExecution::wavefront ||
            o.area_reuse != rypath::FrameAreaReuse::full)
            return "duplication history cap requires full-reuse wavefront Enhanced Area";
        if (seen.contains("--area-duplication") &&
            o.area_duplication != rypath::FrameAreaDuplication::initial_seed)
            return "duplication history cap requires initial-seed duplication; explicit mode "
                   "conflicts";
    }
    if (seen.contains("--area-path-domain") && o.estimator != rypath::FrameEstimator::area_replay)
        return "area path domain requires area-replay estimator";
    if (seen.contains("--area-contribution-replay") &&
        !rypath::frame_area_contribution_family(o.area_path_domain))
        return "area contribution replay requires contribution path domain";
    if (rypath::frame_area_contribution_family(o.area_path_domain)) {
        if (o.execution != rypath::FrameExecution::wavefront ||
            o.packet_layout != rypath::FramePacketLayout::packed || o.packet_events != 1)
            return "contribution path domain requires packed wavefront state and one event";
        if (o.demo || o.spectral_transport == rypath::SpectralTransportSelection::scalar ||
            o.spectral_transport == rypath::SpectralTransportSelection::packet)
            return "contribution path domain requires a PBRT scene with effective hero transport";
    }
    if (o.primary_hit_reuse &&
        (o.estimator != rypath::FrameEstimator::area_replay ||
         o.area_path_domain != rypath::FrameAreaPathDomain::enhanced ||
         o.area_reuse != rypath::FrameAreaReuse::full || o.enhanced_direct_split ||
         o.enhanced_temporal_reprojection || o.selective_reuse != rypath_selective::Mode::full ||
         o.intersection_profile != rypath::IntersectionProfile::native))
        return "primary hit reuse requires opaque vacuum native packed Enhanced Area";
    if (o.exact_mutation_reuse &&
        (o.estimator != rypath::FrameEstimator::area_replay ||
         o.area_path_domain != rypath::FrameAreaPathDomain::enhanced ||
         o.area_reuse != rypath::FrameAreaReuse::full || o.enhanced_direct_split ||
         o.selective_reuse != rypath_selective::Mode::full))
        return "exact mutation reuse requires full Enhanced Area replay";
    if ((o.route_replay_classes || o.enhanced_shade_roles || o.shade_max_threads) &&
        (o.execution != rypath::FrameExecution::wavefront ||
         o.estimator != rypath::FrameEstimator::area_replay ||
         o.area_path_domain != rypath::FrameAreaPathDomain::enhanced ||
         o.packet_layout != rypath::FramePacketLayout::packed || o.packet_events != 1 ||
         o.selective_reuse != rypath_selective::Mode::full || o.fresh_direct_collector ||
         o.compact_direct_residual))
        return "shade role/thread specialization requires packed one-event full-domain Enhanced "
               "wavefront Area without compact direct continuation";
    if (o.shade_max_threads && o.shade_max_threads < o.group_width)
        return "shade max threads must cover group width";
    if (o.area_discovery != rypath::FrameAreaDiscovery::canonical &&
        (o.estimator != rypath::FrameEstimator::area_replay ||
         o.area_path_domain != rypath::FrameAreaPathDomain::enhanced ||
         o.execution != rypath::FrameExecution::wavefront ||
         o.packet_layout != rypath::FramePacketLayout::packed || o.packet_events != 1 ||
         o.enhanced_direct_split || o.selective_reuse != rypath_selective::Mode::full))
        return "delta-unit discovery requires full-domain packed one-event Enhanced Area without "
               "direct split";
    if (o.route_replay_classes &&
        (o.area_reuse != rypath::FrameAreaReuse::full || o.enhanced_direct_split))
        return "replay class routing requires full unsplit Enhanced Area reuse";
    if (o.fresh_direct_collector && (!o.enhanced_direct_split || o.compact_enhanced_pairs))
        return "fresh direct collector requires direct split, "
               "uncompressed pairs";
    if (o.compact_direct_residual && !o.enhanced_direct_split)
        return "compact direct continuation requires direct split";
    if (o.enhanced_direct_split &&
        (o.estimator != rypath::FrameEstimator::area_replay ||
         o.area_path_domain != rypath::FrameAreaPathDomain::enhanced ||
         o.contribution_replay != rypath::FrameContributionReplay::prefix || o.mutation_steps ||
         o.enhanced_suffix_cache || o.enhanced_temporal_reprojection ||
         o.area_duplication != rypath::FrameAreaDuplication::off ||
         o.history_cap_policy != rypath::FrameHistoryCapPolicy::fixed))
        return "direct split requires Enhanced prefix Area, zero mutations, "
               "suffix/motion/duplication off and fixed history cap";
    if (o.selective_tile_size != 1 && o.selective_reuse == rypath_selective::Mode::full)
        return "selective layout requires a selective mask";
    if (o.compact_selective && o.selective_reuse == rypath_selective::Mode::full)
        return "compact selective execution requires a selective mask";
    if (o.selective_reuse != rypath_selective::Mode::full &&
        (o.estimator != rypath::FrameEstimator::area_replay ||
         o.execution != rypath::FrameExecution::wavefront ||
         o.area_path_domain != rypath::FrameAreaPathDomain::enhanced ||
         o.area_reuse != rypath::FrameAreaReuse::full || o.mutation_steps ||
         o.spatial_mode != rypath::FrameSpatialMode::shared ||
         o.area_stencil != rypath::FrameAreaStencil::paired_gaussian16 ||
         o.compact_enhanced_pairs || o.enhanced_temporal_reprojection ||
         o.area_duplication != rypath::FrameAreaDuplication::off ||
         o.history_cap_policy != rypath::FrameHistoryCapPolicy::fixed))
        return "selective reuse requires Enhanced full one-map paired Area and zero mutations";
    if (o.area_reuse == rypath::FrameAreaReuse::fresh &&
        (o.estimator != rypath::FrameEstimator::area_replay ||
         o.execution != rypath::FrameExecution::wavefront ||
         o.area_path_domain != rypath::FrameAreaPathDomain::enhanced || o.mutation_steps != 0 ||
         o.spatial_mode != rypath::FrameSpatialMode::all || o.compact_enhanced_pairs ||
         o.enhanced_temporal_reprojection ||
         o.area_duplication != rypath::FrameAreaDuplication::off))
        return "fresh extraction requires Enhanced wavefront Area, zero mutations, full spatial "
               "mode and no reprojection/compaction/duplication";
    if (rypath_stochastic_spatial::enabled(o.spatial_mode) &&
        (o.execution != rypath::FrameExecution::wavefront ||
         o.estimator != rypath::FrameEstimator::area_replay ||
         o.area_path_domain != rypath::FrameAreaPathDomain::enhanced ||
         o.area_stencil != rypath::FrameAreaStencil::paired_gaussian16))
        return "stochastic spatial pairs require wavefront Enhanced paired-gaussian16";
    if (o.area_duplication != rypath::FrameAreaDuplication::off &&
        (o.execution != rypath::FrameExecution::wavefront ||
         o.estimator != rypath::FrameEstimator::area_replay ||
         o.area_path_domain != rypath::FrameAreaPathDomain::enhanced))
        return "area duplication diagnostics require wavefront Enhanced Area";
    if (seen.contains("--history-limit") &&
        o.reconstruction != rypath::ReconstructionMode::temporal)
        return "signed history controls require temporal reconstruction";
    if ((seen.contains("--variance-policy") || seen.contains("--variance-prefilter") ||
         seen.contains("--strict-spatial-segments")) &&
        o.reconstruction != rypath::ReconstructionMode::temporal)
        return "variance and spatial segment options require temporal reconstruction";
    if (seen.contains("--variance-prefilter") &&
        o.variance_policy != rypath::SpatialVariancePolicy::center)
        return "variance prefilter requires center variance policy";
    if ((seen.contains("--metalfx-guide-policy") || seen.contains("--metalfx-exposure")) &&
        o.reconstruction != rypath::ReconstructionMode::metalfx)
        return "metalfx guide policy and exposure require metalfx reconstruction";
    if (!seen.contains("--guide-cache"))
        o.guide_cache = o.reconstruction == rypath::ReconstructionMode::temporal ||
                        o.reconstruction == rypath::ReconstructionMode::metalfx;
    if (o.guide_cache &&
        (!o.reconstruction || o.reconstruction == rypath::ReconstructionMode::raw_rgb))
        return "guide cache requires temporal or metalfx reconstruction";
    if (o.as_build != rypath::AccelerationBuildPolicy::default_build &&
        o.intersection_profile != rypath::IntersectionProfile::native)
        return "fast acceleration builds require native intersections";
    if (!o.reconstruction && (seen.contains("--output-width") || seen.contains("--output-height") ||
                              !o.reconstructed_capture.empty()))
        return "output dimensions and reconstructed capture require reconstruction";
    if (!o.output_width)
        o.output_width = o.width;
    if (!o.output_height)
        o.output_height = o.height;
    if (o.reconstruction && (o.width > rypath::reconstruction_dimension_limit ||
                             o.height > rypath::reconstruction_dimension_limit ||
                             o.output_width > rypath::reconstruction_dimension_limit ||
                             o.output_height > rypath::reconstruction_dimension_limit))
        return "reconstruction dimensions exceed 16384";
    if (o.reconstruction == rypath::ReconstructionMode::raw_rgb &&
        (o.output_width != o.width || o.output_height != o.height))
        return "raw-rgb output dimensions must equal input dimensions";
    if (o.reconstruction == rypath::ReconstructionMode::temporal &&
        (o.output_width != o.width || o.output_height != o.height))
        return "temporal output dimensions must equal input dimensions";
    if (o.reconstruction == rypath::ReconstructionMode::metalfx &&
        (o.output_width < o.width || o.output_height < o.height))
        return "metalfx does not support downscaling";
    if (o.coating_proposal == rypath::FrameCoatingProposal::shared_diffuse &&
        (o.demo || o.spectral_transport != rypath::SpectralTransportSelection::hero ||
         o.execution != rypath::FrameExecution::wavefront ||
         o.packet_layout != rypath::FramePacketLayout::packed || o.packet_events != 1 ||
         (o.estimator == rypath::FrameEstimator::area_replay &&
          o.area_path_domain != rypath::FrameAreaPathDomain::enhanced)))
        return "shared-diffuse coating proposals require explicit PBRT hero packed one-event "
               "wavefront independent or Enhanced frames";
    if (o.capture_frame.has_value() != !o.capture_path.empty())
        return "--capture-frame and --capture-path require each other";
    if (o.capture_frame && *o.capture_frame >= o.warmup + o.frames)
        return "capture frame must be less than warmup + frames (zero-based absolute frame)";
    if (o.motion_offset && (o.frames < 8 || o.frames % 4 != 0))
        return "motion requires at least eight measured frames divisible by four";
    if (!o.capture_path.empty() && o.capture_path.extension() != ".gputrace")
        return "--capture-path requires .gputrace";
    if ((o.packet_events != 1 || o.packet_layout != rypath::FramePacketLayout::packed) &&
        o.execution != rypath::FrameExecution::wavefront)
        return "packet scheduling controls require wavefront execution";
    if (o.packet_layout == rypath::FramePacketLayout::split_trace && o.packet_events != 1)
        return "split packet trace requires --packet-events 1";
    if (!o.reconstructed_capture.empty() && o.reconstructed_capture.extension() != ".exr")
        return "--reconstructed-capture requires .exr";
    if (o.estimator == rypath::FrameEstimator::area_replay &&
        o.execution != rypath::FrameExecution::wavefront)
        return "area-replay requires wavefront execution";
    if (o.demo == !o.scene.empty())
        return "choose exactly one of --scene and --demo";
    if (o.output.empty())
        return "--output is required";
    if (!o.capture.empty() && o.capture.extension() != ".exr")
        return "--capture requires .exr";
    if (!o.preview.empty() && o.preview.extension() != ".png")
        return "--preview requires .png";
    if (o.width > INT32_MAX || o.height > INT32_MAX ||
        std::uint64_t(o.width) * o.height > UINT32_MAX)
        return "resolution exceeds pixel indexing limit";
    if (o.warmup > UINT64_MAX - o.frames)
        return "frame sample count overflow";
    if (!o.reconstructed_samples.empty() &&
        (o.reconstructed_capture.empty() ||
         *o.reconstructed_samples.rbegin() >= o.warmup + o.frames - 1))
        return "additional reconstructed samples require a reconstructed capture and must precede "
               "the final sample";
    return {};
}
// Keep a descriptor for each reservation; verify inode ownership before publication.
class Output {
    fs::path path_, pending_;
    int descriptor_ = -1, pending_descriptor_ = -1;
    static bool same(int fd, const fs::path &path) {
        struct stat a {
        }, b{};
        return ::fstat(fd, &a) == 0 && ::lstat(path.c_str(), &b) == 0 && a.st_dev == b.st_dev &&
               a.st_ino == b.st_ino;
    }

  public:
    ~Output() {
        if (descriptor_ >= 0)
            ::close(descriptor_);
        if (pending_descriptor_ >= 0)
            ::close(pending_descriptor_);
    }
    void reserve(const fs::path &path) {
        path_ = path;
        pending_ = path;
        pending_ += ".pending";
        descriptor_ = ::open(path_.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (descriptor_ < 0)
            throw std::runtime_error("could not reserve fresh output: " + path.string());
        constexpr std::string_view initial = "{\"schema\":1,\"status\":\"reserved\"}\n";
        if (::write(descriptor_, initial.data(), initial.size()) !=
            static_cast<ssize_t>(initial.size()))
            throw std::runtime_error("could not write output reservation");
        pending_descriptor_ = ::open(pending_.c_str(), O_WRONLY | O_CREAT | O_EXCL, 0600);
        if (pending_descriptor_ < 0)
            throw std::runtime_error("could not reserve pending output: " + pending_.string());
    }
    void publish(std::string_view data) {
        while (!data.empty()) {
            const auto n = ::write(pending_descriptor_, data.data(), data.size());
            if (n < 0 && errno == EINTR)
                continue;
            if (n <= 0)
                throw std::runtime_error("report write failed");
            data.remove_prefix(std::size_t(n));
        }
        if (::fsync(pending_descriptor_) || !same(descriptor_, path_) ||
            !same(pending_descriptor_, pending_) || ::rename(pending_.c_str(), path_.c_str()))
            throw std::runtime_error("report publication failed");
    }
    void image(const rypath::Film &film, bool exr,
               std::span<const std::pair<std::string, std::string>> metadata = {}) {
        if (!same(descriptor_, path_) || !same(pending_descriptor_, pending_))
            throw std::runtime_error("capture reservation changed");
        const auto error =
            exr ? rypath::write_exr(film, pending_, rypath::ExrPrecision::float32, metadata)
                : rypath::write_png(film, pending_);
        if (!error.empty())
            throw std::runtime_error(error);
        if (!same(descriptor_, path_) || ::rename(pending_.c_str(), path_.c_str()))
            throw std::runtime_error("capture publication failed");
    }
    void linear_rgb(const rypath::ReconstructionCapture &image,
                    std::span<const std::pair<std::string, std::string>> metadata) {
        if (image.status != rypath::GeometryStatus::success ||
            image.linear_rgb.size() != std::uint64_t(image.width) * image.height)
            throw std::runtime_error("incomplete reconstructed RGB capture");
        if (!same(descriptor_, path_) || !same(pending_descriptor_, pending_))
            throw std::runtime_error("reconstructed capture reservation changed");
        std::vector<float> rgb;
        rgb.reserve(image.linear_rgb.size() * 3);
        for (const auto &pixel : image.linear_rgb)
            rgb.insert(rgb.end(), pixel.begin(), pixel.end());
        if (::ftruncate(pending_descriptor_, 0))
            throw std::runtime_error("could not truncate reconstructed capture reservation");
        std::uint64_t end = 0;
        bool write_failed = false;
        const auto error = rypath::encode_exr(
            {image.width, image.height, rgb, rypath::ExrPrecision::float32, metadata},
            [&](std::uint64_t offset, std::span<const std::uint8_t> bytes) {
                const auto maximum = std::uint64_t(std::numeric_limits<off_t>::max());
                if (offset > maximum || bytes.size() > maximum - offset) {
                    write_failed = true;
                    return false;
                }
                while (!bytes.empty()) {
                    const auto requested =
                        std::min<std::size_t>(bytes.size(), std::numeric_limits<ssize_t>::max());
                    const auto written =
                        ::pwrite(pending_descriptor_, bytes.data(), requested, off_t(offset));
                    if (written < 0 && errno == EINTR)
                        continue;
                    if (written <= 0) {
                        write_failed = true;
                        return false;
                    }
                    offset += std::uint64_t(written);
                    bytes = bytes.subspan(std::size_t(written));
                }
                end = std::max(end, offset);
                return true;
            },
            {.max_dimension = std::max(image.width, image.height),
             .retained_bytes = rgb.size() * sizeof(float)});
        if (write_failed || !error.empty())
            throw std::runtime_error(write_failed ? "reconstructed EXR positioned write failed"
                                                  : error);
        if (::ftruncate(pending_descriptor_, off_t(end)) || ::fsync(pending_descriptor_) ||
            !same(descriptor_, path_) || !same(pending_descriptor_, pending_) ||
            ::rename(pending_.c_str(), path_.c_str()))
            throw std::runtime_error("reconstructed capture publication failed");
    }
};
fs::path reconstructed_sample_path(const Options &options, std::uint64_t sample) {
    const auto &final = options.reconstructed_capture;
    return final.parent_path() /
           (final.stem().string() + "-sample-" + std::to_string(sample) + ".exr");
}
void validate_paths(const Options &o, const std::vector<fs::path> &inputs) {
    std::set<fs::path> outputs;
    std::vector<fs::path> requested{o.output, o.capture, o.preview, o.reconstructed_capture,
                                    o.capture_path};
    for (const auto sample : o.reconstructed_samples)
        requested.push_back(reconstructed_sample_path(o, sample));
    for (const auto &path : requested) {
        if (path.empty())
            continue;
        for (auto candidate : {path, fs::path(path.string() + ".pending")}) {
            const auto canonical = fs::weakly_canonical(fs::absolute(candidate));
            if (!outputs.insert(canonical).second)
                throw std::runtime_error("outputs alias each other");
            for (const auto &input : inputs)
                if (canonical == fs::weakly_canonical(fs::absolute(input)))
                    throw std::runtime_error("output aliases scene input dependency");
            if (fs::exists(candidate) || fs::is_symlink(candidate))
                throw std::runtime_error("outputs must be fresh: " + candidate.string());
        }
    }
}
void set_parameter(rypath::pbrt::Descriptor &d, std::string name,
                   std::optional<std::int32_t> value) {
    // Preserve the preflight-selected last matching parameters while indices move.
    std::vector<rypath::pbrt::Parameter> effective;
    for (const auto index : d.effective_authored)
        effective.push_back(d.authored.parameters[index]);
    d.authored.parameters = std::move(effective);
    std::erase_if(d.authored.parameters, [&](const auto &p) { return p.name == name; });
    std::erase_if(d.inherited, [&](const auto &p) { return p.parameter->name == name; });
    if (value) {
        rypath::pbrt::Parameter p;
        p.type = "integer";
        p.name = name;
        rypath::pbrt::Value v;
        v.kind = rypath::pbrt::ValueKind::integer;
        v.integer = *value;
        v.number = *value;
        v.text = std::to_string(*value);
        p.values.push_back(v);
        d.authored.parameters.push_back(p);
    }
    d.effective_authored.clear();
    for (std::size_t i = 0; i < d.authored.parameters.size(); ++i)
        d.effective_authored.push_back(i);
}
// Overrides apply only to this benchmark's checked copy, before rendering translation.
std::vector<std::string> overrides(rypath::pbrt::Result &checked, const Options &o) {
    std::vector<std::string> provenance;
    for (const auto &[name, type] :
         {std::pair{"Sampler", "independent"}, std::pair{"Film", "rgb"}}) {
        if (std::ranges::none_of(checked.scene->options,
                                 [&](const auto &d) { return d.authored.name == name; })) {
            rypath::pbrt::Descriptor descriptor;
            descriptor.authored.name = name;
            rypath::pbrt::Value value;
            value.kind = rypath::pbrt::ValueKind::string;
            value.text = type;
            descriptor.authored.arguments.push_back(value);
            checked.scene->options.push_back(std::move(descriptor));
            provenance.push_back(std::string("implicit ") + name +
                                 " overridden for frame benchmark");
        }
    }
    for (auto &d : checked.scene->options) {
        if (d.authored.name == "Film" || d.authored.name == "Sampler" ||
            d.authored.name == "Integrator") {
            const auto retain = [&](const auto &p, std::string_view source) {
                std::string text =
                    std::string(source) + " " + d.authored.name + " " + p.type + " " + p.name;
                for (const auto &v : p.values)
                    text += " " + v.text;
                provenance.push_back(text);
            };
            for (const auto &p : d.authored.parameters)
                retain(p, "authored");
            for (const auto &p : d.inherited)
                retain(*p.parameter, "inherited");
        }
        if (d.authored.name == "Integrator") {
            provenance.push_back("authored Integrator " + d.authored.arguments.front().text);
            if (d.authored.arguments.front().text == "bdpt")
                d.authored.arguments.front().text = "path";
        } else if (d.authored.name == "Sampler") {
            provenance.push_back("authored Sampler " + d.authored.arguments.front().text);
            d.authored.arguments.front().text = "independent";
            d.authored.parameters.clear();
            d.inherited.clear();
            d.effective_authored.clear();
            set_parameter(d, "pixelsamples", 1);
        } else if (d.authored.name == "Film") {
            set_parameter(d, "xresolution", std::int32_t(o.width));
            set_parameter(d, "yresolution", std::int32_t(o.height));
            set_parameter(d, "maxcomponentvalue", {});
        }
    }
    return provenance;
}
struct Observation : rypath::FrameStatisticsSample {
    rypath::frame_benchmark::MotionPose pose;
    std::optional<rypath::FrameCamera> camera;
    std::array<float, 2> film_jitter{};
    bool coherent_film_jitter = false;
    std::uint64_t sample_index = 0, completed_samples = 0, camera_upload_bytes = 0,
                  command_count = 0, area_serial = 0, history_generation = 0,
                  completed_evaluations = 0, cached_evaluations = 0,
                  mutation_cached_evaluations = 0, analytic_null_evaluations = 0,
                  logical_evaluations = 0, fresh_candidates = 0, mutation_attempts = 0,
                  mutation_accepts = 0;
    std::uint32_t temporal_candidates = 0, spatial_candidates = 0;
    std::uint32_t canonical_transport_version = 0, fresh_discovery_version = 0;
    rypath::FrameAreaDiscovery area_discovery = rypath::FrameAreaDiscovery::canonical;
    bool area_discovery_capability_verified = false;
    bool diffuse_events = false;
    rypath::FrameCoatingProposal coating_proposal = rypath::FrameCoatingProposal::hero_only;
    std::uint32_t coating_proposal_contract = 0;
    bool coating_proposal_capability_verified = false;
    bool leaf_texture_graphs = false;
    bool history_used = false, temporal_evaluation_cache_used = false;
    bool enhanced_suffix_cache = false;
    bool enhanced_direct_split = false;
    bool compact_direct_residual = false;
    bool fresh_direct_collector = false;
    bool routed_replay_classes = false;
    std::uint64_t direct_residual_paths = 0;
    std::uint32_t enhanced_history_cap = 0;
    rypath::FrameHistoryCapPolicy history_cap_policy = rypath::FrameHistoryCapPolicy::fixed;
    bool enhanced_pair_compaction = false;
    bool stochastic_spatial_pairs = false;
    rypath::FrameAreaReuse area_reuse = rypath::FrameAreaReuse::full;
    rypath_selective::Mode selective_reuse = rypath_selective::Mode::full;
    bool compact_selective = false;
    std::uint32_t selective_tile_size = 1;
    std::uint32_t selective_area_pixels = 0, selective_pair_pixels = 0;
    std::uint32_t selective_pt_paths = 0, selective_area_paths = 0;
    rypath::FrameSpatialMode spatial_mode = rypath::FrameSpatialMode::all;
    std::uint32_t stochastic_forward_atlas = 0, stochastic_canonical_atlas = 0;
    bool enhanced_temporal_reprojection_requested = false;
    bool enhanced_temporal_reprojection = false, enhanced_temporal_reprojection_used = false;
    std::uint64_t enhanced_geometry_generated = 0, enhanced_geometry_reused = 0;
    std::array<std::uint64_t, 4> enhanced_motion_routes{};
    std::uint64_t compacted_null_evaluations = 0;
    std::array<std::uint64_t, 3> enhanced_suffix_hits{};
    std::uint64_t enhanced_suffix_misses = 0;
    std::array<std::uint64_t, 4> primary_hit_counts{};
    std::uint64_t primary_hit_cache_bytes = 0;
    rypath::FrameMutationPolicy mutation_policy = rypath::FrameMutationPolicy::legacy;
    rypath::FrameAreaStencil area_stencil = rypath::FrameAreaStencil::adjacent;
    rypath::FrameAreaAtlasInfo paired_atlas{};
    rypath::FrameAreaDuplicationInfo duplication{};
    rypath::FrameContributionReplay contribution_replay = rypath::FrameContributionReplay::full;
    std::array<std::int32_t, 4> area_stencil_offsets{};
    rypath::GPUStageDiagnostics gpu_stages;
    rypath::FrameWorkDiagnostics path_work;
    rypath::FrameStatisticsSample pipeline;
    std::optional<rypath::ReconstructionInfo> reconstruction;
    double reconstruction_wall_seconds = 0;
    bool reconstruction_started = false;
    std::string diagnostic;
};
void write_path_work(std::ostream &out, const rypath::FrameWorkDiagnostics &d) {
    out << "{\"requested\":" << (d.requested ? "true" : "false")
        << ",\"complete\":" << (d.complete ? "true" : "false") << ",\"status\":" << quote(d.status)
        << ",\"packet_step_invocations_supported\":"
        << (d.packet_step_invocations_supported ? "true" : "false")
        << ",\"state_pool_bytes\":" << d.state_pool_bytes << ",\"passes\":[";
    bool first = true;
    for (const auto &p : d.passes) {
        if (!first)
            out << ',';
        first = false;
        out << "{\"kind\":" << quote(p.kind) << ",\"index\":" << p.index
            << ",\"commands\":" << p.commands << ",\"encoded_rounds\":" << p.encoded_rounds
            << ",\"packet_step_invocations\":";
        if (d.packet_step_invocations_supported && d.complete)
            out << p.packet_step_invocations;
        else
            out << "null";
        out << ",\"completed_evaluations\":" << p.completed_evaluations
            << ",\"boundary_active_sum\":" << p.boundary_active_sum
            << ",\"imports\":{\"available\":" << (p.imports.available ? "true" : "false")
            << ",\"structural_nulls\":" << p.imports.structural_nulls
            << ",\"cached_mutations\":" << p.imports.cached_mutations
            << ",\"generic_replay\":" << p.imports.categories[0]
            << ",\"owned_endpoint\":" << p.imports.categories[1]
            << ",\"interior\":" << p.imports.categories[2] << ",\"suffix_hits\":["
            << p.imports.suffix_hits[0] << ',' << p.imports.suffix_hits[1] << ','
            << p.imports.suffix_hits[2] << ']' << ",\"suffix_misses\":" << p.imports.suffix_misses
            << '}' << ",\"boundary_active_max\":" << p.boundary_active_max
            << ",\"encode_seconds\":" << p.encode_seconds << ",\"gpu_seconds\":";
        if (p.gpu_time_valid)
            out << p.gpu_seconds;
        else
            out << "null";
        out << ",\"inter_command_seconds\":";
        if (p.gpu_time_valid)
            out << p.inter_command_seconds;
        else
            out << "null";
        out << '}';
    }
    out << "]}";
}
void write_stages(std::ostream &out, const rypath::GPUStageDiagnostics &d) {
    out << "{\"requested\":" << (d.requested ? "true" : "false")
        << ",\"complete\":" << (d.complete ? "true" : "false") << ",\"status\":" << quote(d.status)
        << ",\"sampling_mode\":" << quote(d.sampling_mode)
        << ",\"structural_overhead\":" << (d.structural_overhead ? "true" : "false")
        << ",\"intervals_may_overlap\":true,\"stages\":[";
    bool first = true;
    for (const auto &s : d.stages) {
        if (!first)
            out << ',';
        first = false;
        out << "{\"name\":" << quote(s.name) << ",\"dispatches\":" << s.dispatches
            << ",\"seconds\":";
        if (s.valid)
            out << s.seconds;
        else
            out << "null";
        out << '}';
    }
    out << "]}";
}
void write_camera(std::ostream &out, const std::optional<rypath::FrameCamera> &camera) {
    if (!camera) {
        out << "null";
        return;
    }
    const auto point = [&](std::string_view name, const rypath::GeometryPoint &value) {
        out << ',' << quote(name) << ":[" << value.x << ',' << value.y << ',' << value.z << ']';
    };
    out << "{\"kind\":" << quote(camera->raster_camera ? "raster" : "demo");
    if (camera->raster_camera) {
        point("origin", camera->raster_camera->origin);
        point("corner", camera->raster_camera->corner);
        point("dx", camera->raster_camera->dx);
        point("dy", camera->raster_camera->dy);
    } else {
        point("origin", camera->camera.origin);
        point("target", camera->camera.target);
        point("up", camera->camera.up);
        out << ",\"vertical_fov_degrees\":" << camera->camera.vertical_fov_degrees;
    }
    out << '}';
}
void write_counters(std::ostream &out, const rypath::ReconstructionCounters &c) {
    const std::array<std::pair<const char *, std::uint32_t>, 16> fields{
        {{"failure", c.failure},
         {"completed", c.completed},
         {"color_negative", c.color_negative},
         {"color_high", c.color_high},
         {"albedo_clamped", c.albedo_clamped},
         {"roughness_clamped", c.roughness_clamped},
         {"mix_fallback", c.mix_fallback},
         {"measured_fallback", c.measured_fallback},
         {"fourier_fallback", c.fourier_fallback},
         {"layered_approximation", c.layered_approximation},
         {"transmission_approximation", c.transmission_approximation},
         {"normal_approximation", c.normal_approximation},
         {"passthrough", c.passthrough},
         {"media_approximation", c.media_approximation},
         {"invalid_previous", c.invalid_previous},
         {"background", c.background}}};
    out << '{';
    for (std::size_t i = 0; i < fields.size(); ++i) {
        if (i)
            out << ',';
        out << quote(fields[i].first) << ':' << fields[i].second;
    }
    out << '}';
}
void write_duplication(std::ostream &out, const rypath::FrameAreaDuplicationInfo &d) {
    if (!d.version) {
        out << "null";
        return;
    }
    if (d.histogram.size() != 291)
        throw std::runtime_error("Duplication summary histogram size mismatch");
    out << "{\"mode\":" << quote(rypath::frame_area_duplication_name(d.mode))
        << ",\"version\":" << d.version << ",\"denominator\":" << d.denominator
        << ",\"edge_policy\":\"17x17-exclude-center-oob-zero-fixed288\""
        << ",\"equality_policy\":" << quote(rypath::frame_area_duplication_key_policy(d.mode))
        << ",\"independence_claim\":false"
        << ",\"valid_pixels\":" << d.valid_pixels << ",\"null_pixels\":" << d.null_pixels
        << ",\"unknown_pixels\":" << d.unknown_pixels << ",\"mean_d\":" << d.mean_d
        << ",\"histogram\":[";
    for (std::size_t i = 0; i < d.histogram.size(); ++i) {
        if (i)
            out << ',';
        out << d.histogram[i];
    }
    out << "]}";
}
void write_paired_atlas(std::ostream &out, const rypath::FrameAreaAtlasInfo &atlas,
                        bool include_poses = true) {
    if (!atlas.version) {
        out << "null";
        return;
    }
    out << "{\"version\":" << atlas.version << ",\"widths\":[";
    for (unsigned k = 0; k < 4; ++k) {
        if (k)
            out << ',';
        out << atlas.widths[k];
    }
    out << "],\"sigma\":" << atlas.sigma << ",\"iterations\":" << atlas.iterations << ",\"seed\":["
        << atlas.seed[0] << ',' << atlas.seed[1] << "]"
        << ",\"sha256\":" << quote(atlas.sha256) << ",\"entry_count\":" << atlas.entry_count
        << ",\"asset_bytes\":" << atlas.asset_bytes;
    if (include_poses) {
        out << ",\"poses\":[";
        for (unsigned k = 0; k < 4; ++k) {
            if (k)
                out << ',';
            out << '[' << atlas.poses[k][0] << ',' << atlas.poses[k][1] << ',' << atlas.poses[k][2]
                << ']';
        }
        out << ']';
    }
    out << '}';
}
std::string paired_atlas_widths(const rypath::FrameAreaAtlasInfo &atlas) {
    return std::to_string(atlas.widths[0]) + "," + std::to_string(atlas.widths[1]) + "," +
           std::to_string(atlas.widths[2]) + "," + std::to_string(atlas.widths[3]);
}
std::string paired_atlas_poses(const rypath::FrameAreaAtlasInfo &atlas) {
    std::ostringstream out;
    out << '[';
    for (unsigned k = 0; k < 4; ++k) {
        if (k)
            out << ',';
        out << '[' << atlas.poses[k][0] << ',' << atlas.poses[k][1] << ',' << atlas.poses[k][2]
            << ']';
    }
    out << ']';
    return out.str();
}
struct Report {
    rypath::FrameAreaDuplication actual_area_duplication = rypath::FrameAreaDuplication::off;
    rypath::FrameAreaAtlasInfo paired_atlas_identity{};
    Options options;
    rypath::AccelerationBuildInfo acceleration_build;
    std::string diagnostic, device, architecture, integrator, os, source_identity,
        spectral_transport, hero_wavelengths;
    std::uint64_t registry_id = 0, warmup_completed = 0, frames_completed = 0;
    double startup_seconds = 0, warmup_seconds = 0, reconstruction_startup_seconds = 0;
    std::uint32_t max_depth = 0;
    std::optional<bool> effective_diffuse_events;
    std::optional<rypath::FrameCoatingProposal> effective_coating_proposal;
    std::uint32_t coating_proposal_contract = 0;
    bool coating_proposal_capability_verified = false;
    std::string physical_source_identity;
    std::optional<bool> effective_texture_graphs;
    bool packet_controls_effective = false;
    bool area_path_domain_effective = false;
    std::vector<std::string> provenance;
    std::vector<fs::path> dependencies;
    std::vector<Observation> observations;
    std::optional<rypath::ShadowTraversalSelection> shadow_traversal;
    std::string json(int code) const {
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out.precision(17);
        out << "{\"schema\":1,\"benchmark\":\"serial-resident-frame-v1\",\"status\":"
            << quote(code == 0   ? "complete"
                     : code == 2 ? "unavailable"
                                 : "failed")
            << ",\"exit_code\":" << code << ",\"diagnostic\":" << quote(diagnostic)
            << ",\"source_identity\":" << quote(source_identity)
            << ",\"physical_source_identity\":" << quote(physical_source_identity)
            << ",\"build\":" << quote(RYPATH_BUILD_DESCRIPTION) << ",\"os\":" << quote(os)
            << ",\"scene\":" << quote(options.demo ? "demo" : options.scene.string())
            << ",\"motion_offset\":"
            << (options.motion_offset ? precise_float(*options.motion_offset) : "null")
            << ",\"motion_scope\":\"timing only; translation with fixed orientation/lens; "
               "distinct medium interfaces unsupported; source_identity identifies base pose\""
            << ",\"device\":{\"name\":" << quote(device)
            << ",\"architecture\":" << quote(architecture) << ",\"registry_id\":" << registry_id
            << "},\"settings\":{\"width\":" << options.width << ",\"height\":" << options.height
            << ",\"resource_profile\":"
            << quote(rypath::resource_profile_name(options.resource_profile))
            << ",\"reconstruction\":" << quote(reconstruction_name(options.reconstruction))
            << ",\"signed_history_limit\":"
            << (options.reconstruction == rypath::ReconstructionMode::temporal
                    ? std::to_string(options.history_limit)
                    : "null")
            << ",\"guide_cache\":" << (options.guide_cache ? "true" : "false")
            << ",\"variance_policy\":" << quote(variance_policy_name(options.variance_policy))
            << ",\"variance_prefilter\":" << (options.variance_prefilter ? "true" : "false")
            << ",\"strict_spatial_segments\":"
            << (options.strict_spatial_segments ? "true" : "false") << ",\"metalfx_guide_policy\":"
            << quote(metalfx_guide_policy_name(options.metalfx_guide_policy))
            << ",\"metalfx_exposure\":" << precise_float(options.metalfx_exposure)
            << ",\"internal_width\":" << options.width << ",\"internal_height\":" << options.height
            << ",\"film_jitter\":"
            << quote(options.coherent_film_jitter ? "coherent" : "independent")
            << ",\"output_width\":" << options.output_width
            << ",\"output_height\":" << options.output_height
            << ",\"output_pixels_per_input_pixel\":"
            << double(std::uint64_t(options.output_width) * options.output_height) /
                   double(std::uint64_t(options.width) * options.height)
            << ",\"seed\":" << options.seed << ",\"material_seed\":" << options.material_seed
            << ",\"execution\":" << quote(execution_name(options.execution))
            << ",\"spectral_transport\":" << quote(spectral_transport)
            << ",\"requested_hero_wavelengths\":"
            << quote(options.hero_wavelengths ? std::string(rypath::hero_wavelength_sampling_name(
                                                    *options.hero_wavelengths))
                                              : "default")
            << ",\"hero_wavelengths\":" << quote(hero_wavelengths)
            << ",\"requested_area_mutation_policy\":"
            << quote(rypath::frame_mutation_policy_name(options.mutation_policy))
            << ",\"requested_area_reuse\":"
            << quote(rypath::frame_area_reuse_name(options.area_reuse))
            << ",\"selective_layout_requested\":"
            << quote(rypath_selective::layout_name(options.selective_tile_size))
            << ",\"selective_execution_requested\":"
            << quote(options.compact_selective ? "compact" : "mixed")
            << ",\"selective_reuse_requested\":"
            << quote(rypath_selective::name(options.selective_reuse))
            << ",\"effective_area_reuse\":"
            << (area_path_domain_effective
                    ? quote(rypath::frame_area_reuse_name(options.area_reuse))
                    : "null")
            << ",\"requested_area_spatial_mode\":"
            << quote(rypath::frame_spatial_mode_name(options.spatial_mode))
            << ",\"area_spatial_mode\":"
            << quote(area_path_domain_effective
                         ? (rypath::frame_spatial_mode_name(options.spatial_mode))
                         : "not-applicable")
            << ",\"effective_area_spatial_mode\":"
            << (area_path_domain_effective
                    ? quote(rypath::frame_spatial_mode_name(options.spatial_mode))
                    : "null")
            << ",\"stochastic_spatial_law\":"
            << (rypath_stochastic_spatial::enabled(options.spatial_mode)
                    ? rypath_stochastic_spatial::law_version
                    : 0)
            << ",\"requested_area_stencil\":"
            << quote(rypath::frame_area_stencil_name(options.area_stencil))
            << ",\"estimator\":" << quote(estimator_name(options.estimator))
            << ",\"route_replay_classes\":" << (options.route_replay_classes ? "true" : "false")
            << ",\"enhanced_shade_roles\":" << (options.enhanced_shade_roles ? "true" : "false")
            << ",\"shade_max_threads\":" << options.shade_max_threads
            << ",\"requested_area_direct_continuation\":"
            << quote(rypath::frame_direct_continuation_name(options.compact_direct_residual,
                                                            options.fresh_direct_collector))
            << ",\"requested_area_direct_split\":"
            << (options.enhanced_direct_split ? "true" : "false") << ",\"area_direct_split\":"
            << (area_path_domain_effective && options.enhanced_direct_split ? "true" : "false")
            << ",\"effective_area_direct_split\":"
            << (area_path_domain_effective ? (options.enhanced_direct_split ? "true" : "false")
                                           : "null")
            << ",\"area_direct_split_law\":"
            << (area_path_domain_effective && options.enhanced_direct_split ? 1 : 0)
            << ",\"requested_area_path_domain\":"
            << quote(rypath::frame_area_path_domain_name(options.area_path_domain))
            << ",\"area_path_domain\":"
            << quote(options.estimator == rypath::FrameEstimator::area_replay
                         ? rypath::frame_area_path_domain_name(options.area_path_domain)
                         : "not-applicable")
            << ",\"effective_area_path_domain\":"
            << (area_path_domain_effective
                    ? quote(rypath::frame_area_path_domain_name(options.area_path_domain))
                    : "null")
            << ",\"requested_area_contribution_replay\":"
            << quote(rypath::frame_contribution_replay_name(options.contribution_replay))
            << ",\"area_contribution_replay\":"
            << quote(rypath::frame_area_contribution_family(options.area_path_domain)
                         ? rypath::frame_contribution_replay_name(options.contribution_replay)
                         : "not-applicable")
            << ",\"effective_area_contribution_replay\":"
            << (area_path_domain_effective &&
                        rypath::frame_area_contribution_family(options.area_path_domain)
                    ? quote(rypath::frame_contribution_replay_name(options.contribution_replay))
                    : "null")
            << ",\"canonical_transport_version\":"
            << rypath::frame_area_canonical_version(options.area_path_domain)
            << ",\"area_discovery\":"
            << quote(rypath::frame_area_discovery_name(options.area_discovery))
            << ",\"fresh_discovery_version\":"
            << rypath::frame_area_discovery_version(options.area_path_domain,
                                                    options.area_discovery)
            << ",\"contribution_depth\":"
            << (area_path_domain_effective &&
                        rypath::frame_area_contribution_family(options.area_path_domain)
                    ? std::to_string(max_depth)
                    : "null")
            << ",\"contribution_slot_count\":"
            << (area_path_domain_effective &&
                        rypath::frame_area_contribution_family(options.area_path_domain)
                    ? std::to_string(2u * max_depth + 1u)
                    : "null")
            << ",\"area_contract\":"
            << (options.estimator == rypath::FrameEstimator::area_replay
                    ? rypath::area_wire::contract
                    : 0)
            << ",\"replay_contract\":"
            << (options.estimator == rypath::FrameEstimator::area_replay ? rypath_replay::contract
                                                                         : 0)
            << ",\"requested_area_output\":" << quote(area_output_name(options.area_output))
            << ",\"area_output\":"
            << quote(options.estimator == rypath::FrameEstimator::area_replay
                         ? area_output_name(options.area_output)
                         : "not-applicable")
            << ",\"area_target\":"
            << quote(options.estimator == rypath::FrameEstimator::area_replay
                         ? (options.area_path_domain == rypath::FrameAreaPathDomain::enhanced
                                ? "quarter-l1-hybrid-scaled-zero-v4"
                                : "quarter-l1-v1")
                         : "none")
            << ",\"area_source_mis\":"
            << quote(options.estimator == rypath::FrameEstimator::area_replay
                         ? (options.area_path_domain == rypath::FrameAreaPathDomain::enhanced
                                ? (options.area_reuse == rypath::FrameAreaReuse::fresh
                                       ? "fresh-local-selection-v1"
                                       : "enhanced-hybrid-confidence-scaled-mis-v4")
                                : "source-target-mis-v1")
                         : "none")
            << ",\"requested_area_history_cap_policy\":"
            << quote(rypath::frame_history_cap_policy_name(options.history_cap_policy))
            << ",\"effective_area_history_cap_policy\":"
            << (area_path_domain_effective
                    ? quote(rypath::frame_history_cap_policy_name(options.history_cap_policy))
                    : "null")
            << ",\"requested_area_history_cap_max\":" << options.enhanced_history_cap
            << ",\"effective_area_history_cap_max\":"
            << (area_path_domain_effective
                    ? std::to_string(
                          options.area_path_domain == rypath::FrameAreaPathDomain::enhanced
                              ? rypath::frame_temporal_reuse_cap(options.estimator,
                                                                 options.area_reuse,
                                                                 options.enhanced_history_cap)
                              : 0u)
                    : "null")
            << ",\"area_duplication_implied_by_history_cap\":"
            << (options.history_cap_policy == rypath::FrameHistoryCapPolicy::duplication ? "true"
                                                                                         : "false")
            << ",\"requested_area_history_cap\":"
            << (options.history_cap_policy == rypath::FrameHistoryCapPolicy::fixed
                    ? std::to_string(options.enhanced_history_cap)
                    : "null")
            << ",\"area_history_cap_min\":"
            << (options.history_cap_policy == rypath::FrameHistoryCapPolicy::duplication ? "1"
                                                                                         : "null")
            << ",\"area_history_cap_alpha\":"
            << (options.history_cap_policy == rypath::FrameHistoryCapPolicy::duplication ? "0.1"
                                                                                         : "null")
            << ",\"area_temporal_reuse\":"
            << temporal_cap_value(options.history_cap_policy, options.estimator, options.area_reuse,
                                  options.enhanced_history_cap)
            << ",\"primary_hit_reuse\":" << (options.primary_hit_reuse ? "true" : "false")
            << ",\"exact_mutation_reuse\":" << (options.exact_mutation_reuse ? "true" : "false")
            << ",\"mutation_steps\":" << options.mutation_steps << ",\"effective_mutation_steps\":"
            << (options.estimator == rypath::FrameEstimator::area_replay ? options.mutation_steps
                                                                         : 0)
            << ",\"requested_area_temporal_cache\":"
            << (options.cache_temporal_evaluations ? "true" : "false")
            << ",\"area_temporal_cache\":"
            << (options.estimator == rypath::FrameEstimator::area_replay &&
                        options.cache_temporal_evaluations &&
                        options.area_reuse == rypath::FrameAreaReuse::full
                    ? "true"
                    : "false")
            << ",\"requested_area_suffix_cache\":"
            << (options.enhanced_suffix_cache ? "true" : "false") << ",\"area_suffix_cache\":"
            << (options.estimator == rypath::FrameEstimator::area_replay &&
                        options.area_path_domain == rypath::FrameAreaPathDomain::enhanced &&
                        options.contribution_replay == rypath::FrameContributionReplay::prefix &&
                        options.enhanced_suffix_cache &&
                        options.area_reuse == rypath::FrameAreaReuse::full
                    ? "true"
                    : "false")
            << ",\"effective_area_suffix_cache\":"
            << (area_path_domain_effective
                    ? (options.area_path_domain == rypath::FrameAreaPathDomain::enhanced &&
                               options.contribution_replay ==
                                   rypath::FrameContributionReplay::prefix &&
                               options.enhanced_suffix_cache &&
                               options.area_reuse == rypath::FrameAreaReuse::full
                           ? "true"
                           : "false")
                    : "null")
            << ",\"requested_area_pair_compaction\":"
            << (options.compact_enhanced_pairs ? "true" : "false") << ",\"area_pair_compaction\":"
            << (rypath::frame_benchmark::expected_pair_compaction(options) ? "true" : "false")
            << ",\"effective_area_pair_compaction\":"
            << (area_path_domain_effective
                    ? (rypath::frame_benchmark::expected_pair_compaction(options) ? "true"
                                                                                  : "false")
                    : "null")
            << ",\"requested_area_temporal_reprojection\":"
            << quote(options.enhanced_temporal_reprojection ? "dual" : "off")
            << ",\"area_temporal_reprojection\":"
            << quote(options.execution == rypath::FrameExecution::wavefront &&
                             options.estimator == rypath::FrameEstimator::area_replay &&
                             options.area_path_domain == rypath::FrameAreaPathDomain::enhanced &&
                             options.enhanced_temporal_reprojection
                         ? "dual"
                         : "off")
            << ",\"effective_area_temporal_reprojection\":"
            << (area_path_domain_effective
                    ? quote(options.execution == rypath::FrameExecution::wavefront &&
                                    options.area_path_domain ==
                                        rypath::FrameAreaPathDomain::enhanced &&
                                    options.enhanced_temporal_reprojection
                                ? "dual"
                                : "off")
                    : "null")
            << ",\"requested_area_duplication\":"
            << quote(rypath::frame_area_duplication_name(options.area_duplication))
            << ",\"area_duplication\":"
            << quote(rypath::frame_area_duplication_name(actual_area_duplication))
            << ",\"paired_atlas_identity\":";
        write_paired_atlas(out, paired_atlas_identity, false);
        out << ",\"target_scale\":" << options.target_scale
            << ",\"fresh_paths_per_pixel_per_frame\":1"
            << ",\"capacity\":" << options.capacity << ",\"effective_capacity\":"
            << (options.execution == rypath::FrameExecution::wavefront
                    ? std::to_string(std::min<std::uint64_t>(
                          options.capacity, std::uint64_t(options.width) * options.height))
                    : "null")
            << ",\"coating_proposal_requested\":"
            << quote(rypath::frame_coating_proposal_name(options.coating_proposal))
            << ",\"coating_proposal_effective\":"
            << (effective_coating_proposal
                    ? quote(rypath::frame_coating_proposal_name(*effective_coating_proposal))
                    : "null")
            << ",\"coating_proposal_contract\":" << coating_proposal_contract
            << ",\"coating_proposal_capability_verified\":"
            << (coating_proposal_capability_verified ? "true" : "false")
            << ",\"coating_proposal_source\":"
            << (effective_coating_proposal
                    ? quote(rypath::frame_coating_proposal_source_name(*effective_coating_proposal))
                    : "null")
            << ",\"requested_diffuse_events\":"
            << quote(options.specialize_diffuse_events ? "auto" : "generic")
            << ",\"effective_diffuse_events\":"
            << (effective_diffuse_events ? (*effective_diffuse_events ? "true" : "false") : "null")
            << ",\"requested_texture_graphs\":"
            << quote(options.force_generic_texture_graphs ? "generic" : "auto")
            << ",\"effective_texture_graphs\":"
            << (effective_texture_graphs ? quote(*effective_texture_graphs ? "leaf" : "generic")
                                         : "null")
            << ",\"packet_layout\":" << quote(packet_layout_name(options.packet_layout))
            << ",\"packet_events\":" << options.packet_events << ",\"effective_packet_events\":"
            << (packet_controls_effective ? std::to_string(options.packet_events) : "null")
            << ",\"effective_packet_layout\":"
            << (packet_controls_effective ? quote(packet_layout_name(options.packet_layout))
                                          : "null")
            << ",\"quantum\":" << options.quantum << ",\"group_width\":" << options.group_width
            << ",\"profile_stages\":" << (options.profile_stages ? "true" : "false")
            << ",\"capture_path\":" << quote(options.capture_path.string())
            << ",\"capture_frame\":";
        if (options.capture_frame)
            out << *options.capture_frame;
        else
            out << "null";
        out << ",\"intersection_profile\":" << quote(profile_name(options.intersection_profile))
            << ",\"shadow_traversal_requested\":" << quote(shadow_name(options.shadow_traversal))
            << ",\"shadow_traversal_effective\":"
            << (shadow_traversal ? quote(shadow_name(shadow_traversal->effective)) : "null")
            << ",\"opaque_shadow_eligible\":"
            << (shadow_traversal ? (shadow_traversal->eligible ? "true" : "false") : "null")
            << ",\"opaque_shadow_eligibility_reason\":"
            << (shadow_traversal ? quote(shadow_traversal->reason) : "null")
            << ",\"shadow_traversal_fallback_reason\":"
            << quote(shadow_traversal &&
                             options.shadow_traversal == rypath::ShadowTraversal::opaque_auto &&
                             !shadow_traversal->eligible
                         ? shadow_traversal->reason
                         : "")
            << ",\"as_build\":" << quote(rypath::acceleration_build_policy_name(options.as_build))
            << ",\"integrator\":" << quote(integrator) << ",\"max_depth\":" << max_depth
            << ",\"sampler\":\"independent\",\"samples_per_pixel_per_frame\":1,\"footprint_"
               "samples\":1,"
               "\"raw_unclamped\":true,\"submission\":\"serial-submit-wait\"},\"requested_frames\":"
            << options.frames << ",\"requested_warmup\":" << options.warmup
            << ",\"completed_frames\":" << frames_completed
            << ",\"completed_warmup\":" << warmup_completed
            << ",\"shadow_traversal_frames\":{\"opaque_auto\":"
            << (shadow_traversal &&
                        shadow_traversal->effective == rypath::ShadowTraversal::opaque_auto
                    ? frames_completed
                    : 0)
            << ",\"query\":"
            << (shadow_traversal && shadow_traversal->effective == rypath::ShadowTraversal::query
                    ? frames_completed
                    : 0)
            << ",\"excludes_warmup\":true}"
            << ",\"consumed_sample_indices\":" << observations.size()
            << ",\"acceleration_build\":{\"requested\":"
            << quote(rypath::acceleration_build_policy_name(acceleration_build.requested))
            << ",\"effective\":"
            << (acceleration_build.effective
                    ? quote(rypath::acceleration_build_policy_name(*acceleration_build.effective))
                    : "null")
            << ",\"supported\":"
            << (acceleration_build.supported ? (*acceleration_build.supported ? "true" : "false")
                                             : "null")
            << ",\"diagnostic\":" << quote(acceleration_build.diagnostic)
            << ",\"build_cpu_wall_seconds\":" << acceleration_build.build_cpu_wall_seconds
            << ",\"blas_bytes\":" << acceleration_build.blas_bytes
            << ",\"tlas_bytes\":" << acceleration_build.tlas_bytes << ",\"retained_as_bytes\":"
            << acceleration_build.blas_bytes + acceleration_build.tlas_bytes
            << ",\"blas_count\":" << acceleration_build.blas_count
            << ",\"tlas_count\":" << acceleration_build.tlas_count
            << ",\"fast_blas_count\":" << acceleration_build.fast_blas_count
            << ",\"fast_tlas_count\":" << acceleration_build.fast_tlas_count
            << ",\"device_allocated_bytes\":"
            << (acceleration_build.device_allocated_bytes
                    ? std::to_string(*acceleration_build.device_allocated_bytes)
                    : "null")
            << "}"
            << ",\"startup_seconds\":" << startup_seconds
            << ",\"warmup_seconds\":" << warmup_seconds
            << ",\"reconstruction_startup_seconds\":" << reconstruction_startup_seconds
            << ",\"reconstruction_startup_in_first_frame_wall\":true"
            << ",\"frame_completion_fields\":\"complete is raw; pipeline_complete includes "
               "reconstruction\""
            << ",\"pipeline_GPU_scope\":\"raw plus reconstruction commands; CPU gaps excluded; "
               "creation frame omitted because startup GPU probe is not separately timed\""
            << ",\"capture_in_frame_timing\":false,\"GPU_time_source\":\"command-buffer-"
               "timestamps\","
               "\"overrides\":[\"authored resolution -> CLI resolution\","
               "\"authored sampler -> independent\",\"authored sample budget -> fixed 1 spp "
               "footprint\","
               "\"authored seed/material seed -> CLI seeds\",\"BDPT -> path; volpath preserved\","
               "\"finite authored film clamp -> infinity\",\"authored film outputs -> optional CLI "
               "capture\"],"
               "\"provenance\":[";
        for (std::size_t i = 0; i < provenance.size(); ++i) {
            if (i)
                out << ',';
            out << quote(provenance[i]);
        }
        out << "],\"dependencies\":[";
        for (std::size_t i = 0; i < dependencies.size(); ++i) {
            if (i)
                out << ',';
            out << quote(dependencies[i].string());
        }
        out << "],\"frames\":[";
        const auto statistics = rypath::summarize_frames(observations);
        std::vector<rypath::FrameStatisticsSample> pipeline_samples;
        double pipeline_wall = 0;
        std::uint64_t pipeline_count = 0;
        for (const auto &sample : observations) {
            pipeline_samples.push_back(sample.pipeline);
            if (!sample.warmup) {
                pipeline_wall += sample.pipeline.cpu_seconds;
                pipeline_count += sample.pipeline.complete;
            }
        }
        const auto pipeline_statistics = rypath::summarize_frames(pipeline_samples);
        for (std::size_t i = 0; i < observations.size(); ++i) {
            const auto &f = observations[i];
            if (i)
                out << ',';
            out << "{\"sample_index\":" << f.sample_index << ",\"epoch\":" << f.pose.epoch
                << ",\"phase\":" << quote(f.pose.phase) << ",\"motion_offset\":" << f.pose.offset
                << ",\"film_jitter\":[" << f.film_jitter[0] << ',' << f.film_jitter[1] << ']'
                << ",\"coherent_film_jitter\":" << (f.coherent_film_jitter ? "true" : "false")
                << ",\"camera\":";
            write_camera(out, f.camera);
            out << ",\"duplication\":";
            write_duplication(out, f.duplication);
            out << ",\"warmup\":" << (f.warmup ? "true" : "false")
                << ",\"complete\":" << (f.complete ? "true" : "false")
                << ",\"completed_samples\":" << f.completed_samples
                << ",\"camera_upload_bytes\":" << f.camera_upload_bytes
                << ",\"diffuse_events\":" << (f.diffuse_events ? "true" : "false")
                << ",\"coating_proposal\":"
                << quote(rypath::frame_coating_proposal_name(f.coating_proposal))
                << ",\"coating_proposal_contract\":" << f.coating_proposal_contract
                << ",\"coating_proposal_capability_verified\":"
                << (f.coating_proposal_capability_verified ? "true" : "false")
                << ",\"leaf_texture_graphs\":" << (f.leaf_texture_graphs ? "true" : "false")
                << ",\"command_count\":" << f.command_count << ",\"area_serial\":" << f.area_serial
                << ",\"area_contribution_replay\":"
                << (f.complete && rypath::frame_area_contribution_family(options.area_path_domain)
                        ? quote(rypath::frame_contribution_replay_name(f.contribution_replay))
                        : "null")
                << ",\"canonical_transport_version\":" << f.canonical_transport_version
                << ",\"area_discovery\":"
                << quote(rypath::frame_area_discovery_name(f.area_discovery))
                << ",\"area_discovery_capability_verified\":"
                << (f.area_discovery_capability_verified ? "true" : "false")
                << ",\"fresh_discovery_version\":" << f.fresh_discovery_version
                << ",\"history_used\":" << (f.history_used ? "true" : "false")
                << ",\"enhanced_temporal_reprojection_requested\":"
                << (f.enhanced_temporal_reprojection_requested ? "true" : "false")
                << ",\"enhanced_temporal_reprojection\":"
                << (f.enhanced_temporal_reprojection ? "true" : "false")
                << ",\"enhanced_temporal_reprojection_used\":"
                << (f.enhanced_temporal_reprojection_used ? "true" : "false")
                << ",\"enhanced_geometry_generated\":" << f.enhanced_geometry_generated
                << ",\"enhanced_geometry_reused\":" << f.enhanced_geometry_reused
                << ",\"enhanced_motion_routes\":[" << f.enhanced_motion_routes[0] << ','
                << f.enhanced_motion_routes[1] << ',' << f.enhanced_motion_routes[2] << ','
                << f.enhanced_motion_routes[3] << ']' << ",\"enhanced_pair_compaction\":"
                << (f.enhanced_pair_compaction ? "true" : "false") << ",\"area_spatial_mode\":"
                << quote(rypath::frame_spatial_mode_name(f.spatial_mode))
                << ",\"area_direct_split\":" << (f.enhanced_direct_split ? "true" : "false")
                << ",\"compact_direct_residual\":" << (f.compact_direct_residual ? "true" : "false")
                << ",\"fresh_direct_collector\":" << (f.fresh_direct_collector ? "true" : "false")
                << ",\"direct_collector_law\":" << (f.fresh_direct_collector ? 1u : 0u)
                << ",\"direct_collector_state_bytes\":" << (f.fresh_direct_collector ? 48u : 0u)
                << ",\"routed_replay_classes\":" << (f.routed_replay_classes ? "true" : "false")
                << ",\"direct_residual_paths\":" << f.direct_residual_paths
                << ",\"area_reuse\":" << quote(rypath::frame_area_reuse_name(f.area_reuse))
                << ",\"selective_reuse\":" << quote(rypath_selective::name(f.selective_reuse))
                << ",\"selective_layout\":"
                << quote(rypath_selective::layout_name(f.selective_tile_size))
                << ",\"selective_execution\":" << quote(f.compact_selective ? "compact" : "mixed")
                << ",\"selective_pt_paths\":" << f.selective_pt_paths
                << ",\"selective_area_paths\":" << f.selective_area_paths
                << ",\"selective_area_pixels\":" << f.selective_area_pixels
                << ",\"selective_pair_pixels\":" << f.selective_pair_pixels
                << ",\"stochastic_spatial_pairs\":"
                << (f.stochastic_spatial_pairs ? "true" : "false")
                << ",\"stochastic_forward_atlas\":" << f.stochastic_forward_atlas
                << ",\"stochastic_canonical_atlas\":" << f.stochastic_canonical_atlas
                << ",\"spatial_evaluation_maps\":"
                << (f.complete && options.estimator == rypath::FrameEstimator::area_replay
                        ? std::to_string(
                              f.area_reuse == rypath::FrameAreaReuse::fresh ? 0u
                              : f.stochastic_spatial_pairs
                                  ? rypath_stochastic_spatial::evaluations(
                                        {f.stochastic_forward_atlas, f.stochastic_canonical_atlas})
                                  : 4u)
                        : "null")
                << ",\"area_history_cap_policy\":"
                << quote(rypath::frame_history_cap_policy_name(f.history_cap_policy))
                << ",\"enhanced_history_cap_max\":" << f.enhanced_history_cap
                << ",\"enhanced_history_cap\":"
                << (f.history_cap_policy == rypath::FrameHistoryCapPolicy::fixed
                        ? std::to_string(f.enhanced_history_cap)
                        : "null")
                << ",\"compacted_null_evaluations\":" << f.compacted_null_evaluations
                << ",\"enhanced_suffix_cache\":" << (f.enhanced_suffix_cache ? "true" : "false")
                << ",\"enhanced_suffix_hits\":[" << f.enhanced_suffix_hits[0] << ','
                << f.enhanced_suffix_hits[1] << ',' << f.enhanced_suffix_hits[2] << ']'
                << ",\"enhanced_suffix_misses\":" << f.enhanced_suffix_misses

                << ",\"area_mutation_policy\":"
                << quote(options.estimator == rypath::FrameEstimator::area_replay
                             ? rypath::frame_mutation_policy_name(f.mutation_policy)
                             : "not-applicable")
                << ",\"area_stencil\":"
                << quote(options.estimator == rypath::FrameEstimator::area_replay
                             ? rypath::frame_area_stencil_name(f.area_stencil)
                             : "not-applicable")
                << ",\"area_stencil_offsets\":[" << f.area_stencil_offsets[0] << ','
                << f.area_stencil_offsets[1] << ',' << f.area_stencil_offsets[2] << ','
                << f.area_stencil_offsets[3] << ']' << ",\"paired_atlas\":";
            write_paired_atlas(out, f.paired_atlas);
            out << ",\"history_generation\":" << f.history_generation
                << ",\"temporal_candidates\":" << f.temporal_candidates
                << ",\"spatial_candidates\":" << f.spatial_candidates
                << ",\"mutation_attempts\":" << f.mutation_attempts
                << ",\"mutation_accepts\":" << f.mutation_accepts
                << ",\"temporal_evaluation_cache_used\":"
                << (f.temporal_evaluation_cache_used ? "true" : "false")
                << ",\"completed_evaluations\":" << f.completed_evaluations
                << ",\"analytic_null_evaluations\":" << f.analytic_null_evaluations
                << ",\"primary_hit_eligible\":" << f.primary_hit_counts[0]
                << ",\"primary_hit_reused_queries\":" << f.primary_hit_counts[1]
                << ",\"primary_hit_captures\":" << f.primary_hit_counts[2]
                << ",\"primary_hit_physical_queries\":" << f.primary_hit_counts[3]
                << ",\"primary_hit_cache_bytes\":" << f.primary_hit_cache_bytes
                << ",\"mutation_cached_evaluations\":" << f.mutation_cached_evaluations
                << ",\"cached_evaluations\":" << f.cached_evaluations
                << ",\"logical_evaluations\":" << f.logical_evaluations
                << ",\"fresh_candidates\":" << f.fresh_candidates << ",\"gpu_stages\":";
            write_stages(out, f.gpu_stages);
            out << ",\"path_work\":";
            write_path_work(out, f.path_work);
            out << ",\"cpu_wall_seconds\":" << f.cpu_seconds << ",\"gpu_seconds\":";
            if (f.gpu_seconds)
                out << *f.gpu_seconds;
            else
                out << "null";
            out << ",\"pipeline_complete\":" << (f.pipeline.complete ? "true" : "false")
                << ",\"pipeline_cpu_wall_seconds\":" << f.pipeline.cpu_seconds
                << ",\"pipeline_gpu_seconds\":";
            if (f.pipeline.gpu_seconds)
                out << *f.pipeline.gpu_seconds;
            else
                out << "null";
            out << ",\"reconstruction\":";
            if (!options.reconstruction)
                out << "null";
            else {
                out << "{\"mode\":" << quote(reconstruction_name(options.reconstruction))
                    << ",\"variance_policy\":"
                    << quote(variance_policy_name(options.variance_policy))
                    << ",\"variance_prefilter\":" << (options.variance_prefilter ? "true" : "false")
                    << ",\"strict_spatial_segments\":"
                    << (options.strict_spatial_segments ? "true" : "false")
                    << ",\"metalfx_guide_policy\":"
                    << quote(metalfx_guide_policy_name(options.metalfx_guide_policy))
                    << ",\"exposure\":"
                    << (f.reconstruction ? precise_float(f.reconstruction->exposure) : "null")
                    << ",\"attempted\":" << (f.reconstruction_started ? "true" : "false")
                    << ",\"complete\":"
                    << (f.reconstruction &&
                                f.reconstruction->status == rypath::ReconstructionStatus::complete
                            ? "true"
                            : "false")
                    << ",\"cpu_wall_seconds\":" << f.reconstruction_wall_seconds
                    << ",\"gpu_stages\":";
                if (f.reconstruction)
                    write_stages(out, f.reconstruction->gpu_stages);
                else
                    out << "null";
                out << ",\"gpu_seconds\":";
                if (f.reconstruction && f.reconstruction->gpu_time_valid)
                    out << f.reconstruction->gpu_seconds;
                else
                    out << "null";
                out << ",\"command_count\":"
                    << (f.reconstruction ? f.reconstruction->command_count : 0)
                    << ",\"history_reset\":"
                    << (f.reconstruction ? (f.reconstruction->history_reset ? "true" : "false")
                                         : "null")
                    << ",\"defocus_approximation\":"
                    << (f.reconstruction && f.reconstruction->defocus_approximation ? "true"
                                                                                    : "false")
                    << ",\"guide_cache_hit\":"
                    << (f.reconstruction && f.reconstruction->guide_cache_hit ? "true" : "false")
                    << ",\"generated_surface_pixels\":"
                    << (f.reconstruction ? f.reconstruction->generated_surface_pixels : 0)
                    << ",\"width\":" << options.output_width
                    << ",\"height\":" << options.output_height << ",\"history_accepted\":"
                    << (f.reconstruction ? f.reconstruction->history_accepted : 0)
                    << ",\"history_rejected\":"
                    << (f.reconstruction ? f.reconstruction->history_rejected : 0)
                    << ",\"counters\":";
                write_counters(out, f.reconstruction ? f.reconstruction->counters
                                                     : rypath::ReconstructionCounters{});
                out << ",\"diagnostic\":"
                    << quote(f.reconstruction ? f.reconstruction->diagnostic : f.diagnostic) << '}';
            }
            out << ",\"diagnostic\":" << quote(f.diagnostic) << '}';
        }
        out << "],\"summary\":{\"percentile_method\":\"nearest-rank\",\"excludes_warmup_and_failed_"
               "frames\":true,";
        const auto summary = [&](std::string_view name, const rypath::FrameMetricSummary &metric) {
            out << quote(name) << ":{\"count\":" << metric.count << ",\"median_seconds\":";
            if (metric.median_seconds)
                out << *metric.median_seconds;
            else
                out << "null";
            out << ",\"p95_seconds\":";
            if (metric.p95_seconds)
                out << *metric.p95_seconds;
            else
                out << "null";
            out << '}';
        };
        summary("cpu_wall", statistics.cpu);
        out << ',';
        summary("GPU", statistics.gpu);
        out << ",\"missing_GPU_timestamps\":" << statistics.missing_gpu_timestamps
            << "},\"pipeline_summary\":{"
               "\"percentile_method\":\"nearest-rank\",\"excludes_warmup_and_failed_frames\":true,";
        summary("cpu_wall", pipeline_statistics.cpu);
        out << ',';
        summary("GPU", pipeline_statistics.gpu);
        out << ",\"missing_GPU_timestamps\":" << pipeline_statistics.missing_gpu_timestamps
            << ",\"completed_frames\":" << pipeline_count
            << ",\"measured_wall_seconds\":" << pipeline_wall << ",\"frames_per_second\":";
        if (pipeline_wall > 0)
            out << double(pipeline_count) / pipeline_wall;
        else
            out << "null";
        out << "}}\n";
        return out.str();
    }
};
void write_reconstructed(rypath::ReconstructedFrame &frame, Output &reconstructed_capture,
                         const Report &report) {
    const auto &options = report.options;
    const auto info = frame.poll();
    if (options.reconstruction != info.mode)
        throw std::runtime_error("Reconstructed capture mode differs from request");
    const auto captured_pose = rypath::frame_benchmark::motion_pose(
        info.source.sample_index, options.warmup, options.frames, options.motion_offset);
    const auto image = frame.capture();
    if (image.status != rypath::GeometryStatus::success)
        throw std::runtime_error("reconstructed capture failed: " + image.diagnostic);
    const std::vector<std::pair<std::string, std::string>> metadata{
        {"rypath.output.kind",
         info.mode == rypath::ReconstructionMode::metalfx    ? "metalfx-denoised-linear-rgb"
         : info.mode == rypath::ReconstructionMode::temporal ? "temporal-denoised-linear-rgb"
                                                             : "raw-rgb-color-conversion"},
        {"rypath.recon.mode", reconstruction_name(info.mode)},
        {"rypath.recon.signed_history_limit", info.mode == rypath::ReconstructionMode::temporal
                                                  ? std::to_string(options.history_limit)
                                                  : "not-applicable"},
        {"rypath.output.space", "linear-srgb"},
        {"rypath.recon.exposure", precise_float(info.exposure)},
        {"rypath.frame.coating_proposal_requested",
         rypath::frame_coating_proposal_name(info.source.coating_proposal_requested)},
        {"rypath.frame.coating_proposal",
         rypath::frame_coating_proposal_name(info.source.coating_proposal)},
        {"rypath.frame.coating_proposal_contract",
         std::to_string(info.source.coating_proposal_contract)},
        {"rypath.frame.coating_proposal_capability_verified",
         info.source.coating_proposal_capability_verified ? "true" : "false"},
        {"rypath.frame.coating_proposal_source",
         rypath::frame_coating_proposal_source_name(info.source.coating_proposal)},
        {"rypath.recon.requested_exposure", precise_float(options.metalfx_exposure)},
        {"rypath.recon.variance_policy", variance_policy_name(options.variance_policy)},
        {"rypath.recon.variance_prefilter", options.variance_prefilter ? "true" : "false"},
        {"rypath.recon.strict_spatial_segments",
         options.strict_spatial_segments ? "true" : "false"},
        {"rypath.recon.metalfx_guide_policy",
         metalfx_guide_policy_name(options.metalfx_guide_policy)},
        {"rypath.recon.reset", info.history_reset ? "true" : "false"},
        {"rypath.recon.defocus", info.defocus_approximation ? "true" : "false"},
        {"rypath.frame.evaluations", std::to_string(info.source.completed_evaluations)},
        {"rypath.frame.analytic_null_evaluations",
         std::to_string(info.source.analytic_null_evaluations)},
        {"rypath.frame.cached_evaluations", std::to_string(info.source.cached_evaluations)},
        {"rypath.frame.mutation_cached_evaluations",
         std::to_string(info.source.mutation_cached_evaluations)},
        {"rypath.frame.primary_hit_reused_queries",
         std::to_string(info.source.primary_hit_counts[1])},
        {"rypath.frame.primary_hit_eligible", std::to_string(info.source.primary_hit_counts[0])},
        {"rypath.frame.primary_hit_captures", std::to_string(info.source.primary_hit_counts[2])},
        {"rypath.frame.primary_hit_cache_bytes",
         std::to_string(info.source.primary_hit_cache_bytes)},
        {"rypath.frame.logical_evaluations", std::to_string(info.source.logical_evaluations)},
        {"rypath.frame.sample", std::to_string(info.source.sample_index)},
        {"rypath.frame.film_sampling",
         info.source.coherent_film_jitter ? "coherent" : "independent"},
        {"rypath.frame.film_jitter_x", precise_float(info.source.film_jitter[0])},
        {"rypath.frame.film_jitter_y", precise_float(info.source.film_jitter[1])},
        {"rypath.frame.epoch", std::to_string(info.source.epoch)},
        {"rypath.frame.motion_phase", std::string(captured_pose.phase)},
        {"rypath.frame.motion_offset", precise_float(captured_pose.offset)},
        {"rypath.frame.seed", std::to_string(options.seed)},
        {"rypath.frame.material_seed", std::to_string(options.material_seed)},
        {"rypath.frame.estimator", estimator_name(options.estimator)},
        {"rypath.area.direct_split", options.enhanced_direct_split ? "true" : "false"},
        {"rypath.area.direct_continuation",
         rypath::frame_direct_continuation_name(options.compact_direct_residual,
                                                options.fresh_direct_collector)},
        {"rypath.area.direct_split_law", options.enhanced_direct_split ? "1" : "0"},
        {"rypath.area.direct_collector_law", options.fresh_direct_collector ? "1" : "0"},
        {"rypath.area.direct_collector_state_bytes", options.fresh_direct_collector ? "48" : "0"},
        {"rypath.area.path_domain",
         options.estimator == rypath::FrameEstimator::area_replay
             ? rypath::frame_area_path_domain_name(options.area_path_domain)
             : "not-applicable"},
        {"rypath.area.canonical_transport_version",
         std::to_string(rypath::frame_area_canonical_version(options.area_path_domain))},
        {"rypath.area.discovery", rypath::frame_area_discovery_name(options.area_discovery)},
        {"rypath.area.fresh_discovery_version",
         std::to_string(rypath::frame_area_discovery_version(options.area_path_domain,
                                                             options.area_discovery))},
        {"rypath.area.contribution_replay",
         rypath::frame_area_contribution_family(options.area_path_domain)
             ? rypath::frame_contribution_replay_name(info.source.contribution_replay)
             : "not-applicable"},
        {"rypath.area.contribution_depth",
         rypath::frame_area_contribution_family(options.area_path_domain)
             ? std::to_string(report.max_depth)
             : "not-applicable"},
        {"rypath.area.contribution_slot_count",
         rypath::frame_area_contribution_family(options.area_path_domain)
             ? std::to_string(2u * report.max_depth + 1u)
             : "0"},
        {"rypath.area.contract",
         std::to_string(options.estimator == rypath::FrameEstimator::area_replay
                            ? rypath::area_wire::contract
                            : 0)},
        {"rypath.area.output", options.estimator == rypath::FrameEstimator::area_replay
                                   ? area_output_name(options.area_output)
                                   : "not-applicable"},
        {"rypath.area.target",
         options.estimator == rypath::FrameEstimator::area_replay
             ? (options.area_path_domain == rypath::FrameAreaPathDomain::enhanced
                    ? "quarter-l1-hybrid-scaled-zero-v4"
                    : "quarter-l1-v1")
             : "none"},
        {"rypath.area.source_mis",
         options.estimator == rypath::FrameEstimator::area_replay
             ? (options.area_path_domain == rypath::FrameAreaPathDomain::enhanced
                    ? (options.area_reuse == rypath::FrameAreaReuse::fresh
                           ? "fresh-local-selection-v1"
                           : "enhanced-hybrid-confidence-scaled-mis-v4")
                    : "source-target-mis-v1")
             : "none"},
        {"rypath.area.history_cap_req",
         rypath::frame_history_cap_policy_name(options.history_cap_policy)},
        {"rypath.area.history_cap_policy",
         rypath::frame_history_cap_policy_name(info.source.history_cap_policy)},
        {"rypath.area.history_cap_max", std::to_string(info.source.enhanced_history_cap)},
        {"rypath.area.temporal_reuse",
         temporal_cap_value(options.history_cap_policy, options.estimator, options.area_reuse,
                            options.enhanced_history_cap, false)},
        {"rypath.area.primary_hit_reuse", options.primary_hit_reuse ? "true" : "false"},
        {"rypath.area.exact_mutation_reuse", options.exact_mutation_reuse ? "true" : "false"},
        {"rypath.area.mutations",
         std::to_string(options.estimator == rypath::FrameEstimator::area_replay
                            ? options.mutation_steps
                            : 0)},
        {"rypath.area.spatial_mode_requested",
         rypath::frame_spatial_mode_name(options.spatial_mode)},
        {"rypath.area.stochastic_forward_atlas",
         std::to_string(info.source.stochastic_forward_atlas)},
        {"rypath.area.stochastic_canonical_atlas",
         std::to_string(info.source.stochastic_canonical_atlas)},
        {"rypath.area.serial", std::to_string(info.source.area_serial)},
        {"rypath.hero.requested",
         options.hero_wavelengths
             ? std::string(rypath::hero_wavelength_sampling_name(*options.hero_wavelengths))
             : "default"},
        {"rypath.hero.effective", report.hero_wavelengths},
        {"rypath.area.requested_mutation",
         rypath::frame_mutation_policy_name(options.mutation_policy)},
        {"rypath.area.reuse", rypath::frame_area_reuse_name(options.area_reuse)},
        {"rypath.area.spatial_mode", rypath::frame_spatial_mode_name(options.spatial_mode)},
        {"rypath.area.requested_stencil", rypath::frame_area_stencil_name(options.area_stencil)},
        {"rypath.area.mutation_policy",
         options.estimator == rypath::FrameEstimator::area_replay
             ? rypath::frame_mutation_policy_name(info.source.mutation_policy)
             : "not-applicable"},
        {"rypath.area.stencil", options.estimator == rypath::FrameEstimator::area_replay
                                    ? rypath::frame_area_stencil_name(info.source.area_stencil)
                                    : "not-applicable"},
        {"rypath.area.paired_atlas_version", std::to_string(info.source.paired_atlas.version)},
        {"rypath.area.paired_atlas_widths", paired_atlas_widths(info.source.paired_atlas)},
        {"rypath.area.paired_atlas_sigma", std::to_string(info.source.paired_atlas.sigma)},
        {"rypath.area.paired_atlas_iterations",
         std::to_string(info.source.paired_atlas.iterations)},
        {"rypath.area.paired_atlas_seed", std::to_string(info.source.paired_atlas.seed[0]) + "," +
                                              std::to_string(info.source.paired_atlas.seed[1])},
        {"rypath.area.paired_atlas_sha256", info.source.paired_atlas.sha256},
        {"rypath.area.paired_atlas_entry_count",
         std::to_string(info.source.paired_atlas.entry_count)},
        {"rypath.area.paired_atlas_asset_bytes",
         std::to_string(info.source.paired_atlas.asset_bytes)},
        {"rypath.area.paired_atlas_poses", paired_atlas_poses(info.source.paired_atlas)},
        {"rypath.area.stencil_offsets",
         std::to_string(info.source.area_stencil_offsets[0]) + "," +
             std::to_string(info.source.area_stencil_offsets[1]) + "," +
             std::to_string(info.source.area_stencil_offsets[2]) + "," +
             std::to_string(info.source.area_stencil_offsets[3])},
        {"rypath.internal.width", std::to_string(options.width)},
        {"rypath.internal.height", std::to_string(options.height)},
        {"rypath.output.width", std::to_string(image.width)},
        {"rypath.output.height", std::to_string(image.height)},
        {"rypath.frame.resource_profile",
         std::string(rypath::resource_profile_name(options.resource_profile))},
        {"rypath.frame.physical_source_identity", report.physical_source_identity},
        {"rypath.frame.source_identity", report.source_identity},
        {"rypath.frame.source", options.demo ? "demo" : options.scene.string()},
        {"rypath.frame.build", RYPATH_BUILD_DESCRIPTION},
        {"rypath.frame.intersections", profile_name(options.intersection_profile)},
        {"rypath.frame.as_build",
         std::string(rypath::acceleration_build_policy_name(options.as_build))},
        {"rypath.area.temporal_reprojection_requested",
         options.enhanced_temporal_reprojection ? "dual" : "off"},
        {"rypath.area.temporal_reprojection_enabled",
         info.source.enhanced_temporal_reprojection ? "dual" : "off"},
        {"rypath.area.temporal_reprojection_used",
         info.source.enhanced_temporal_reprojection_used ? "true" : "false"},
        {"rypath.area.geometry_generated", std::to_string(info.source.enhanced_geometry_generated)},
        {"rypath.area.geometry_reused", std::to_string(info.source.enhanced_geometry_reused)},
        {"rypath.area.motion_cold", std::to_string(info.source.enhanced_motion_routes[0])},
        {"rypath.area.motion_ordinary", std::to_string(info.source.enhanced_motion_routes[1])},
        {"rypath.area.motion_dual", std::to_string(info.source.enhanced_motion_routes[2])},
        {"rypath.area.motion_fallback", std::to_string(info.source.enhanced_motion_routes[3])},
        {"rypath.area.pair_compaction_requested",
         options.compact_enhanced_pairs ? "true" : "false"},
        {"rypath.area.pair_compaction_enabled",
         info.source.enhanced_pair_compaction ? "true" : "false"},
        {"rypath.frame.compacted_null_evaluations",
         std::to_string(info.source.compacted_null_evaluations)},
        {"rypath.area.suffix_cache_requested", options.enhanced_suffix_cache ? "true" : "false"},
        {"rypath.area.suffix_cache_enabled", info.source.enhanced_suffix_cache ? "true" : "false"},
        {"rypath.area.suffix_hits_0", std::to_string(info.source.enhanced_suffix_hits[0])},
        {"rypath.area.suffix_hits_1", std::to_string(info.source.enhanced_suffix_hits[1])},
        {"rypath.area.suffix_hits_2", std::to_string(info.source.enhanced_suffix_hits[2])},
        {"rypath.area.suffix_misses", std::to_string(info.source.enhanced_suffix_misses)},
        {"rypath.recon.color_negative", std::to_string(info.counters.color_negative)},
        {"rypath.recon.color_high", std::to_string(info.counters.color_high)}};
    reconstructed_capture.linear_rgb(image, metadata);
}
int run(const Options &options) {
    const auto start = Clock::now();
    Report report;
    report.options = options;
    report.acceleration_build.requested = options.as_build;
    report.provenance.push_back(std::string("reconstruction mode ") +
                                reconstruction_name(options.reconstruction));
    report.provenance.push_back("transport resolution " + std::to_string(options.width) + "x" +
                                std::to_string(options.height) + "; reconstruction output " +
                                std::to_string(options.output_width) + "x" +
                                std::to_string(options.output_height));
    for (const auto sample : options.reconstructed_samples)
        report.provenance.push_back(
            "additional reconstructed sample " + std::to_string(sample) +
            " after frame timing: " + reconstructed_sample_path(options, sample).string());
    if (options.reconstruction)
        report.provenance.push_back("reconstructed output is separate unexposed linear RGB "
                                    "presentation data; raw XYZ is retained");
    struct utsname system {};
    if (::uname(&system) == 0)
        report.os = std::string(system.sysname) + " " + system.release + " " + system.machine;
    Output output, capture, preview, reconstructed_capture;
    bool reserved = false;
    int code = 1;
    try {
        std::optional<rypath::pbrt::Result> checked;
        if (!options.demo) {
            checked = rypath::pbrt::check(options.scene,
                                          rypath::resource_limits(options.resource_profile).pbrt);
            report.dependencies.push_back(options.scene);
            for (const auto &dependency : checked->document.dependencies)
                report.dependencies.push_back(dependency.resolved_path);
        }
        validate_paths(options, report.dependencies);
        output.reserve(options.output);
        reserved = true;
        // Retain useful machine-readable state even if interrupted during startup.
        // The final report replaces only our own reserved inode.
        if (!options.capture.empty())
            capture.reserve(options.capture);
        if (!options.preview.empty())
            preview.reserve(options.preview);
        if (!options.reconstructed_capture.empty())
            reconstructed_capture.reserve(options.reconstructed_capture);
        rypath::RenderScene scene;
        if (checked) {
            if (checked->exit_code() != 0) {
                std::cerr << rypath::pbrt::report(*checked);
                throw std::runtime_error("PBRT preflight failed; rendering not attempted");
            }
            const auto benchmark_overrides = overrides(*checked, options);
            report.provenance.insert(report.provenance.end(), benchmark_overrides.begin(),
                                     benchmark_overrides.end());
            auto translated = rypath::pbrt::translate(
                *checked, {options.scene.string()},
                rypath::resource_limits(options.resource_profile).pbrt, options.spectral_transport);
            for (const auto &diagnostic : translated.diagnostics)
                std::cerr << rypath::pbrt::format_diagnostic(diagnostic);
            report.provenance.insert(report.provenance.end(), translated.provenance.begin(),
                                     translated.provenance.end());
            if (translated.exit_code() || !translated.scene)
                throw std::runtime_error("PBRT translation failed; rendering not attempted");
            scene = std::move(*translated.scene);

        } else
            scene = rypath::make_demo_scene();
        scene.integrator =
            scene.volume_transport ? rypath::IntegratorKind::volpath : rypath::IntegratorKind::path;
        scene.max_component_value = std::numeric_limits<double>::infinity();
        if (rypath::frame_area_contribution_family(options.area_path_domain) &&
            scene.max_depth > 65)
            throw std::runtime_error(
                "Contribution path domain requires finite authored depth from 0 to 65");
        std::string spectral_provenance;
        if (const auto error = rypath::select_spectral_transport(scene, options.spectral_transport,
                                                                 &spectral_provenance);
            !error.empty())
            throw std::runtime_error(error);
        if (options.hero_wavelengths && scene.spectral_transport != rypath::SpectralTransport::hero)
            throw std::runtime_error("--hero-wavelengths requires effective hero transport");
        if (rypath::frame_area_contribution_family(options.area_path_domain) &&
            scene.spectral_transport != rypath::SpectralTransport::hero)
            throw std::runtime_error("Contribution path domain requires effective hero transport");
        if (options.hero_wavelengths)
            scene.hero_wavelengths = *options.hero_wavelengths;
        report.hero_wavelengths =
            scene.spectral_transport == rypath::SpectralTransport::hero
                ? rypath::hero_wavelength_sampling_name(scene.hero_wavelengths)
                : "not-applicable";
        report.provenance.push_back(spectral_provenance);
        report.spectral_transport =
            std::string(rypath::spectral_transport_name(scene.spectral_transport));
        if (options.motion_offset) {
            if (!rypath::frame_benchmark::motion_medium_supported(scene))
                throw std::runtime_error("Motion cannot classify distinct medium interfaces");
            (void)rypath::frame_benchmark::translated_camera(scene, *options.motion_offset);
            const auto quarter = options.frames / 4;
            (void)rypath::frame_benchmark::translated_camera(
                scene, float(double(*options.motion_offset) / double(quarter)));
        }
        report.integrator = scene.volume_transport ? "volpath" : "path";
        report.max_depth = scene.max_depth;
        report.provenance.push_back("effective exposure " + std::to_string(scene.exposure));
        report.provenance.push_back(
            "effective spectral transport " +
            std::string(rypath::spectral_transport_name(scene.spectral_transport)));
        report.provenance.push_back("effective light sampler " +
                                    std::to_string(static_cast<int>(scene.light_sampler)));
        report.provenance.push_back("effective pixel filter " +
                                    std::to_string(static_cast<int>(scene.filter.kind)) +
                                    " radius " + std::to_string(scene.filter.x_radius) + " " +
                                    std::to_string(scene.filter.y_radius));
        rypath::RenderSettings identity_settings;
        identity_settings.width = options.width;
        identity_settings.height = options.height;
        identity_settings.seed = options.seed;
        identity_settings.material_seed = options.material_seed;
        identity_settings.samples = 1;
        identity_settings.sampler.kind = rypath::SamplerKind::independent;
        report.source_identity =
            rypath::digest_hex(rypath::render_identity(scene, identity_settings));
        report.physical_source_identity = report.source_identity;
        rypath::FrameConfig config;
        config.width = options.width;
        config.height = options.height;
        config.seed = options.seed;
        config.material_seed = options.material_seed;
        config.footprint_samples = 1;
        config.profile_stages = options.profile_stages;
        config.intersection_profile = options.intersection_profile;
        config.shadow_traversal = options.shadow_traversal;
        config.acceleration_build_policy = options.as_build;
        config.execution = options.execution;
        config.estimator = options.estimator;
        config.coherent_film_jitter = options.coherent_film_jitter;
        config.area_path_domain = options.area_path_domain;
        config.area_discovery = options.area_discovery;
        config.contribution_replay = options.contribution_replay;
        config.area_output = options.area_output;
        config.cache_temporal_evaluations = options.cache_temporal_evaluations;
        config.exact_mutation_reuse = options.exact_mutation_reuse;
        config.primary_hit_reuse = options.primary_hit_reuse;
        config.enhanced_history_cap = options.enhanced_history_cap;
        config.history_cap_policy = options.history_cap_policy;
        config.enhanced_suffix_cache = options.enhanced_suffix_cache;
        config.enhanced_direct_split = options.enhanced_direct_split;
        config.compact_direct_residual = options.compact_direct_residual;
        config.fresh_direct_collector = options.fresh_direct_collector;
        config.route_replay_classes = options.route_replay_classes;
        config.enhanced_shade_roles = options.enhanced_shade_roles;
        config.shade_max_threads = options.shade_max_threads;
        config.compact_enhanced_pairs = options.compact_enhanced_pairs;
        config.spatial_mode = options.spatial_mode;
        config.area_reuse = options.area_reuse;
        config.selective_reuse = options.selective_reuse;
        config.compact_selective = options.compact_selective;
        config.selective_tile_size = options.selective_tile_size;
        config.enhanced_temporal_reprojection = options.enhanced_temporal_reprojection;
        config.area_duplication =
            options.history_cap_policy == rypath::FrameHistoryCapPolicy::duplication
                ? rypath::FrameAreaDuplication::initial_seed
                : options.area_duplication;
        config.target_scale = options.target_scale;
        config.mutation_steps = options.mutation_steps;
        config.mutation_policy = options.mutation_policy;
        config.area_stencil = options.area_stencil;
        config.capacity = options.capacity;
        config.quantum = options.quantum;
        config.group_width = options.group_width;
        config.specialize_diffuse_events = options.specialize_diffuse_events;
        config.coating_proposal = options.coating_proposal;
        config.force_generic_texture_graphs = options.force_generic_texture_graphs;
        config.packet_events = options.packet_events;
        config.packet_layout = options.packet_layout;
        auto built = rypath::build_frame_session(scene, config);
        report.packet_controls_effective =
            built.status == rypath::GeometryStatus::success && built.session &&
            rypath::uses_packet_transport(scene.spectral_transport) &&
            options.execution == rypath::FrameExecution::wavefront;
        report.area_path_domain_effective =
            built.status == rypath::GeometryStatus::success && built.session &&
            options.estimator == rypath::FrameEstimator::area_replay;
        report.acceleration_build = built.acceleration_build;
        report.startup_seconds = seconds(start);
        report.device = built.device.name;
        report.architecture = built.device.architecture;
        report.registry_id = built.device.registry_id;
        if (built.status != rypath::GeometryStatus::success || !built.session) {
            code = built.status == rypath::GeometryStatus::not_built ||
                           built.status == rypath::GeometryStatus::no_device ||
                           built.status == rypath::GeometryStatus::no_ray_tracing
                       ? 2
                       : 1;
            report.diagnostic =
                built.diagnostic.empty() ? "frame session unavailable" : built.diagnostic;
        } else {
            report.actual_area_duplication = config.area_duplication;
            report.shadow_traversal = built.shadow_traversal;
            const auto warmup_start = Clock::now();
            std::unique_ptr<rypath::Frame> last;
            std::unique_ptr<rypath::ReconstructionStream> reconstruction;
            std::unique_ptr<rypath::ReconstructedFrame> last_reconstructed;
            for (std::uint64_t sample = 0; sample < options.warmup + options.frames; ++sample) {
                const bool warmup = sample < options.warmup;
                if (sample == options.warmup)
                    report.warmup_seconds = seconds(warmup_start);
                const auto frame_start = Clock::now();
                std::unique_ptr<rypath::GPUCapture> gpu_capture;
                const bool capture_this_frame =
                    options.capture_frame && *options.capture_frame == sample;
                if (capture_this_frame) {
                    gpu_capture = std::make_unique<rypath::GPUCapture>();
                    const auto error = gpu_capture->start(options.capture_path);
                    if (!error.empty())
                        throw std::runtime_error(error);
                }
                // Retain one previous success for capture; the other session slot remains free.
                Observation observation;
                observation.pose = rypath::frame_benchmark::motion_pose(
                    sample, options.warmup, options.frames, options.motion_offset);
                if (options.motion_offset)
                    observation.camera =
                        rypath::frame_benchmark::translated_camera(scene, observation.pose.offset);
                auto submitted =
                    built.session->submit({sample, observation.pose.epoch, observation.camera});
                observation.sample_index = sample;
                observation.warmup = warmup;
                observation.pipeline.warmup = warmup;
                if (submitted.status != rypath::GeometryStatus::success || !submitted.frame) {
                    observation.cpu_seconds = seconds(frame_start);
                    observation.diagnostic = submitted.diagnostic;
                } else {
                    const auto info = submitted.frame->wait();
                    observation.cpu_seconds = seconds(frame_start);
                    const auto pixels = std::uint64_t(options.width) * options.height;
                    const bool evaluation_counts =
                        options.estimator == rypath::FrameEstimator::area_replay
                            ? (options.area_path_domain == rypath::FrameAreaPathDomain::enhanced
                                   ? rypath::valid_enhanced_area_evaluation_accounting(
                                         pixels, info.history_used, options.mutation_steps,
                                         info.temporal_evaluation_cache_used,
                                         info.completed_evaluations, info.cached_evaluations,
                                         info.analytic_null_evaluations, info.logical_evaluations,
                                         rypath_stochastic_spatial::enabled(options.spatial_mode)
                                             ? rypath_stochastic_spatial::evaluations(
                                                   {info.stochastic_forward_atlas,
                                                    info.stochastic_canonical_atlas})
                                             : 4u,
                                         options.area_reuse == rypath::FrameAreaReuse::fresh,
                                         info.mutation_cached_evaluations)
                                   : info.analytic_null_evaluations == 0 &&
                                         rypath::valid_area_evaluation_accounting(
                                             pixels, info.history_used, options.mutation_steps,
                                             info.temporal_evaluation_cache_used,
                                             info.completed_evaluations, info.cached_evaluations,
                                             info.logical_evaluations)) &&
                                  (!info.temporal_evaluation_cache_used ||
                                   options.cache_temporal_evaluations)
                            : info.completed_evaluations == pixels &&
                                  info.cached_evaluations == 0 &&
                                  info.analytic_null_evaluations == 0 &&
                                  info.logical_evaluations == pixels &&
                                  !info.temporal_evaluation_cache_used;
                    const auto routes =
                        std::accumulate(info.enhanced_motion_routes.begin(),
                                        info.enhanced_motion_routes.end(), std::uint64_t{0});
                    const bool motion_counts =
                        info.enhanced_temporal_reprojection
                            ? (info.enhanced_geometry_generated + info.enhanced_geometry_reused ==
                                   pixels &&
                               (info.enhanced_geometry_generated
                                    ? (info.enhanced_geometry_generated == pixels &&
                                       routes == pixels &&
                                       info.enhanced_temporal_reprojection_used ==
                                           info.history_used &&
                                       info.enhanced_motion_routes[0] ==
                                           (info.history_used ? 0 : pixels))
                                    : (info.enhanced_geometry_reused == pixels && routes == 0 &&
                                       !info.enhanced_temporal_reprojection_used)))
                            : (info.enhanced_geometry_generated == 0 &&
                               info.enhanced_geometry_reused == 0 && routes == 0 &&
                               !info.enhanced_temporal_reprojection_used);
                    const bool paired =
                        options.estimator == rypath::FrameEstimator::area_replay &&
                        options.area_stencil == rypath::FrameAreaStencil::paired_gaussian16;
                    const bool atlas_identity =
                        paired ? (info.paired_atlas.version == 1 &&
                                  info.paired_atlas.entry_count == 199152 &&
                                  info.paired_atlas.asset_bytes == 398304 &&
                                  info.paired_atlas.sigma == 16 &&
                                  info.paired_atlas.iterations == 128 &&
                                  info.paired_atlas.sha256.size() == 64 &&
                                  info.paired_atlas.widths ==
                                      std::array<std::uint32_t, 4>{254, 230, 210, 194} &&
                                  info.area_stencil_offsets == std::array<std::int32_t, 4>{})
                               : info.paired_atlas.version == 0;
                    const auto spatial_selection = rypath_stochastic_spatial::draw(
                        static_cast<std::uint32_t>(info.area_serial),
                        static_cast<std::uint32_t>(info.area_serial >> 32),
                        static_cast<std::uint32_t>(options.seed),
                        static_cast<std::uint32_t>(options.seed >> 32), options.spatial_mode);
                    const bool spatial_selection_valid =
                        info.history_cap_policy == options.history_cap_policy &&
                        info.duplication.mode == config.area_duplication &&
                        info.area_reuse == options.area_reuse &&
                        info.selective_reuse == options.selective_reuse &&
                        info.compact_selective == options.compact_selective &&
                        info.selective_tile_size == options.selective_tile_size &&
                        (options.area_reuse != rypath::FrameAreaReuse::fresh ||
                         (!info.history_used && info.history_generation == 0 &&
                          info.temporal_candidates == 0 && info.spatial_candidates == 0)) &&
                        info.spatial_mode == options.spatial_mode &&
                        info.stochastic_spatial_pairs ==
                            rypath_stochastic_spatial::enabled(options.spatial_mode) &&
                        (rypath_stochastic_spatial::enabled(options.spatial_mode)
                             ? info.stochastic_forward_atlas == spatial_selection.forward &&
                                   info.stochastic_canonical_atlas == spatial_selection.canonical
                             : info.stochastic_forward_atlas == 0 &&
                                   info.stochastic_canonical_atlas == 0);
                    const bool pair_compaction_matches =
                        info.routed_replay_classes == options.route_replay_classes &&
                        info.enhanced_pair_compaction ==
                            rypath::frame_benchmark::expected_pair_compaction(options);
                    observation.complete =
                        spatial_selection_valid && info.status == rypath::FrameStatus::complete &&
                        info.enhanced_suffix_cache ==
                            (options.estimator == rypath::FrameEstimator::area_replay &&
                             options.area_path_domain == rypath::FrameAreaPathDomain::enhanced &&
                             options.contribution_replay ==
                                 rypath::FrameContributionReplay::prefix &&
                             options.enhanced_suffix_cache &&
                             options.area_reuse == rypath::FrameAreaReuse::full) &&
                        atlas_identity && motion_counts &&
                        info.enhanced_temporal_reprojection_requested ==
                            options.enhanced_temporal_reprojection &&
                        info.enhanced_temporal_reprojection ==
                            (options.execution == rypath::FrameExecution::wavefront &&
                             options.estimator == rypath::FrameEstimator::area_replay &&
                             options.area_path_domain == rypath::FrameAreaPathDomain::enhanced &&
                             (options.enhanced_temporal_reprojection ||
                              rypath_selective::needs_geometry(options.selective_reuse,
                                                               options.selective_tile_size))) &&
                        info.enhanced_history_cap ==
                            (options.area_path_domain == rypath::FrameAreaPathDomain::enhanced
                                 ? rypath::frame_temporal_reuse_cap(options.estimator,
                                                                    options.area_reuse,
                                                                    options.enhanced_history_cap)
                                 : 0u) &&
                        pair_compaction_matches &&
                        info.compacted_null_evaluations <= info.analytic_null_evaluations &&
                        (info.enhanced_pair_compaction || info.compacted_null_evaluations == 0) &&
                        info.completed_samples == pixels && evaluation_counts &&
                        info.area_path_domain == options.area_path_domain &&
                        info.enhanced_direct_split == options.enhanced_direct_split &&
                        info.compact_direct_residual == options.compact_direct_residual &&
                        info.fresh_direct_collector == options.fresh_direct_collector &&
                        info.direct_collector_law == (options.fresh_direct_collector ? 1u : 0u) &&
                        info.direct_collector_state_bytes ==
                            (options.fresh_direct_collector ? 48u : 0u) &&
                        info.direct_residual_paths ==
                            (options.enhanced_direct_split
                                 ? (options.selective_reuse == rypath_selective::Mode::full
                                        ? pixels
                                        : info.selective_area_pixels)
                                 : 0u) &&
                        info.canonical_transport_version ==
                            rypath::frame_area_canonical_version(options.area_path_domain) &&
                        info.area_discovery == options.area_discovery &&
                        info.area_discovery_capability_verified ==
                            (options.area_discovery == rypath::FrameAreaDiscovery::delta_unit) &&
                        info.fresh_discovery_version ==
                            rypath::frame_area_discovery_version(options.area_path_domain,
                                                                 options.area_discovery) &&
                        info.contribution_replay == options.contribution_replay &&
                        info.contribution_depth ==
                            (rypath::frame_area_contribution_family(options.area_path_domain)
                                 ? scene.max_depth
                                 : 0u);
                    observation.completed_samples = info.completed_samples;
                    observation.gpu_stages = info.gpu_stages;
                    observation.path_work = info.path_work;
                    observation.camera_upload_bytes = info.camera_upload_bytes;
                    observation.command_count = info.command_count;
                    observation.mutation_policy = info.mutation_policy;
                    observation.area_stencil = info.area_stencil;
                    observation.paired_atlas = info.paired_atlas;
                    if (info.paired_atlas.version)
                        report.paired_atlas_identity = info.paired_atlas;
                    observation.area_stencil_offsets = info.area_stencil_offsets;
                    observation.diffuse_events = info.diffuse_events;
                    if (info.coating_proposal_requested != options.coating_proposal ||
                        info.coating_proposal != options.coating_proposal ||
                        (info.coating_proposal == rypath::FrameCoatingProposal::shared_diffuse
                             ? !info.coating_proposal_capability_verified ||
                                   info.coating_proposal_contract !=
                                       rypath::shared_coating_contract::version
                             : info.coating_proposal_capability_verified ||
                                   info.coating_proposal_contract))
                        throw std::runtime_error(
                            "Actual frame coating proposal/capability differs from request");
                    if (report.effective_coating_proposal &&
                        *report.effective_coating_proposal != info.coating_proposal)
                        throw std::runtime_error(
                            "Coating proposal changed during immutable frame session");
                    if (!report.effective_coating_proposal)
                        report.provenance.push_back(
                            std::string("effective coating proposal ") +
                            rypath::frame_coating_proposal_name(info.coating_proposal) +
                            "; source " +
                            rypath::frame_coating_proposal_source_name(info.coating_proposal));
                    report.effective_coating_proposal = info.coating_proposal;
                    report.coating_proposal_contract = info.coating_proposal_contract;
                    report.coating_proposal_capability_verified =
                        info.coating_proposal_capability_verified;
                    observation.coating_proposal = info.coating_proposal;
                    observation.coating_proposal_contract = info.coating_proposal_contract;
                    observation.coating_proposal_capability_verified =
                        info.coating_proposal_capability_verified;
                    const auto expected_film =
                        options.coherent_film_jitter
                            ? rypath::coherent_film_offset(
                                  rypath::coherent_film_words(options.seed, info.sample_index))
                            : std::array<float, 2>{};
                    if (info.coherent_film_jitter != options.coherent_film_jitter ||
                        info.film_jitter != expected_film)
                        throw std::runtime_error(
                            "Actual frame film sampling/offset differs from request");
                    report.source_identity = rypath::frame_benchmark::sampling_source_identity(
                        report.physical_source_identity,
                        info.coating_proposal == rypath::FrameCoatingProposal::shared_diffuse,
                        info.coherent_film_jitter, rypath_selective::name(info.selective_reuse),
                        info.enhanced_direct_split, info.compact_direct_residual,
                        info.selective_tile_size, info.fresh_direct_collector,
                        info.area_discovery == rypath::FrameAreaDiscovery::delta_unit);
                    observation.leaf_texture_graphs = info.leaf_texture_graphs;
                    if (report.effective_texture_graphs &&
                        *report.effective_texture_graphs != info.leaf_texture_graphs)
                        throw std::runtime_error(
                            "Graph leaf specialization changed during benchmark");
                    report.effective_texture_graphs = info.leaf_texture_graphs;
                    if (report.effective_diffuse_events &&
                        *report.effective_diffuse_events != info.diffuse_events)
                        throw std::runtime_error(
                            "Diffuse event dispatch changed during immutable session");
                    report.effective_diffuse_events = info.diffuse_events;
                    observation.area_serial = info.area_serial;
                    observation.contribution_replay = info.contribution_replay;
                    observation.canonical_transport_version = info.canonical_transport_version;
                    observation.fresh_discovery_version = info.fresh_discovery_version;
                    observation.area_discovery = info.area_discovery;
                    observation.area_discovery_capability_verified =
                        info.area_discovery_capability_verified;
                    observation.history_used = info.history_used;
                    observation.enhanced_suffix_cache = info.enhanced_suffix_cache;
                    observation.enhanced_direct_split = info.enhanced_direct_split;
                    observation.compact_direct_residual = info.compact_direct_residual;
                    observation.fresh_direct_collector = info.fresh_direct_collector;
                    observation.routed_replay_classes = info.routed_replay_classes;
                    observation.direct_residual_paths = info.direct_residual_paths;
                    observation.enhanced_history_cap = info.enhanced_history_cap;
                    observation.history_cap_policy = info.history_cap_policy;
                    observation.enhanced_pair_compaction = info.enhanced_pair_compaction;
                    observation.stochastic_spatial_pairs = info.stochastic_spatial_pairs;
                    observation.spatial_mode = info.spatial_mode;
                    observation.area_reuse = info.area_reuse;
                    observation.selective_reuse = info.selective_reuse;
                    observation.compact_selective = info.compact_selective;
                    observation.selective_tile_size = info.selective_tile_size;
                    observation.selective_pt_paths = info.selective_pt_paths;
                    observation.selective_area_paths = info.selective_area_paths;
                    observation.selective_area_pixels = info.selective_area_pixels;
                    observation.selective_pair_pixels = info.selective_pair_pixels;
                    observation.stochastic_forward_atlas = info.stochastic_forward_atlas;
                    observation.stochastic_canonical_atlas = info.stochastic_canonical_atlas;
                    observation.duplication = info.duplication;
                    observation.enhanced_temporal_reprojection_requested =
                        info.enhanced_temporal_reprojection_requested;
                    observation.enhanced_temporal_reprojection =
                        info.enhanced_temporal_reprojection;
                    observation.enhanced_temporal_reprojection_used =
                        info.enhanced_temporal_reprojection_used;
                    observation.enhanced_geometry_generated = info.enhanced_geometry_generated;
                    observation.enhanced_geometry_reused = info.enhanced_geometry_reused;
                    observation.enhanced_motion_routes = info.enhanced_motion_routes;
                    observation.compacted_null_evaluations = info.compacted_null_evaluations;
                    observation.enhanced_suffix_hits = info.enhanced_suffix_hits;
                    observation.enhanced_suffix_misses = info.enhanced_suffix_misses;
                    observation.history_generation = info.history_generation;
                    observation.temporal_candidates = info.temporal_candidates;
                    observation.spatial_candidates = info.spatial_candidates;
                    observation.film_jitter = info.film_jitter;
                    observation.coherent_film_jitter = info.coherent_film_jitter;
                    observation.completed_evaluations = info.completed_evaluations;
                    observation.cached_evaluations = info.cached_evaluations;
                    observation.mutation_cached_evaluations = info.mutation_cached_evaluations;
                    observation.primary_hit_counts = info.primary_hit_counts;
                    observation.primary_hit_cache_bytes = info.primary_hit_cache_bytes;
                    observation.analytic_null_evaluations = info.analytic_null_evaluations;
                    observation.logical_evaluations = info.logical_evaluations;
                    observation.temporal_evaluation_cache_used =
                        info.temporal_evaluation_cache_used;
                    observation.mutation_attempts = info.mutation_attempts;
                    observation.mutation_accepts = info.mutation_accepts;
                    observation.fresh_candidates = info.fresh_candidates;
                    observation.diagnostic = info.diagnostic;
                    if (observation.diagnostic.empty() && !pair_compaction_matches)
                        observation.diagnostic =
                            "Frame pair compaction differs from effective benchmark request";
                    if (info.gpu_time_valid && std::isfinite(info.gpu_seconds) &&
                        info.gpu_seconds >= 0)
                        observation.gpu_seconds = info.gpu_seconds;
                    if (observation.complete && options.reconstruction) {
                        const auto reconstruction_start = Clock::now();
                        observation.reconstruction_started = true;
                        bool created = false;
                        try {
                            if (!reconstruction) {
                                created = true;
                                const auto creation_start = Clock::now();
                                auto stream = rypath::build_reconstruction_stream(
                                    *submitted.frame,
                                    {.profile_stages = options.profile_stages,
                                     .mode = *options.reconstruction,
                                     .output_width = options.output_width,
                                     .output_height = options.output_height,
                                     .history_limit = options.history_limit,
                                     .metalfx_guide_policy = options.metalfx_guide_policy,
                                     .spatial_variance_policy = options.variance_policy,
                                     .strict_spatial_segments = options.strict_spatial_segments,
                                     .variance_prefilter = options.variance_prefilter,
                                     .cache_surface_guides = options.guide_cache});
                                report.reconstruction_startup_seconds = seconds(creation_start);
                                if (stream.status != rypath::GeometryStatus::success ||
                                    !stream.stream)
                                    observation.diagnostic =
                                        stream.diagnostic.empty()
                                            ? "reconstruction stream unavailable"
                                            : stream.diagnostic;
                                else
                                    reconstruction = std::move(stream.stream);
                            }
                            if (reconstruction) {
                                auto reconstructed = reconstruction->submit(
                                    *submitted.frame, rypath::ReconstructionSubmitOptions{
                                                          .exposure = options.metalfx_exposure});
                                if (reconstructed.status != rypath::GeometryStatus::success ||
                                    !reconstructed.frame)
                                    observation.diagnostic =
                                        reconstructed.diagnostic.empty()
                                            ? "reconstruction submission failed"
                                            : reconstructed.diagnostic;
                                else {
                                    observation.reconstruction = reconstructed.frame->wait();
                                    if (observation.reconstruction->status !=
                                        rypath::ReconstructionStatus::complete)
                                        observation.diagnostic =
                                            observation.reconstruction->diagnostic.empty()
                                                ? "reconstruction failed"
                                                : observation.reconstruction->diagnostic;
                                    else
                                        last_reconstructed = std::move(reconstructed.frame);
                                }
                            }
                        } catch (const std::exception &error) {
                            observation.diagnostic = error.what();
                        }
                        observation.reconstruction_wall_seconds = seconds(reconstruction_start);
                        if (created && report.reconstruction_startup_seconds == 0)
                            report.reconstruction_startup_seconds =
                                observation.reconstruction_wall_seconds;
                        observation.pipeline.complete = observation.reconstruction &&
                                                        observation.reconstruction->status ==
                                                            rypath::ReconstructionStatus::complete;
                        if (observation.pipeline.complete && !created && observation.gpu_seconds &&
                            observation.reconstruction->gpu_time_valid &&
                            std::isfinite(observation.reconstruction->gpu_seconds) &&
                            observation.reconstruction->gpu_seconds >= 0) {
                            const auto sum =
                                *observation.gpu_seconds + observation.reconstruction->gpu_seconds;
                            if (std::isfinite(sum))
                                observation.pipeline.gpu_seconds = sum;
                        }
                    }
                    if (observation.complete)
                        last = std::move(submitted.frame);
                }
                if (!options.reconstruction) {
                    observation.pipeline.complete = observation.complete;
                    observation.pipeline.gpu_seconds = observation.gpu_seconds;
                    observation.pipeline.cpu_seconds = observation.cpu_seconds;
                } else
                    observation.pipeline.cpu_seconds = seconds(frame_start);
                if (gpu_capture)
                    gpu_capture->stop();
                report.observations.push_back(observation);
                if (!observation.pipeline.complete) {
                    report.diagnostic = observation.diagnostic.empty()
                                            ? "frame incomplete or sample count mismatch"
                                            : observation.diagnostic;
                    break;
                }
                if (options.reconstructed_samples.contains(sample)) {
                    Output snapshot;
                    snapshot.reserve(reconstructed_sample_path(options, sample));
                    write_reconstructed(*last_reconstructed, snapshot, report);
                }
                if (warmup)
                    ++report.warmup_completed;
                else
                    ++report.frames_completed;
            }
            if (report.warmup_completed < options.warmup)
                report.warmup_seconds = seconds(warmup_start);
            code = report.frames_completed == options.frames &&
                           report.warmup_completed == options.warmup
                       ? 0
                       : 1;
            if (last && (!options.capture.empty() || !options.preview.empty())) {
                const auto image = last->capture();
                if (image.status != rypath::GeometryStatus::success ||
                    image.raw_xyz.size() != std::uint64_t(options.width) * options.height)
                    throw std::runtime_error("frame capture failed: " + image.diagnostic);
                auto film = rypath::make_film(options.width, options.height, scene.model, 1);
                for (std::size_t i = 0; i < image.raw_xyz.size(); ++i) {
                    for (std::size_t c = 0; c < 3; ++c) {
                        if (!std::isfinite(image.raw_xyz[i][c]))
                            throw std::runtime_error("nonfinite captured XYZ");
                        film.pixels[i].sum[c] = image.raw_xyz[i][c];
                    }
                    film.pixels[i].count = 1;
                }
                const auto frame_info = last->poll();
                const auto captured_pose = rypath::frame_benchmark::motion_pose(
                    frame_info.sample_index, options.warmup, options.frames, options.motion_offset);
                const std::vector<std::pair<std::string, std::string>> metadata{
                    {"rypath.frame.sample_index", std::to_string(frame_info.sample_index)},
                    {"rypath.frame.film_sampling",
                     frame_info.coherent_film_jitter ? "coherent" : "independent"},
                    {"rypath.frame.film_jitter_x", precise_float(frame_info.film_jitter[0])},
                    {"rypath.frame.film_jitter_y", precise_float(frame_info.film_jitter[1])},
                    {"rypath.frame.epoch", std::to_string(frame_info.epoch)},
                    {"rypath.frame.motion_phase", std::string(captured_pose.phase)},
                    {"rypath.frame.motion_offset", precise_float(captured_pose.offset)},
                    {"rypath.frame.seed", std::to_string(options.seed)},
                    {"rypath.frame.material_seed", std::to_string(options.material_seed)},
                    {"rypath.frame.footprint_samples", "1"},
                    {"rypath.frame.execution", execution_name(options.execution)},
                    {"rypath.frame.estimator", estimator_name(options.estimator)},
                    {"rypath.area.path_domain",
                     options.estimator == rypath::FrameEstimator::area_replay
                         ? rypath::frame_area_path_domain_name(options.area_path_domain)
                         : "not-applicable"},
                    {"rypath.area.canonical_transport_version",
                     std::to_string(
                         rypath::frame_area_canonical_version(options.area_path_domain))},
                    {"rypath.area.discovery",
                     rypath::frame_area_discovery_name(options.area_discovery)},
                    {"rypath.area.fresh_discovery_version",
                     std::to_string(rypath::frame_area_discovery_version(options.area_path_domain,
                                                                         options.area_discovery))},
                    {"rypath.area.contribution_replay",
                     rypath::frame_area_contribution_family(options.area_path_domain)
                         ? rypath::frame_contribution_replay_name(frame_info.contribution_replay)
                         : "not-applicable"},
                    {"rypath.area.contribution_depth",
                     rypath::frame_area_contribution_family(options.area_path_domain)
                         ? std::to_string(report.max_depth)
                         : "not-applicable"},
                    {"rypath.area.contribution_slot_count",
                     rypath::frame_area_contribution_family(options.area_path_domain)
                         ? std::to_string(2u * report.max_depth + 1u)
                         : "0"},
                    {"rypath.area.contract",
                     std::to_string(options.estimator == rypath::FrameEstimator::area_replay
                                        ? rypath::area_wire::contract
                                        : 0)},
                    {"rypath.area.target_scale", precise_float(options.target_scale)},
                    {"rypath.area.mutation_steps",
                     std::to_string(options.estimator == rypath::FrameEstimator::area_replay
                                        ? options.mutation_steps
                                        : 0)},
                    {"rypath.area.mutation_attempts", std::to_string(frame_info.mutation_attempts)},
                    {"rypath.area.mutation_accepts", std::to_string(frame_info.mutation_accepts)},
                    {"rypath.area.output", options.estimator == rypath::FrameEstimator::area_replay
                                               ? area_output_name(options.area_output)
                                               : "not-applicable"},
                    {"rypath.area.target",
                     options.estimator == rypath::FrameEstimator::area_replay
                         ? (options.area_path_domain == rypath::FrameAreaPathDomain::enhanced
                                ? "quarter-l1-hybrid-scaled-zero-v4"
                                : "quarter-l1-v1")
                         : "none"},
                    {"rypath.area.source_mis",
                     options.estimator == rypath::FrameEstimator::area_replay
                         ? (options.area_path_domain == rypath::FrameAreaPathDomain::enhanced
                                ? (options.area_reuse == rypath::FrameAreaReuse::fresh
                                       ? "fresh-local-selection-v1"
                                       : "enhanced-hybrid-confidence-scaled-mis-v4")
                                : "source-target-mis-v1")
                         : "none"},
                    {"rypath.area.history_cap_req",
                     rypath::frame_history_cap_policy_name(options.history_cap_policy)},
                    {"rypath.area.history_cap_policy",
                     rypath::frame_history_cap_policy_name(frame_info.history_cap_policy)},
                    {"rypath.area.history_cap_max",
                     std::to_string(frame_info.enhanced_history_cap)},
                    {"rypath.area.temporal_reuse",
                     temporal_cap_value(options.history_cap_policy, options.estimator,
                                        options.area_reuse, options.enhanced_history_cap, false)},
                    {"rypath.area.spatial_mode_requested",
                     rypath::frame_spatial_mode_name(options.spatial_mode)},
                    {"rypath.area.stochastic_forward_atlas",
                     std::to_string(frame_info.stochastic_forward_atlas)},
                    {"rypath.area.stochastic_canonical_atlas",
                     std::to_string(frame_info.stochastic_canonical_atlas)},
                    {"rypath.area.serial", std::to_string(frame_info.area_serial)},
                    {"rypath.hero.requested",
                     options.hero_wavelengths ? std::string(rypath::hero_wavelength_sampling_name(
                                                    *options.hero_wavelengths))
                                              : "default"},
                    {"rypath.hero.effective", report.hero_wavelengths},
                    {"rypath.area.requested_mutation",
                     rypath::frame_mutation_policy_name(options.mutation_policy)},
                    {"rypath.area.reuse", rypath::frame_area_reuse_name(options.area_reuse)},
                    {"rypath.area.spatial_mode",
                     rypath::frame_spatial_mode_name(options.spatial_mode)},
                    {"rypath.area.requested_stencil",
                     rypath::frame_area_stencil_name(options.area_stencil)},
                    {"rypath.area.mutation_policy",
                     options.estimator == rypath::FrameEstimator::area_replay
                         ? rypath::frame_mutation_policy_name(frame_info.mutation_policy)
                         : "not-applicable"},
                    {"rypath.area.stencil",
                     options.estimator == rypath::FrameEstimator::area_replay
                         ? rypath::frame_area_stencil_name(frame_info.area_stencil)
                         : "not-applicable"},
                    {"rypath.area.paired_atlas_version",
                     std::to_string(frame_info.paired_atlas.version)},
                    {"rypath.area.paired_atlas_widths",
                     paired_atlas_widths(frame_info.paired_atlas)},
                    {"rypath.area.paired_atlas_sigma",
                     std::to_string(frame_info.paired_atlas.sigma)},
                    {"rypath.area.paired_atlas_iterations",
                     std::to_string(frame_info.paired_atlas.iterations)},
                    {"rypath.area.paired_atlas_seed",
                     std::to_string(frame_info.paired_atlas.seed[0]) + "," +
                         std::to_string(frame_info.paired_atlas.seed[1])},
                    {"rypath.area.paired_atlas_sha256", frame_info.paired_atlas.sha256},
                    {"rypath.area.paired_atlas_entry_count",
                     std::to_string(frame_info.paired_atlas.entry_count)},
                    {"rypath.area.paired_atlas_asset_bytes",
                     std::to_string(frame_info.paired_atlas.asset_bytes)},
                    {"rypath.area.paired_atlas_poses", paired_atlas_poses(frame_info.paired_atlas)},
                    {"rypath.area.stencil_offsets",
                     std::to_string(frame_info.area_stencil_offsets[0]) + "," +
                         std::to_string(frame_info.area_stencil_offsets[1]) + "," +
                         std::to_string(frame_info.area_stencil_offsets[2]) + "," +
                         std::to_string(frame_info.area_stencil_offsets[3])},
                    {"rypath.area.history_used", frame_info.history_used ? "true" : "false"},
                    {"rypath.area.temporal_cache_requested",
                     options.cache_temporal_evaluations ? "true" : "false"},
                    {"rypath.area.primary_hit_reuse", options.primary_hit_reuse ? "true" : "false"},
                    {"rypath.area.exact_mutation_reuse",
                     options.exact_mutation_reuse ? "true" : "false"},
                    {"rypath.frame.primary_hit_reused_queries",
                     std::to_string(frame_info.primary_hit_counts[1])},
                    {"rypath.frame.primary_hit_eligible",
                     std::to_string(frame_info.primary_hit_counts[0])},
                    {"rypath.frame.primary_hit_captures",
                     std::to_string(frame_info.primary_hit_counts[2])},
                    {"rypath.frame.primary_hit_cache_bytes",
                     std::to_string(frame_info.primary_hit_cache_bytes)},
                    {"rypath.area.temporal_cache_enabled",
                     options.cache_temporal_evaluations ? "true" : "false"},
                    {"rypath.area.temporal_cache_used",
                     frame_info.temporal_evaluation_cache_used ? "true" : "false"},
                    {"rypath.area.temporal_reprojection_requested",
                     options.enhanced_temporal_reprojection ? "dual" : "off"},
                    {"rypath.area.temporal_reprojection_enabled",
                     frame_info.enhanced_temporal_reprojection ? "dual" : "off"},
                    {"rypath.area.temporal_reprojection_used",
                     frame_info.enhanced_temporal_reprojection_used ? "true" : "false"},
                    {"rypath.area.geometry_generated",
                     std::to_string(frame_info.enhanced_geometry_generated)},
                    {"rypath.area.geometry_reused",
                     std::to_string(frame_info.enhanced_geometry_reused)},
                    {"rypath.area.motion_cold",
                     std::to_string(frame_info.enhanced_motion_routes[0])},
                    {"rypath.area.motion_ordinary",
                     std::to_string(frame_info.enhanced_motion_routes[1])},
                    {"rypath.area.motion_dual",
                     std::to_string(frame_info.enhanced_motion_routes[2])},
                    {"rypath.area.motion_fallback",
                     std::to_string(frame_info.enhanced_motion_routes[3])},
                    {"rypath.area.pair_compaction_requested",
                     options.compact_enhanced_pairs ? "true" : "false"},
                    {"rypath.area.pair_compaction_enabled",
                     frame_info.enhanced_pair_compaction ? "true" : "false"},
                    {"rypath.frame.compacted_null_evaluations",
                     std::to_string(frame_info.compacted_null_evaluations)},
                    {"rypath.area.suffix_cache_requested",
                     options.enhanced_suffix_cache ? "true" : "false"},
                    {"rypath.area.suffix_cache_enabled",
                     frame_info.enhanced_suffix_cache ? "true" : "false"},
                    {"rypath.area.suffix_hits_0",
                     std::to_string(frame_info.enhanced_suffix_hits[0])},
                    {"rypath.area.suffix_hits_1",
                     std::to_string(frame_info.enhanced_suffix_hits[1])},
                    {"rypath.area.suffix_hits_2",
                     std::to_string(frame_info.enhanced_suffix_hits[2])},
                    {"rypath.area.suffix_misses",
                     std::to_string(frame_info.enhanced_suffix_misses)},
                    {"rypath.area.generation", std::to_string(frame_info.history_generation)},
                    {"rypath.area.temporal_count", std::to_string(frame_info.temporal_candidates)},
                    {"rypath.area.spatial_count", std::to_string(frame_info.spatial_candidates)},
                    {"rypath.frame.evaluations", std::to_string(frame_info.completed_evaluations)},
                    {"rypath.frame.analytic_null_evaluations",
                     std::to_string(frame_info.analytic_null_evaluations)},
                    {"rypath.frame.canonical_transport_version",
                     std::to_string(frame_info.canonical_transport_version)},
                    {"rypath.frame.area_discovery",
                     rypath::frame_area_discovery_name(frame_info.area_discovery)},
                    {"rypath.frame.area_discovery_capability_verified",
                     frame_info.area_discovery_capability_verified ? "true" : "false"},
                    {"rypath.frame.fresh_discovery_version",
                     std::to_string(frame_info.fresh_discovery_version)},
                    {"rypath.frame.cached_evaluations",
                     std::to_string(frame_info.cached_evaluations)},
                    {"rypath.frame.mutation_cached_evaluations",
                     std::to_string(frame_info.mutation_cached_evaluations)},
                    {"rypath.frame.logical_evaluations",
                     std::to_string(frame_info.logical_evaluations)},
                    {"rypath.frame.fresh_candidates", std::to_string(frame_info.fresh_candidates)},
                    {"rypath.frame.capacity", std::to_string(options.capacity)},
                    {"rypath.frame.effective_capacity",
                     options.execution == rypath::FrameExecution::wavefront
                         ? std::to_string(std::min<std::uint64_t>(
                               options.capacity, std::uint64_t(options.width) * options.height))
                         : "not-applicable"},
                    {"rypath.frame.quantum", std::to_string(options.quantum)},
                    {"rypath.frame.group_width", std::to_string(options.group_width)},
                    {"rypath.frame.packet_events", std::to_string(options.packet_events)},
                    {"rypath.frame.packet_layout", packet_layout_name(options.packet_layout)},
                    {"rypath.frame.command_count", std::to_string(frame_info.command_count)},
                    {"rypath.frame.integrator", report.integrator},
                    {"rypath.frame.intersections", profile_name(options.intersection_profile)},
                    {"rypath.frame.as_build",
                     std::string(rypath::acceleration_build_policy_name(options.as_build))},
                    {"rypath.frame.spectral_mode",
                     std::string(rypath::spectral_transport_name(scene.spectral_transport))},
                    {"rypath.frame.resource_profile",
                     std::string(rypath::resource_profile_name(options.resource_profile))},
                    {"rypath.frame.physical_source_identity", report.physical_source_identity},
                    {"rypath.frame.source_identity", report.source_identity},
                    {"rypath.frame.source", options.demo ? "demo" : options.scene.string()},
                    {"rypath.frame.build", RYPATH_BUILD_DESCRIPTION},
                    {"rypath.frame.coating_proposal_requested",
                     rypath::frame_coating_proposal_name(frame_info.coating_proposal_requested)},
                    {"rypath.frame.coating_proposal",
                     rypath::frame_coating_proposal_name(frame_info.coating_proposal)},
                    {"rypath.frame.coating_proposal_contract",
                     std::to_string(frame_info.coating_proposal_contract)},
                    {"rypath.frame.coating_proposal_capability_verified",
                     frame_info.coating_proposal_capability_verified ? "true" : "false"},
                    {"rypath.frame.coating_proposal_source",
                     rypath::frame_coating_proposal_source_name(frame_info.coating_proposal)},
                    {"rypath.frame.selective_reuse",
                     rypath_selective::name(frame_info.selective_reuse)},
                    {"rypath.frame.selective_layout",
                     rypath_selective::layout_name(frame_info.selective_tile_size)},
                    {"rypath.frame.selective_execution",
                     frame_info.compact_selective ? "compact" : "mixed"},
                    {"rypath.frame.selective_area_pixels",
                     std::to_string(frame_info.selective_area_pixels)},
                    {"rypath.frame.selective_pair_pixels",
                     std::to_string(frame_info.selective_pair_pixels)},
                    {"rypath.frame.output", "raw-unexposed-unclamped"}};
                if (!options.capture.empty())
                    capture.image(film, true, metadata);
                if (!options.preview.empty()) {
                    film.exposure = scene.exposure;
                    preview.image(film, false);
                }
            }
            if (last_reconstructed && !options.reconstructed_capture.empty())
                write_reconstructed(*last_reconstructed, reconstructed_capture, report);
        }
    } catch (const std::exception &error) {
        code = 1;
        report.diagnostic = error.what();
        if (report.startup_seconds == 0)
            report.startup_seconds = seconds(start);
    }
    if (!report.diagnostic.empty())
        std::cerr << "frame benchmark: " << report.diagnostic << '\n';
    if (reserved) {
        try {
            output.publish(report.json(code));
        } catch (const std::exception &error) {
            std::cerr << error.what() << '\n';
            return 1;
        }
    }
    return code;
}
} // namespace
int main(int argc, char **argv) try {
    if (argc == 2 && std::string_view(argv[1]) == "--help") {
        std::cout << usage;
        return 0;
    }
    Options options;
    if (const auto error = parse(argc, argv, options); !error.empty()) {
        std::cerr << error << '\n' << usage;
        return 1;
    }
    return run(options);
} catch (const std::exception &error) {
    std::cerr << "frame benchmark: " << error.what() << '\n';
    return 1;
}
