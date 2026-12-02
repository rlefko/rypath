// SPDX-License-Identifier: GPL-3.0-only
#include "viewer_options.hpp"
#include "wavefront_wire.h"
#include <charconv>
#include <cmath>
#include <locale>
#include <set>
#include <sstream>

namespace rypath::viewer {
namespace {
template <class T> bool integer(std::string_view value, T &output) {
    const auto parsed = std::from_chars(value.data(), value.data() + value.size(), output);
    return parsed.ec == std::errc{} && parsed.ptr == value.data() + value.size();
}
bool real(std::string_view text, double &output) {
    std::istringstream stream{std::string(text)};
    stream.imbue(std::locale::classic());
    stream >> output;
    return stream && stream.eof() && std::isfinite(output);
}
} // namespace
const char *usage() {
    return "Usage: rypath-viewer (--scene SCENE.pbrt | --demo) [options]\n"
           "  --width 1920 --height 1080  fixed internal resolution\n"
           "  --capacity N  active path pool, 1 through 131072 (default: 65536)\n"
           "  --output-width W --output-height H  MetalFX output size (default: internal)\n"
           "  --frame-scheduling timer|completion  wake on GPU stage completion (default: timer)\n"
           "  --route-replay-classes on|off  group Enhanced imports by source chart\n"
           "  --enhanced-shade-roles on|off  compiled fresh/imported shade roles (default: off)\n"
           "  --exact-mutation-reuse on|off  exact mutation evaluation reuse (default: off)\n"
           "  --primary-hit-reuse on|off  opaque vacuum primary hit reuse (default: off)\n"
           "  --measurement-json PATH --warmup N  finite-run presentation report, fresh path\n"
           "  --workload static|motion|translation|rotation  deterministic per-frame camera\n"
           "  --motion-period N  repeat a translation or yaw excursion every N measured frames\n"
           "  --motion-distance .1 --rotation-radians .1  total translation/yaw excursion\n"
           "  --mode temporal|metalfx|raw  (default: temporal, native resolution)\n"
           "  --reconstruction temporal|metalfx|raw-rgb  alternate option spelling\n"
           "  --estimator independent|area-replay  (default: independent)\n"
           "  --spectral-transport auto|scalar|packet|hero --hero-wavelengths uniform|visible\n"
           "  --coating-proposal hero-only|shared-diffuse  hero coating sampling (default: "
           "hero-only)\n"
           "  --area-mutation-policy auto|legacy|spectral-refresh --area-stencil "
           "auto|adjacent|reciprocal16|paired-gaussian16\n"
           "  --area-path-domain summed|contribution|enhanced --area-contribution-replay "
           "full|prefix\n"
           "  --area-discovery canonical|delta-unit  fresh Enhanced path survival (default: "
           "canonical)\n"
           "  --area-temporal-reprojection off|dual  Enhanced motion donor selection (default: "
           "off)\n"
           "  --area-spatial-mode all|stochastic-pairs|stochastic-shared (default: all)\n"
           "  --selective-execution mixed|compact  specialize fresh work queues\n"
           "  --selective-layout interleaved|blocks64|surface-pairs  fixed screen mask layout\n"
           "  --selective-reuse full|eighth|quarter|half|guide  select the Enhanced pixel domain\n"
           "  --area-direct-split off|on  reuse first-surface direct light with a fresh residual\n"
           "  --area-direct-continuation canonical|compact|collector  fresh residual execution\n"
           "  --area-history-cap N  Enhanced temporal confidence ceiling, 1 through 20\n"
           "  --area-history-cap-policy fixed|duplication (default: fixed; duplication is biased)\n"
           "  --resource-profile standard|large (default: standard)\n"
           "  --variance-policy paired|center|conservative (temporal only; default: paired)\n"
           "  --film-jitter independent|coherent  common film offsets for box-filtered independent "
           "hero\n"
           "  --mutations 0|1|2|4  (default: 1 for Area; independent uses zero)\n"
           "  --frames N  exit after N completed pipeline frames; omitted means unlimited\n"
           "  --seed 1 --exposure 0 --near-plane .001 --capture-dir DIR (default: "
           "Pictures/rypath)\n"
           "  WASD/QE move; Shift moves faster; drag mouse/arrows rotate; Home resets\n"
           "  R toggles raw/selected denoiser; +/- changes display EV; Cmd+S saves fresh EXRs\n"
           "  Esc closes; fullscreen is available from the View menu\n"
           "One fresh path/pixel/frame; area replay adds corrected evaluations.\n";
}
ReconstructionMode preferred_denoiser(ReconstructionMode selected) {
    return selected == ReconstructionMode::raw_rgb ? ReconstructionMode::temporal : selected;
}
ReconstructionMode toggle_comparison(ReconstructionMode current, ReconstructionMode preferred) {
    return current == ReconstructionMode::raw_rgb ? preferred_denoiser(preferred)
                                                  : ReconstructionMode::raw_rgb;
}
FrameConfig frame_configuration(const Options &o) {
    FrameConfig c;
    c.width = o.width;
    c.height = o.height;
    c.capacity = o.capacity;
    c.seed = o.seed;
    c.footprint_samples = 1;
    c.intersection_profile = IntersectionProfile::native;
    c.execution = FrameExecution::wavefront;
    c.estimator = o.estimator;
    c.coating_proposal = o.coating_proposal;
    c.coherent_film_jitter = o.coherent_film_jitter;
    c.route_replay_classes = o.route_replay_classes;
    c.enhanced_shade_roles = o.enhanced_shade_roles;
    c.exact_mutation_reuse = o.exact_mutation_reuse;
    c.primary_hit_reuse = o.primary_hit_reuse;
    c.mutation_policy = o.mutation_policy;
    c.area_stencil = o.area_stencil;
    c.mutation_steps = o.estimator == FrameEstimator::area_replay ? o.mutation_steps : 0;
    c.area_path_domain = o.area_path_domain;
    c.area_discovery = o.area_discovery;
    c.contribution_replay = o.contribution_replay;
    c.enhanced_temporal_reprojection = o.enhanced_temporal_reprojection;
    c.spatial_mode = o.spatial_mode;
    c.enhanced_direct_split = o.enhanced_direct_split;
    c.compact_direct_residual = o.compact_direct_residual;
    c.fresh_direct_collector = o.fresh_direct_collector;
    c.selective_reuse = o.selective_reuse;
    c.compact_selective = o.compact_selective;
    c.selective_tile_size = o.selective_tile_size;
    if (o.enhanced_direct_split)
        c.enhanced_suffix_cache = false;
    c.enhanced_history_cap = o.enhanced_history_cap;
    c.history_cap_policy = o.history_cap_policy;
    return c;
}
ReconstructionConfig reconstruction_configuration(const Options &o, ReconstructionMode mode) {
    ReconstructionConfig c;
    c.mode = mode;
    c.output_width = o.output_width;
    c.output_height = o.output_height;
    c.near_plane = o.near_plane;
    c.spatial_variance_policy = o.variance_policy;
    return c;
}
std::string parse_options(int argc, char **argv, Options &o) {
    bool mode_seen = false;
    std::set<std::string_view> seen;
    for (int i = 1; i < argc; ++i) {
        const std::string_view key = argv[i];
        if (!seen.insert(key).second)
            return "duplicate option: " + std::string(key);
        if (key == "--help") {
            o.help = true;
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
        else if (key == "--capture-dir") {
            if (value.empty())
                return "capture directory must not be empty";
            o.capture_directory = value;
        } else if (key == "--frame-scheduling") {
            if (value != "timer" && value != "completion")
                return "frame scheduling must be timer or completion";
            o.completion_wakeup = value == "completion";
        } else if (key == "--measurement-json") {
            if (value.empty())
                return "measurement path must not be empty";
            o.measurement_json = value;
        } else if (key == "--motion-period") {
            if (!integer(value, o.motion_period) || o.motion_period < 4 || o.motion_period % 2)
                return "motion period must be even and at least four frames";
        } else if (key == "--workload") {
            if (value != "static" && value != "motion" && value != "translation" &&
                value != "rotation")
                return "workload must be static, motion, translation, or rotation";
            o.workload = value;
        } else if (key == "--warmup") {
            if (!integer(value, o.warmup))
                return "invalid warmup";
        } else if (key == "--motion-distance" || key == "--rotation-radians") {
            double &target = key == "--motion-distance" ? o.motion_distance : o.rotation_radians;
            if (!real(value, target) || target == 0 || std::abs(target) > 10000)
                return "motion excursion must be finite, nonzero, and at most 10000 in magnitude";
        } else if (key == "--output-width") {
            if (!integer(value, o.output_width) || !o.output_width)
                return "invalid output width";
        } else if (key == "--output-height") {
            if (!integer(value, o.output_height) || !o.output_height)
                return "invalid output height";
        } else if (key == "--width") {
            if (!integer(value, o.width) || !o.width)
                return "invalid width";
        } else if (key == "--height") {
            if (!integer(value, o.height) || !o.height)
                return "invalid height";
        } else if (key == "--capacity") {
            if (!integer(value, o.capacity) || !o.capacity ||
                o.capacity > rypath::wavefront_wire::maximum_capacity)
                return "capacity must be between 1 and 131072";
        } else if (key == "--frames") {
            if (!integer(value, o.frames) || !o.frames)
                return "frames must be positive";
        } else if (key == "--seed") {
            if (!integer(value, o.seed))
                return "invalid seed";
        } else if (key == "--spectral-transport") {
            const auto parsed = parse_spectral_transport(value);
            if (!parsed)
                return "spectral transport must be auto, scalar, packet, or hero";
            o.spectral_transport = *parsed;
        } else if (key == "--hero-wavelengths") {
            o.hero_wavelengths = parse_hero_wavelength_sampling(value);
            if (!o.hero_wavelengths)
                return "hero wavelengths must be uniform or visible";
        } else if (key == "--film-jitter") {
            if (value != "independent" && value != "coherent")
                return "film jitter must be independent or coherent";
            o.coherent_film_jitter = value == "coherent";
        } else if (key == "--coating-proposal") {
            const auto policy = parse_frame_coating_proposal(value);
            if (!policy)
                return "coating proposal must be hero-only or shared-diffuse";
            o.coating_proposal = *policy;
        } else if (key == "--area-mutation-policy") {
            if (value == "auto")
                o.mutation_policy = FrameMutationPolicy::automatic;
            else if (value == "legacy")
                o.mutation_policy = FrameMutationPolicy::legacy;
            else if (value == "spectral-refresh")
                o.mutation_policy = FrameMutationPolicy::spectral_refresh;
            else
                return "area mutation policy must be auto, legacy, or spectral-refresh";
        } else if (key == "--selective-reuse") {
            bool matched = false;
            for (const auto candidate :
                 {rypath_selective::Mode::full, rypath_selective::Mode::eighth,
                  rypath_selective::Mode::quarter, rypath_selective::Mode::half_coverage,
                  rypath_selective::Mode::guide})
                if (value == rypath_selective::name(candidate)) {
                    o.selective_reuse = candidate;
                    matched = true;
                    break;
                }
            if (!matched)
                return "selective reuse must be full, eighth, quarter, half, or guide";
        } else if (key == "--selective-layout") {
            if (!rypath_selective::parse_layout(value))
                return "selective layout must be interleaved, blocks64 or surface-pairs";
            o.selective_tile_size = rypath_selective::parse_layout(value);
        } else if (key == "--selective-execution") {
            if (value != "mixed" && value != "compact")
                return "selective execution must be mixed or compact";
            o.compact_selective = value == "compact";
        } else if (key == "--area-direct-continuation") {
            if (value != "canonical" && value != "compact" && value != "collector")
                return "area direct continuation must be canonical, compact or collector";
            o.compact_direct_residual = value == "compact";
            o.fresh_direct_collector = value == "collector";
        } else if (key == "--route-replay-classes" || key == "--enhanced-shade-roles" ||
                   key == "--exact-mutation-reuse" || key == "--primary-hit-reuse") {
            if (value != "on" && value != "off")
                return std::string(key) + " must be on or off";
            if (key == "--route-replay-classes")
                o.route_replay_classes = value == "on";
            else if (key == "--enhanced-shade-roles")
                o.enhanced_shade_roles = value == "on";
            else if (key == "--exact-mutation-reuse")
                o.exact_mutation_reuse = value == "on";
            else
                o.primary_hit_reuse = value == "on";
        } else if (key == "--area-direct-split") {
            if (value != "off" && value != "on")
                return "area direct split must be off or on";
            o.enhanced_direct_split = value == "on";
        } else if (key == "--area-stencil") {
            if (value == "auto")
                o.area_stencil = FrameAreaStencil::automatic;
            else if (value == "adjacent")
                o.area_stencil = FrameAreaStencil::adjacent;
            else if (value == "reciprocal16")
                o.area_stencil = FrameAreaStencil::reciprocal16;
            else if (value == "paired-gaussian16")
                o.area_stencil = FrameAreaStencil::paired_gaussian16;
            else
                return "area stencil must be auto, adjacent, reciprocal16, or paired-gaussian16";
        } else if (key == "--area-path-domain") {
            if (value != "summed" && value != "contribution" && value != "enhanced")
                return "area path domain must be summed, contribution, or enhanced";
            o.area_path_domain = value == "summed"         ? FrameAreaPathDomain::summed
                                 : value == "contribution" ? FrameAreaPathDomain::contribution
                                                           : FrameAreaPathDomain::enhanced;
        } else if (key == "--area-discovery") {
            const auto policy = parse_frame_area_discovery(value);
            if (!policy)
                return "unknown Area discovery policy";
            o.area_discovery = *policy;
        } else if (key == "--area-contribution-replay") {
            if (value != "full" && value != "prefix")
                return "contribution replay must be full or prefix";
            o.contribution_replay =
                value == "full" ? FrameContributionReplay::full : FrameContributionReplay::prefix;
        } else if (key == "--area-temporal-reprojection") {
            if (value != "off" && value != "dual")
                return "area temporal reprojection must be off or dual";
            o.enhanced_temporal_reprojection = value == "dual";
        } else if (key == "--area-spatial-mode") {
            if (value != "all" && value != "stochastic-pairs" && value != "stochastic-shared")
                return "area spatial mode must be all, stochastic-pairs, or stochastic-shared";
            o.spatial_mode = value == "all"                ? FrameSpatialMode::all
                             : value == "stochastic-pairs" ? FrameSpatialMode::independent
                                                           : FrameSpatialMode::shared;
        } else if (key == "--area-history-cap") {
            if (!integer(value, o.enhanced_history_cap) || o.enhanced_history_cap < 1 ||
                o.enhanced_history_cap > 20)
                return "area history cap must be 1 through 20";
        } else if (key == "--area-history-cap-policy") {
            const auto policy = parse_frame_history_cap_policy(value);
            if (!policy)
                return "area history cap policy must be fixed or duplication";
            o.history_cap_policy = *policy;
        } else if (key == "--resource-profile") {
            if (value != "standard" && value != "large")
                return "resource profile must be standard or large";
            o.resource_profile =
                value == "standard" ? ResourceProfile::standard : ResourceProfile::large;
        } else if (key == "--variance-policy") {
            if (value == "paired")
                o.variance_policy = SpatialVariancePolicy::paired;
            else if (value == "center")
                o.variance_policy = SpatialVariancePolicy::center;
            else if (value == "conservative")
                o.variance_policy = SpatialVariancePolicy::conservative;
            else
                return "variance policy must be paired, center, or conservative";
        } else if (key == "--mutations") {
            if (!integer(value, o.mutation_steps) ||
                (o.mutation_steps != 0 && o.mutation_steps != 1 && o.mutation_steps != 2 &&
                 o.mutation_steps != 4))
                return "mutations must be 0, 1, 2, or 4";
        } else if (key == "--mode" || key == "--reconstruction") {
            if (mode_seen)
                return "choose reconstruction mode only once";
            mode_seen = true;
            if (value == "metalfx")
                o.reconstruction = ReconstructionMode::metalfx;
            else if (value == "temporal")
                o.reconstruction = ReconstructionMode::temporal;
            else if ((key == "--mode" && value == "raw") ||
                     (key == "--reconstruction" && value == "raw-rgb"))
                o.reconstruction = ReconstructionMode::raw_rgb;
            else
                return key == "--mode" ? "mode must be temporal, metalfx, or raw"
                                       : "reconstruction must be temporal, metalfx, or raw-rgb";
        } else if (key == "--estimator") {
            if (value == "area-replay")
                o.estimator = FrameEstimator::area_replay;
            else if (value == "independent")
                o.estimator = FrameEstimator::independent;
            else
                return "estimator must be area-replay or independent";
        } else if (key == "--exposure") {
            if (!real(value, o.exposure_ev) || std::abs(o.exposure_ev) > 24)
                return "exposure EV must be finite and in [-24,24]";
        } else if (key == "--near-plane") {
            if (!real(value, o.near_plane) || o.near_plane <= 0 ||
                !std::isnormal(float(o.near_plane)))
                return "near plane must pack to a positive normal float";
        } else
            return "unknown option: " + std::string(key);
    }
    // The viewer fixes native packed one-event wavefront execution and full Area reuse.
    // Scene opacity/vacuum and selected-library capabilities remain session admission checks.
    if ((o.route_replay_classes || o.enhanced_shade_roles || o.exact_mutation_reuse ||
         o.primary_hit_reuse) &&
        (o.estimator != FrameEstimator::area_replay ||
         o.area_path_domain != FrameAreaPathDomain::enhanced ||
         o.selective_reuse != rypath_selective::Mode::full))
        return "execution reuse/role options require full-domain Enhanced Area replay";
    if ((o.route_replay_classes || o.enhanced_shade_roles) &&
        (o.fresh_direct_collector || o.compact_direct_residual))
        return "shade roles require canonical direct continuation";
    if ((o.exact_mutation_reuse || o.primary_hit_reuse) && o.enhanced_direct_split)
        return "exact mutation and primary hit reuse require unsplit Enhanced Area replay";
    if (o.route_replay_classes && o.enhanced_direct_split)
        return "replay class routing requires unsplit Enhanced Area";
    if (o.primary_hit_reuse && o.enhanced_temporal_reprojection)
        return "primary hit reuse requires temporal reprojection off";
    if (o.coherent_film_jitter && (o.estimator != FrameEstimator::independent ||
                                   o.spectral_transport == SpectralTransportSelection::scalar ||
                                   o.spectral_transport == SpectralTransportSelection::packet))
        return "coherent film jitter requires independent hero transport and a half-pixel box "
               "filter";
    if (seen.contains("--area-path-domain") && o.estimator != FrameEstimator::area_replay)
        return "area path domain requires area-replay estimator";
    if (seen.contains("--area-contribution-replay") &&
        !frame_area_contribution_family(o.area_path_domain))
        return "contribution replay requires contribution or enhanced path domain";
    if (o.enhanced_temporal_reprojection && (o.estimator != FrameEstimator::area_replay ||
                                             o.area_path_domain != FrameAreaPathDomain::enhanced))
        return "dual temporal reprojection requires Enhanced Area replay";
    if ((o.compact_selective || o.selective_tile_size != 1) &&
        o.selective_reuse == rypath_selective::Mode::full)
        return "selective execution/layout requires a selective mask";
    if (o.selective_reuse != rypath_selective::Mode::full &&
        (o.estimator != FrameEstimator::area_replay ||
         o.area_path_domain != FrameAreaPathDomain::enhanced ||
         o.spatial_mode != FrameSpatialMode::shared ||
         o.area_stencil != FrameAreaStencil::paired_gaussian16 || o.mutation_steps ||
         o.enhanced_temporal_reprojection || o.history_cap_policy != FrameHistoryCapPolicy::fixed))
        return "selective reuse requires Enhanced paired shared Area, a fixed cap and zero "
               "mutations";
    if (o.fresh_direct_collector &&
        (!o.enhanced_direct_split || o.compact_direct_residual || o.enhanced_temporal_reprojection))
        return "fresh direct collector requires direct split, canonical residual, "
               "reprojection off";
    if (o.compact_direct_residual && !o.enhanced_direct_split)
        return "compact direct continuation requires direct split";
    if (o.enhanced_direct_split &&
        (o.estimator != FrameEstimator::area_replay ||
         o.area_path_domain != FrameAreaPathDomain::enhanced ||
         o.contribution_replay != FrameContributionReplay::prefix || o.mutation_steps ||
         o.enhanced_temporal_reprojection || o.history_cap_policy != FrameHistoryCapPolicy::fixed))
        return "direct split requires Enhanced prefix Area, zero mutations, fixed history cap "
               "and temporal reprojection off";
    if (o.coating_proposal == FrameCoatingProposal::shared_diffuse &&
        (o.demo || o.spectral_transport != SpectralTransportSelection::hero ||
         (o.estimator == FrameEstimator::area_replay &&
          o.area_path_domain != FrameAreaPathDomain::enhanced)))
        return "shared-diffuse coating proposals require PBRT hero transport with independent or "
               "Enhanced frames";
    if ((seen.contains("--area-history-cap") || seen.contains("--area-history-cap-policy")) &&
        (o.estimator != FrameEstimator::area_replay ||
         o.area_path_domain != FrameAreaPathDomain::enhanced))
        return "area history cap requires Enhanced Area replay";
    if (frame_area_contribution_family(o.area_path_domain) &&
        (o.demo || o.spectral_transport == SpectralTransportSelection::scalar ||
         o.spectral_transport == SpectralTransportSelection::packet))
        return "contribution path domains require a PBRT scene with effective hero transport";
    if (rypath_stochastic_spatial::enabled(o.spatial_mode) &&
        (o.estimator != FrameEstimator::area_replay ||
         o.area_path_domain != FrameAreaPathDomain::enhanced ||
         o.area_stencil != FrameAreaStencil::paired_gaussian16))
        return "stochastic spatial modes require Enhanced paired-gaussian16";
    if (auto reason = validate_frame_area_discovery(frame_configuration(o)); !reason.empty())
        return reason;
    if (seen.contains("--variance-policy") && o.reconstruction != ReconstructionMode::temporal)
        return "variance policy requires temporal reconstruction";
    if (!o.help && o.demo == !o.scene.empty())
        return "choose exactly one of --scene and --demo";
    if (o.width > reconstruction_dimension_limit || o.height > reconstruction_dimension_limit ||
        std::uint64_t(o.width) * o.height > UINT32_MAX)
        return "resolution exceeds reconstruction limits";
    if (!o.output_width)
        o.output_width = o.width;
    if (!o.output_height)
        o.output_height = o.height;
    if (o.output_width > reconstruction_dimension_limit ||
        o.output_height > reconstruction_dimension_limit ||
        std::uint64_t(o.output_width) * o.output_height > UINT32_MAX)
        return "output resolution exceeds reconstruction limits";
    if (o.reconstruction != ReconstructionMode::metalfx &&
        (o.output_width != o.width || o.output_height != o.height))
        return "raw and temporal output dimensions must equal internal dimensions";
    if (o.output_width < o.width || o.output_height < o.height)
        return "metalfx does not support downscaling";
    if ((!o.measurement_json.empty() || o.workload != "interactive" || seen.contains("--warmup")) &&
        (!o.frames || o.warmup >= o.frames))
        return "measurement and workloads require frames greater than warmup";
    if (o.motion_period && (o.workload != "translation" && o.workload != "rotation"))
        return "motion period requires a translation or rotation workload";
    if (o.workload == "motion" && (o.frames - o.warmup < 8 || (o.frames - o.warmup) % 4))
        return "motion requires at least eight measured frames divisible by four";
    if ((seen.contains("--motion-distance") || seen.contains("--rotation-radians")) &&
        (o.workload == "interactive" || o.workload == "static"))
        return "motion excursions require a moving workload";
    return {};
}
} // namespace rypath::viewer
