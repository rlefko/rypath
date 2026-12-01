// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "enhanced_reservoir_shared.h"

#if defined(__METAL_VERSION__)
#define RYPATH_LOCAL_THREAD thread
#else
#define RYPATH_LOCAL_THREAD
#endif

// Experimental arithmetic only: no geometry sampler or production dispatch.
// Densities must describe the ACTUAL complete proposal in one common measure,
// including state-dependent component selection, overlaps and chart Jacobians.
// For finite cells of mass mu[y], pass Q(x,y)/mu[y], not Q(x,y).
namespace rypath_reconnection_mutation {
namespace er = rypath_enhanced_reservoir;
namespace reuse = rypath_reuse_mis;
using Number = er::Number;
using Status = rypath_mutation::Status;
struct Transition {
    Number weight, source_target, proposal_target;
    Number forward_density, reverse_density;
};
struct Prepared {
    er::PreparedNormalizerAcceptance acceptance;
    Number source_weight{0, 0}, accepted_weight{0, 0};
    bool support_rejection = false;
    Status status = Status::ok;
};

// Spectral everywhere; eligible states choose local/spectral with equal odds.
// An unavailable/blocked local outcome retains its probability as rejection;
// callers must not retry it or transfer its probability to spectral.
inline er::NumberResult mixture_density(bool eligible, Number spectral, Number local) {
    if (!er::valid_number(spectral) || !er::valid_number(local))
        return {{0, 0}, er::Status::invalid_candidate};
    if (!eligible)
        return {spectral, er::Status::ok};
    if (er::zero(spectral) && er::zero(local))
        return {};
    auto sum =
        er::zero(spectral) ? local : (er::zero(local) ? spectral : reuse::sum(spectral, local));
    --sum.exponent;
    return er::checked_result(sum);
}

inline Prepared prepare(Transition input) {
    Prepared p;
    p.source_weight = input.weight;
    if (!er::positive(input.weight))
        p.status = Status::invalid_weight;
    else if (!er::positive(input.source_target) || !er::valid_number(input.proposal_target))
        p.status = Status::invalid_target;
    else if (!er::positive(input.forward_density) || !er::valid_number(input.reverse_density))
        p.status = Status::invalid_domain;
    if (p.status != Status::ok)
        return p;
    if (er::zero(input.proposal_target) || er::zero(input.reverse_density)) {
        p.support_rejection = true;
        return p;
    }
    auto source = reuse::product(input.source_target, input.forward_density);
    auto proposal = reuse::product(input.proposal_target, input.reverse_density);
    // Scores are used only through their ratio. Rescale BOTH by one exact
    // power of two before imposing Number's serialized exponent domain.
    const int maximum = source.exponent > proposal.exponent ? source.exponent : proposal.exponent;
    const int minimum = source.exponent < proposal.exponent ? source.exponent : proposal.exponent;
    int shift = maximum > int(er::maximum_exponent) ? maximum - int(er::maximum_exponent) : 0;
    if (minimum - shift < -int(er::maximum_exponent))
        shift = minimum + int(er::maximum_exponent);
    source.exponent -= shift;
    proposal.exponent -= shift;
    if (!er::positive(source) || !er::positive(proposal)) {
        p.status = Status::arithmetic_failure;
        return p;
    }
    // Reuse the represented-dyadic decision, not its symmetric-Q normalizer.
    p.acceptance = er::prepare_normalizer_acceptance({.5f, 1}, source, proposal);
    p.status = p.acceptance.status;
    if (p.status != Status::ok)
        return p;
    auto corrected =
        reuse::product(input.weight, reuse::quotient(input.reverse_density, input.forward_density));
    if (!er::same(source, proposal)) {
        const auto probability = p.acceptance.smaller_ratio;
        const auto rare =
            reuse::normalized(float(probability.significand), -int(probability.bit_count));
        corrected = er::less(source, proposal) ? reuse::product(corrected, rare)
                                               : reuse::quotient(corrected, rare);
    }
    // UCW' = UCW * q(y,x) A(y,x) / (q(x,y) A(x,y)). The dyadic
    // probability above is exactly the one sampled in BOTH directions.
    // Intermediate exponents can exceed Number's serialization range; every
    // mantissa operation remains normal, and only the final weight is stored.
    const auto result = er::checked_result(corrected);
    if (result.status != er::Status::ok)
        p.status = Status::arithmetic_failure;
    else
        p.accepted_weight = result.value;
    return p;
}
inline Status feed_random_word(RYPATH_LOCAL_THREAD Prepared &p, er::Word word) {
    if (p.status == Status::ok && !p.support_rejection)
        p.status = er::feed_random_word(p.acceptance, word);
    return p.status;
}
struct Result {
    Number weight{0, 0};
    er::Word words_used = 0;
    bool accepted = false;
    Status status = Status::ok;
};
inline Result finish(RYPATH_LOCAL_THREAD const Prepared &p) {
    if (p.status != Status::ok)
        return {{0, 0}, 0, false, p.status};
    if (p.support_rejection)
        return {p.source_weight, 0, false, Status::ok};
    auto result = er::finalize_normalizer_acceptance(p.acceptance);
    return {result.accepted ? p.accepted_weight : p.source_weight, result.words_used,
            result.accepted, result.status};
}
} // namespace rypath_reconnection_mutation
#undef RYPATH_LOCAL_THREAD
