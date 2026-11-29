// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "enhanced_path_shared.h"
namespace rypath_direct_split {
namespace ep = rypath_enhanced_path;
enum : unsigned { law_version = 1 };
// Fixed technique-labelled domain, independent of observed radiance, material,
// replay success, history and roulette. Primary emission E0 is residual.
inline bool reused(unsigned slot) { return slot == 1u || slot == 2u; }
struct Compensation {
    float value = 0;
    ep::Status status = ep::Status::ok;
};
inline Compensation compensate(float beta, float survival) {
    const auto bits = ep::math::bits(beta);
    if (!ep::math::positive_normal(survival) || survival > 1 || !ep::cp::finite({beta, 0, 0}) ||
        ((bits & 0x80000000u) && (bits & 0x7fffffffu)))
        return {0, ep::Status::invalid_value};
    if ((bits & 0x7fffffffu) == 0)
        return {beta, ep::Status::ok};
    // Reuse the contribution materializer's bit-based gradual underflow. A
    // representable positive subnormal is valid, not a reason to reject a path.
    const auto corrected =
        ep::readout({.5f, 1}, {beta, 0, 0}, ep::reuse::decompose_positive(survival));
    return {corrected.value.x, corrected.status};
}
inline ep::XYZResult residual(ep::XYZ chart_xyz, float survival, ep::reuse::Scaled generation_h) {
    if (!ep::math::positive_normal(survival) || survival > 1 || !ep::valid_density(generation_h))
        return {{}, ep::Status::invalid_value};
    if (ep::cp::zero(chart_xyz))
        return {{}, ep::Status::ok};
    const auto proposal = ep::reuse::product(ep::reuse::decompose_positive(survival), generation_h);
    return ep::readout({.5f, 1}, chart_xyz, proposal);
}
} // namespace rypath_direct_split
