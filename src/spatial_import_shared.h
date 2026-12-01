// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "enhanced_chart_shared.h"

namespace rypath_spatial_import {
namespace chart = rypath_enhanced_chart;
namespace ew = rypath::enhanced_wire;
namespace cw = rypath::contribution_wire;
using Word = ew::Word;
enum Category : Word { generic_replay, owned_endpoint, interior, category_count, invalid };
// Structural request classification only. Endpoint ownership does not establish
// cheap evaluation; an interior tag does not establish a usable suffix receipt.
// Fresh and selected-null requests are counted separately by their actual law.
inline Category classify(ew::Record record, Word selected_slot, Word depth) {
    if (selected_slot == cw::enhanced_null_slot ||
        !chart::valid_chart(record, selected_slot, depth))
        return invalid;
    if (record.tag == ew::generic)
        return generic_replay;
    if (record.tag >= ew::triangle_area && record.tag <= ew::environment_omega)
        return owned_endpoint;
    return record.tag == chart::interior_zomega ? interior : invalid;
}
} // namespace rypath_spatial_import
