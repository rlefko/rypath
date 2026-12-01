// SPDX-License-Identifier: GPL-3.0-only
#include "spatial_import_shared.h"
#include <iostream>
#include <stdexcept>
namespace {
namespace si = rypath_spatial_import;
namespace ew = rypath::enhanced_wire;
namespace chart = rypath_enhanced_chart;
void need(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}
} // namespace
int main() try {
    auto record = ew::empty_record();
    need(si::classify(record, 0, 0) == si::generic_replay, "Generic replay import");
    need(si::classify(record, rypath::contribution_wire::enhanced_null_slot, 0) == si::invalid,
         "Structural null is not an import owner");
    record.reserved = 1;
    need(si::classify(record, 0, 0) == si::invalid, "Malformed generic fails classification");
    for (auto tag :
         {ew::triangle_area, ew::positional_mass, ew::distant_mass, ew::environment_omega}) {
        record = ew::empty_record();
        record.tag = tag;
        record.event_ordinal = 0;
        record.light_id = 0;
        if (tag == ew::triangle_area) {
            record.instance = record.primitive = 0;
            record.kind = rypath::render_wire::triangle_primitive;
            record.coordinate_bits[0] = chart::bits(.25f);
            record.coordinate_bits[1] = chart::bits(.5f);
        } else if (tag == ew::environment_omega)
            record.coordinate_bits[2] = chart::bits(1);
        need(si::classify(record, 1, 1) == si::owned_endpoint, "Owned endpoint tag partition");
        need(si::classify(record, 0, 1) == si::invalid, "Endpoint import requires NEE label");
    }
    const auto interior = chart::encode({chart::interior_zomega,
                                         1,
                                         0,
                                         0,
                                         rypath::render_wire::triangle_primitive,
                                         .25f,
                                         .5f,
                                         {0, 0, 1}},
                                        4, 3);
    need(interior.status == chart::Status::ok && si::classify(interior.value, 4, 3) == si::interior,
         "Interior structural category without inferred cache support");
    const auto terminal = chart::encode({chart::terminal_surface,
                                         1,
                                         0,
                                         0,
                                         rypath::render_wire::triangle_primitive,
                                         .25f,
                                         .5f,
                                         {0, 0, 0}},
                                        2, 3);
    need(terminal.status == chart::Status::ok && si::classify(terminal.value, 2, 3) == si::invalid,
         "Unadopted terminal-surface chart is not inferred as supported endpoint");
    std::cout << "Spatial import structural categories pass\n";
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
