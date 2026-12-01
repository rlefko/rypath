// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "replay_shared.h"
#if !defined(__METAL_VERSION__)
#include <string_view>
#endif
namespace rypath_selective {
using Word = rypath_replay::Word;
enum class Mode : Word { full = 0, eighth = 1, quarter = 2, half_coverage = 3, guide = 4 };
inline bool valid(Mode m) { return Word(m) <= 4; }
// A fixed screen-space domain, independent of transport entropy and radiance.
// The low bits are balanced in every aligned eight-pixel horizontal block.
enum : Word { surface_pairs = 8 };
inline bool valid_tile(Word tile) { return tile == 1 || tile == 64 || tile == surface_pairs; }
inline bool needs_geometry(Mode mode, Word layout) {
    return mode == Mode::guide || layout == surface_pairs;
}
inline bool fixed(Mode m, Word x, Word y, Word tile = 1) {
    if (!valid_tile(tile))
        return false;
    if (tile == surface_pairs)
        tile = 1;
    x /= tile;
    y /= tile;
    const Word rank = (x + 3u * y) & 7u;
    return m == Mode::full || (m == Mode::eighth && rank < 1u) ||
           (m == Mode::quarter && rank < 2u) || (m == Mode::half_coverage && rank < 4u);
}
inline bool edge(bool center, bool neighbor) { return center && neighbor; }
inline bool history_allowed(Mode current, Mode previous, bool same_context, bool same_epoch,
                            Word tile = 1, Word previous_tile = 1) {
    return valid(current) && valid(previous) && valid_tile(tile) && valid_tile(previous_tile) &&
           tile == previous_tile && current == previous && same_epoch &&
           (current == Mode::full || same_context);
}
#if !defined(__METAL_VERSION__)
inline const char *layout_name(Word tile) {
    return tile == 1               ? "interleaved"
           : tile == 64            ? "blocks64"
           : tile == surface_pairs ? "surface-pairs"
                                   : "invalid";
}
inline Word parse_layout(std::string_view value) {
    return value == "interleaved"     ? 1u
           : value == "blocks64"      ? 64u
           : value == "surface-pairs" ? surface_pairs
                                      : 0u;
}
inline const char *name(Mode m) {
    return m == Mode::full            ? "full"
           : m == Mode::eighth        ? "eighth"
           : m == Mode::quarter       ? "quarter"
           : m == Mode::half_coverage ? "half"
           : m == Mode::guide         ? "guide"
                                      : "invalid";
}
#endif
} // namespace rypath_selective
