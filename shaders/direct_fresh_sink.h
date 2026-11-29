// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "../src/direct_fresh_shared.h"
#include "enhanced_sink.h"
namespace rypath_direct_fresh_runtime {
constant bool specialization [[function_constant(rypath::wavefront_wire::direct_fresh_constant)]];
inline bool enabled(uint requested) {
    return is_function_constant_defined(specialization) ? specialization : requested != 0;
}
namespace df = rypath_direct_fresh;
namespace ep = rypath_enhanced_path;
namespace ew = rypath::enhanced_wire;
namespace cw = rypath::contribution_wire;
namespace wf = rypath::wavefront_wire;
struct Sink {
    thread df::State &state;
    device const rypath::render_wire::Point *cie;
    constant rypath::render_wire::Parameters &parameters;
    device const wf::Config &config;
    uint pixel;
    device ew::Record *records;
    device ew::Evaluation *evaluations;
    ew::Record atom_record = ew::empty_record();
    ep::reuse::Scaled atom_h{.5f, 1}, atom_generation_h{.5f, 1};
    void reset_atom() thread {
        atom_record = ew::empty_record();
        atom_h = atom_generation_h = {.5f, 1};
    }
    bool mapping_import(uint) const thread { return false; }
    ew::Record imported_record() const thread { return ew::empty_record(); }
    void set_atom(const thread ew::Record &record, ep::reuse::Scaled h,
                  ep::reuse::Scaled generation_h) thread {
        atom_record = record;
        atom_h = h;
        atom_generation_h = generation_h;
    }
    template <typename Wavelengths>
    void add(uint index, float4 term, const thread Wavelengths &lambda) thread {
        if (state.failed || (index != 1u && index != 2u) || !all(isfinite(term)) || any(term < 0)) {
            state.failed = 1;
            return;
        }
        float3 xyz = 0;
        for (uint lane = 0; lane < 4; ++lane) {
            const float wavelength = lambda.lambda[lane], pdf = lambda.pdf[lane];
            if (!(wavelength >= 360 && wavelength <= 830 && isfinite(pdf) && pdf > 0)) {
                state.failed = 1;
                return;
            }
            xyz += rypath_frame_sensor::cie(cie, wavelength, false) * (term[lane] / pdf / 4.f);
        }
        auto e = df::expand(state, config.contribution_depth, config.contribution_target_scale);
        if (index == 1u && e.observed == 0)
            e.observed = 1; // E0 is outside the fixed domain.
        const auto h = index == 1u ? atom_h : ep::reuse::Scaled{.5f, 1};
        const auto generation_h = index == 1u ? atom_generation_h : ep::reuse::Scaled{.5f, 1};
        auto pending = ep::prepare_update(e, index, {xyz.x, xyz.y, xyz.z}, 1.f, h, generation_h);
        for (uint ordinal = 0;
             pending.status == ep::Status::ok && !pending.decision.decision.complete &&
             ordinal < ep::er::maximum_random_words;
             ++ordinal) {
            const auto word = rypath_enhanced_resampling_decision::word(
                {pixel, config.contribution_serial_low, config.contribution_serial_high,
                 parameters.seed_low, parameters.seed_high},
                rypath_enhanced_resampling_decision::fresh_site(index), ordinal);
            if (word.status != rypath_enhanced_resampling_decision::Status::ok) {
                state.failed = 1;
                return;
            }
            ep::feed_random_word(pending, word.value);
        }
        const auto updated = ep::commit_update(e, pending);
        state = df::pack(e);
        if (updated.status != ep::Status::ok) {
            state.failed = 1;
            return;
        }
        if (updated.selected) {
            const auto receipt = evaluations[pixel];
            if (!rypath_enhanced_runtime::pending_owned(receipt, config.pixel_count, pixel, true)) {
                state.failed = 1;
                return;
            }
            records[ulong(receipt.result.bank) * config.pixel_count + receipt.result.pixel] =
                index == 1u ? atom_record : ew::empty_record();
        }
    }
    bool finish(thread float3 &xyz, thread cw::Evaluation &result) thread {
        auto receipt = evaluations[pixel];
        if (state.failed ||
            !rypath_enhanced_runtime::pending_owned(receipt, config.pixel_count, pixel, true))
            return false;
        auto e = df::expand(state, config.contribution_depth, config.contribution_target_scale);
        e.observed = e.descriptor.slot_count; // Every unobserved slot is structurally outside D.
        const auto selected = ep::finalize(e, ep::StopReason::depth_end);
        if (selected.status != ep::Status::ok)
            return false;
        result = {ep::fresh_slot, selected.selected_slot, selected.normalizer.fraction, 1};
        receipt.normalizer_exponent = selected.normalizer.exponent;
        receipt.target_h_fraction = selected.selected_h.fraction;
        receipt.target_h_exponent = selected.selected_h.exponent;
        receipt.ready = 1;
        if (selected.selected_slot == ep::null_slot)
            records[ulong(receipt.result.bank) * config.pixel_count + receipt.result.pixel] =
                ew::empty_record();
        evaluations[pixel] = receipt;
        xyz = {selected.xyz.x, selected.xyz.y, selected.xyz.z};
        return all(isfinite(xyz));
    }
};
} // namespace rypath_direct_fresh_runtime
