// SPDX-License-Identifier: GPL-3.0-only
#pragma once
namespace rypath_enhanced_discovery {
enum class Policy : unsigned { canonical = 0, delta_unit = 1 };
enum : unsigned { canonical_law = 1, delta_unit_law = 2, function_constant = 48 };
inline constexpr bool valid(Policy policy) {
    return policy == Policy::canonical || policy == Policy::delta_unit;
}
// The caller supplies hero connectibility AFTER wavelength preparation. Rough
// glass and mixed lobes remain connectible and retain the canonical survival.
inline float desired(Policy policy, bool connectible, float canonical) {
    return policy == Policy::delta_unit && !connectible ? 1.f : canonical;
}
} // namespace rypath_enhanced_discovery
