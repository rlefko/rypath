// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "sha256.hpp"
#include <span>
#include <string>
namespace rypath::frame_benchmark {
// Bind executed sampling policies while retaining the physical scene/camera
// identity and every historical default/shared-coating-only identity.
inline std::string
sampling_source_identity(std::string physical, bool shared_coating, bool coherent_film,
                         const char *selective_reuse = "full", bool direct_split = false,
                         bool compact_direct_residual = false, unsigned selective_tile_size = 1,
                         bool fresh_direct_collector = false, bool delta_unit_discovery = false) {
    const auto bind = [&](const char *policy) {
        const auto binding = physical + policy;
        physical = digest_hex(sha256(
            std::span(reinterpret_cast<const std::uint8_t *>(binding.data()), binding.size())));
    };
    if (shared_coating)
        bind("|frame-coating:shared-diffuse-v1");
    if (coherent_film)
        bind("|frame-film:coherent-box-v1");
    if (std::string(selective_reuse) != "full")
        bind((std::string("|frame-selective-v1:") + selective_reuse).c_str());
    if (direct_split)
        bind("|frame-first-surface-direct-v1");
    if (compact_direct_residual)
        bind("|frame-direct-continuation:compact-v1");
    if (std::string(selective_reuse) != "full" && selective_tile_size != 1)
        bind((std::string("|frame-selective-layout-v1:") + std::to_string(selective_tile_size))
                 .c_str());
    if (fresh_direct_collector)
        bind("|frame-direct-collector:ordinary-v1");
    if (delta_unit_discovery)
        bind("|frame-area-discovery:delta-unit-v2");
    return physical;
}
} // namespace rypath::frame_benchmark
