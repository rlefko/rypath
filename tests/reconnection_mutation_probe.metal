// SPDX-License-Identifier: GPL-3.0-only
#include "../src/reconnection_mutation_shared.h"
using namespace metal;
namespace local = rypath_reconnection_mutation;
// Compile-only adapter. No renderer geometry or device execution is claimed.
kernel void rypath_reconnection_mutation_probe(const device local::Transition *inputs [[buffer(0)]],
                                               const device uint *entropy [[buffer(1)]],
                                               device local::Result *outputs [[buffer(2)]],
                                               uint index [[thread_position_in_grid]]) {
    auto pending = local::prepare(inputs[index]);
    for (uint word = 0; word < rypath_enhanced_reservoir::maximum_random_words &&
                        pending.status == local::Status::ok && !pending.support_rejection &&
                        !pending.acceptance.decision.complete;
         ++word)
        local::feed_random_word(
            pending, entropy[index * rypath_enhanced_reservoir::maximum_random_words + word]);
    outputs[index] = local::finish(pending);
}
