# Wavelength mutation primary-hit experiment

`--primary-hit-reuse on` selects an experimental packed Enhanced shader. The
ordinary shader remains the default; its false function constant removes cache
code. This experiment is independent of latent-lens whole-result reuse.

Only wavelength-block mutations may read the cache, including full wavelength
refresh proposals. Every other block evaluates its ordinary primary query.
The host requires native intersections, packed one-event Enhanced Area,
the existing opaque-shadow geometry/visibility eligibility proof and proven vacuum media.
That proof excludes procedural geometry and zero-area triangles, media, mix/glTF visibility,
alpha/nonopaque instances and null/invisible surfaces. It
rejects selective routing, motion donor mapping, direct splitting, and other
unsupported configurations. Dielectric dispersion and finite aperture are
allowed: only the primary geometric query is reused, and the rest of spectral
transport, medium-free surface shading, MIS, roulette and MH remain unchanged.

Each authoritative pixel owns one scalar 84-byte entry per frame slot. Entries
contain all eight ray words (origin, direction, min/max), the complete closest-hit
result, the frame serial, owner and validity. The frame's first fresh reset
invalidates the entries. Only the initial event (`count=1`, `crossings=0`) may
capture or read a hit; exact ray words, serial and owner must match. The renderer
and acceleration structures remain immutable throughout that frame. A mismatch
runs the ordinary query. It updates the entry only if a subsequent mutation
could read it. A cache hit preserves the ordinary wavelength assignment
before processing the returned hit.

Captures are per owner, not pooled slot, so pool recycling and queue reordering
do not transfer geometry between rays. Existing dispatch barriers publish writes
between replay phases; only one path owns a pixel inside a phase. The candidate
budgets both cache slots and retains them with the ordinary wavefront buffers.
Two 1920x1080 slots reserve 348,364,800 bytes; 960x540 reserves 87,091,200 bytes.

The integrated experiment writes entries only when a later mutation can use them. The last mutation can read an entry. A miss at that step and all subsequent spatial imports never write entries. The physical query counter covers capture or lookup work within that schedule.

Per-frame JSON reports `primary_hit_eligible`, `primary_hit_reused_queries`,
`primary_hit_captures`, `primary_hit_physical_queries` and
`primary_hit_cache_bytes`. Opaque nonempty geometry makes every hit one actual
closest-query removal. These counters do not reduce path evaluations, logical
sample accounting, proposal attempts or MH steps. Capture/query counts and
eligible/hit bounds are validated before publishing a frame.

The same-AS oracle is `rypath_frame_leaf_texture_tests --primary-hits`. It
compares exact raw FLOAT pixels, selected payloads/normalizers/densities/records,
temporal tuples and MH counters for one/four steps and both proposal laws. It
includes moving cameras, finite-aperture dispersive glass, a zero-step read-negative control,
and host rejection of alpha and assigned camera media. Performance qualification
requires an on/off comparison from the same binary with all other settings fixed.

At the experimental stack on `bf4002b`, the Debug same-AS oracle passes all 28
submissions with Metal API validation on the local Apple GPU, and the separate
queue/owned protocol suite passes. The small opaque fixture removes 68 primary
queries across four legacy one-step frames and 185 across four refresh one-step
frames; four refresh steps remove 1,367. These are fixture-specific coverage
counts, not performance measurements. The zero-step negative removes zero.
Moving-camera and finite-aperture dispersive cases retain exact tuples and raw
pixels. The first extended trial stopped on an invalid dielectric fixture that
retained a diffuse constant; the corrected fixture passes. No renderer mismatch
was observed in that trial.

Executed commands: `cmake --preset debug`; `cmake --build --preset debug --target
rypath_frame_leaf_texture_tests rypath_frame_benchmark rypath_wavefront_queue_tests
-j3`; `MTL_DEBUG_LAYER=1 build/debug/rypath_frame_leaf_texture_tests --primary-hits`;
`MTL_DEBUG_LAYER=1 build/debug/rypath_wavefront_queue_tests build/debug/rypath.metallib`.
GPU runs used the shared validation lock. Both Debug and Release benchmark
builds succeed. The per-worktree logs are `build/debug/primary-hit-regression.log`
and `build/debug/primary-hit-queue.log`. Full scene quality and timing remain
separate qualification work; strict ineligibility must be reported as such.
