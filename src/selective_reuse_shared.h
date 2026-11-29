// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "replay_shared.h"
namespace rypath_selective {
using Word = rypath_replay::Word;
enum class Mode : Word { full = 0, eighth = 1, quarter = 2, half_coverage = 3, guide = 4 };
inline bool valid(Mode m) { return Word(m) <= 4; }
// A fixed screen-space domain, independent of transport entropy and radiance.
// The low bits are balanced in every aligned eight-pixel horizontal block.
inline bool fixed(Mode m, Word x, Word y) {
    const Word rank = (x + 3u * y) & 7u;
    return m == Mode::full || (m == Mode::eighth && rank < 1u) ||
           (m == Mode::quarter && rank < 2u) || (m == Mode::half_coverage && rank < 4u);
}
inline bool edge(bool center, bool neighbor) { return center && neighbor; }
inline bool history_allowed(Mode current, Mode previous, bool same_context, bool same_epoch) {
    return valid(current) && valid(previous) && current == previous && same_epoch &&
           (current == Mode::full || same_context);
}
#if !defined(__METAL_VERSION__)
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
