// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "frame_session.hpp"
#include "texture_graph_wire.h"
#include <algorithm>

namespace rypath {
// Prove the entire uploaded graph, including dormant nodes. Camera rebasing
// changes mapping data only, so this immutable kind/type proof remains valid.
inline bool frame_proves_leaf_texture_graphs(const RenderScene &scene, const FrameConfig &c) {
    const bool covered_estimator = c.estimator == FrameEstimator::independent ||
                                   (c.estimator == FrameEstimator::area_replay &&
                                    c.area_path_domain == FrameAreaPathDomain::enhanced &&
                                    (c.mutation_steps == 0 || c.mutation_steps == 1));
    if (c.force_generic_texture_graphs || c.execution != FrameExecution::wavefront ||
        c.intersection_profile != IntersectionProfile::native ||
        c.packet_layout != FramePacketLayout::packed || c.packet_events != 1 ||
        c.specialize_diffuse_events || c.coherent_film_jitter || !covered_estimator ||
        scene.spectral_transport != SpectralTransport::hero || scene.texture_graph.nodes.empty())
        return false;
    return std::ranges::all_of(scene.texture_graph.nodes, [](const auto &node) {
        return node.type <= texture_graph_wire::spectrum &&
               texture_graph_wire::leaf_kind(node.kind);
    });
}
} // namespace rypath
