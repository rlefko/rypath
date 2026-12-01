// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "enhanced_motion_wire.h"

// The four orientations in a cell agree on the same ordered list of surfaces.
// Score all three perfect matchings before reading any path sample.
namespace rypath_surface_pair {
namespace em = rypath::enhanced_motion_wire;
using Word = em::Word;
struct Cell {
    Word pixels[4], corner;
};
inline Cell cell(Word pixel, Word width, Word height, Word direction, Word offset_x,
                 Word offset_y) {
    const Word dx = (direction & 1u) ? 8u : 16u;
    const Word dy = direction <= 2 ? 8u : 16u;
    const Word x = pixel % width + offset_x, y = pixel / width + offset_y;
    Cell result{};
    result.corner = Word((x & dx) != 0) + 2u * Word((y & dy) != 0);
    for (Word i = 0; i < 4; ++i) {
        const Word px = ((x & ~dx) + (i & 1u) * dx) - offset_x;
        const Word py = ((y & ~dy) + (i >> 1u) * dy) - offset_y;
        result.pixels[i] = px < width && py < height ? py * width + px : em::absent;
    }
    return result;
}
inline float cost(em::Geometry a, em::Geometry b) {
    if (a.status != em::finite || b.status != em::finite || a.material != b.material)
        return -1;
    const auto n = a.geometric_normal, m = b.geometric_normal;
    const float cosine = n.x * m.x + n.y * m.y + n.z * m.z;
    const float scale =
        a.pixel_footprint > b.pixel_footprint ? a.pixel_footprint : b.pixel_footprint;
    if (!(scale > 0 && cosine >= .9f))
        return -1;
    const auto p = a.camera_relative_position, q = b.camera_relative_position;
    const float x = (p.x - q.x) / scale, y = (p.y - q.y) / scale, z = (p.z - q.z) / scale;
    const float plane_a = n.x * x + n.y * y + n.z * z, plane_b = m.x * x + m.y * y + m.z * z;
    const float planes = plane_a * plane_a + plane_b * plane_b;
    const float separation = x * x + y * y + z * z;
    if (!(planes <= 18.f && separation <= 4096.f))
        return -1;
    return planes + separation / 4096.f + (cosine < 1.f ? 1.f - cosine : 0.f);
}
struct Quartet {
    em::Geometry g[4];
};
inline Word donor(Quartet q, Word corner) {
    Word best_count = 0, best_flip = 0;
    float best_cost = 0;
    for (Word flip = 1; flip <= 3; ++flip) {
        const Word other = flip == 1 ? 2u : 1u;
        const float a = cost(q.g[0], q.g[flip]), b = cost(q.g[other], q.g[other ^ flip]);
        const Word count = Word(a >= 0) + Word(b >= 0);
        const float sum = (a >= 0 ? a : 0) + (b >= 0 ? b : 0);
        if (count > best_count || (count == best_count && sum < best_cost)) {
            best_count = count;
            best_cost = sum;
            best_flip = flip;
        }
    }
    const Word candidate = corner ^ best_flip;
    return cost(q.g[corner], q.g[candidate]) >= 0 ? candidate : corner;
}
} // namespace rypath_surface_pair
