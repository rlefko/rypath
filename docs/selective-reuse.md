# Selective Area reuse experiment

`--selective-reuse eighth|quarter|half|guide` routes a fixed pixel domain through
Enhanced Area reuse and the remaining pixels through independent visible-hero PT.
Every pixel traces one fresh path per frame and publishes one raw estimate.
`--selective-reuse full` retains full Enhanced behavior; `--estimator independent`
is the all-PT control. This is an explicit experiment, not a new default or an
established quality/performance improvement.

The frame benchmark and pipeline qualifier accept the option. The qualifier
applies it only to the Area arm; its independent evaluation and reference batches
retain ordinary independent PT. Admission requires packed one-event Enhanced
full reuse, one shared reciprocal Gaussian map, zero mutations, fixed confidence,
and no reprojection, pair compaction, ancestry diagnostics or coherent film jitter.
Unsupported combinations fail rather than silently selecting another estimator.

## Routing and mathematical contract

For raster coordinates `(x,y)`, rank is `(x + 3*y) mod 8`. Eighth, quarter and half
select ranks below 1, 2 and 4 respectively. Every aligned eight-pixel horizontal
block has exact requested coverage. This fixed screen-space assignment does not
inspect current path contributions, reservoir weights, or random choices.

The guide policy uses deterministic center-pinhole geometry. It selects quarter
coverage on finite surfaces and also finite pixels bordering sky/unsupported
geometry, a different primary material, geometric-normal dot product below 0.9,
or depth difference above 10% of center depth. It reads the full immutable guide
plane before creating the mask. It is a geometric heuristic, not an estimator
of difficult transport, material roughness, reflection correspondence, or variance.
Guide construction cost is included; static identical contexts reuse geometry.
Finite-lens transport retains the existing primary-guide approximation.

A selected pixel uses the existing Enhanced fresh discovery and temporal law.
With `--area-direct-split on --area-direct-continuation collector`, its fresh
trajectory instead follows the ordinary PT collector for D={N0,E1} and the
complementary residual. Mixed execution does this in one wavefront. Compact
execution partitions active and inactive owners into the collector and ordinary
PT queues respectively. Each pixel still traces one complete fresh trajectory.
The host checks function constant 44 on the selected collector shader before building the session. This distinguishes the combined path from libraries that implement full-coverage collection alone.
An unselected pixel uses the ordinary PT path sum, including ordinary outer
roulette, in the fresh dispatch. Its output is retained separately and restored
at finalization. It is not the Enhanced fresh-only selected-contribution output.
Nonfresh unselected requests are analytic nulls and trace no additional paths.

For each atlas involution, admit an edge only when both endpoints are selected.
Otherwise both endpoints become self singletons. No selected pixel reads an
unselected reservoir. This restricts every reciprocal map to the selected domain;
it does not expand mask coverage. Complementary donor/canonical terms use the
same restricted map, including structural confidence across the four possible
atlases. The one shared sampled atlas and inverse-probability law are unchanged.
Boundary/self aliases retain the existing singleton law.

At each pixel the assignment chooses an estimator of the same physical film
integral before drawing that pixel's transport sample. There is no coverage
probability multiplier: every pixel receives an estimate. This argument requires
valid PT and Enhanced estimators and does not establish their exact floating-point
unbiasedness. Selecting between outputs using observed radiance would require
a different derivation and is not implemented. The existing source-target MIS
foundation is recorded in [Enhanced transport](restir-enhanced.md) and
[Veach's transport framework](https://www.graphics.stanford.edu/papers/veach_thesis/).

`--selective-execution mixed` branches between ordinary and Enhanced walks in
one shade kernel. `compact` runs separate inactive PT and active Enhanced fresh
work lists, with specialized shade programs. Each pixel is admitted once;
excluded queue owners are scheduling placeholders, not traced samples. The
untouched active fresh sample survives the PT subpass. Replay preparation occurs
once and nonfresh reuse retains the same restricted-map law.

`--selective-layout blocks64` applies the same rank to `(x/64,y/64)`, assigning
coherent 64-pixel blocks before transport. Partial raster blocks make exact
coverage differ slightly from nominal fractions; actual counts are reported.
`interleaved` remains the default. Neither layout changes the per-pixel law.
Layout is part of sampling identity and history compatibility. Lower coverage
alone does not guarantee lower time.

## History, ABI and evidence

Sessions freeze policy and dimensions. Session compatibility and benchmark
sampling identities include the routing policy while preserving physical-source
identity. Camera/evaluator-context or epoch changes invalidate all selective
reservoir history and cached geometry. Inactive history records are explicitly
invalid. No history crosses from a previously unselected domain to a selected
one. The all-full policy retains its existing history rules.

Area contract 24 and integrated wavefront contract 31 append explicit routing fields and
resource bindings; old libraries fail the existing version/size handshake. The
raw buffer, retained PT plane, mask, and geometry remain owned until command
completion. Added allocations enter existing workspace budgets.

Per-frame JSON reports the actual policy, selected Area pixel count, and selected
reciprocal pair pixel count. The latter counts both orientations, so actual pairs
are half that count; remaining selected pixels are singletons for the sampled
map. SIMD-reduced atomic tallies measure these counts. Full controls do not tally
pair counts. Legacy logical evaluation counts retain dense proposal positions;
unselected replay positions appear as analytic nulls, and inactive temporal cache
positions remain counted in the dense cached schedule. Counts are not extra paths
or independent samples.

The qualifier preserves its existing physical `source_identity` for matching
references and adds a separate `sampling_source_identity`, effective policy and
counts to frame records. EXR metadata records policy and counts. Benchmark source
identity additionally binds the executed mask policy. Raw and reconstructed
images remain separate, unclamped physical measurements; reconstruction remains
an approximation.

`render.selective_reuse` checks exact fixed coverage, symmetric edge restriction
and sampling-identity separation. `metal.selective_reuse` exercises four masks
on a diffuse plane, paired inactive-PT output, finite publication/counts,
static cache use, camera invalidation and epoch invalidation. These bounded
controls do not qualify the four-scene suite, motion fidelity or time to quality.

At base revision `7d17626`, the first implementation passes its Release Metal
build, five focused CPU/CLI checks, and the four-mask native fixture control on
M4 Max with Metal API Validation. The native control checks paired inactive PT,
finite/count publication, static cache use, camera/epoch resets, and a guide
transition to an all-sky zero-coverage domain. An earlier paired-PT failure
exposed replay-based RNG initialization on inactive pixels; ordinary sample/lens
initialization and ordinary continuation RNG repair that contract. These checks
are on this change; earlier scene-quality measurements remain inherited.
Four-scene timing and held-out fidelity are still pending.

## Compact validation scope

The compact shader uses an explicit ordinary-PT program capability, rather than
inferring routing from the Enhanced flag. This keeps future residual-only shader
programs from being mistaken for inactive PT. Per-frame `selective_pt_paths` and
`selective_area_paths` must sum to raster pixels, and the latter must equal the
actual mask count. Dense logical proposals remain separate from physical paths.

Fixed-mask qualification reports raw/reconstructed metrics for selected and
inactive populations and their two-pixel mask-boundary and interior strata.
`--metric-region NAME,X0,Y0,X1,Y1` additionally records protected scene ROIs.
Guide masks are omitted from fixed CPU cohorts because their geometry-derived
selection must be captured separately. Metrics are computed after timed rendering.

The earlier mixed Cornell screen at revision `a1b542f` retained native inactive
raw PT equality, but missed the timing target at all tested coverages and worsened
reconstructed MSE against PT for its single exploratory endpoint. Those results
are historical exploratory evidence, not compact timing or held-out validation.
The first compact GPU prototype failed because queue validation rejected
scheduling nulls in ordinary PT. The current guard admits them only for the
explicit compact selective fresh PT program, while retaining all work/count
constraints and the ordinary-PT rejection. Compact GPU controls and native
matched studies must be reported separately.

## Combined direct integration

The initial integrated routing used Area 24 (136 bytes) and wavefront 28
(80 bytes). The ordinary-path direct collector extends the shared wavefront
contract to 31 (84-byte configuration, 120-byte handshake) and retains Area 24. Direct split, compact direct continuation,
and selective routing retain constants 35, 36, and 37; explicit ordinary PT
bundle capability uses 38. The direct and layout fields occupy separate words.
The inactive compact PT bundle disables direct collection and residual shaders;
active Enhanced owners retain the chosen direct continuation. Final inactive
readout restores only its independent PT estimate. These remain opt-in flags;
unsupported direct/reprojection/suffix/mutation combinations fail explicitly.

The viewer accepts both selective flags, propagates them to immutable sessions,
and reports requested/effective layouts, execution modes and physical route
counts in measurements and captures. The integrated qualifier retains horizons,
progressive raw metrics and protected ROI reporting alongside mask populations.

### Geometry-matched spatial pairs

`--selective-layout surface-pairs` keeps the interleaved routing mask. Each
of the four spatial maps groups pixels into disjoint sets of up to four. Their
horizontal and vertical separations are eight or sixteen pixels, so the
partners of an interleaved selected pixel have the same routing rank. The
existing map poses translate the cell origins. Cropping a cell at the image
boundary removes only the out-of-frame endpoints.

Each quartet compares its three possible pairings using deterministic
center-ray geometry. Both endpoints must have finite geometry, matching root
material, similar geometric normals, and a bounded displacement measured in
pixel footprints. The rule maximizes the number of compatible pairs, then
minimizes the symmetric geometric cost. An unmatched endpoint maps to itself.
Both directions see the same ordered quartet, including at mask and image
boundaries. Traced colors, reservoir weights and sampled film/lens points
never enter the decision. The uniform draw among four maps, both reciprocal
MIS terms, and independent transport on inactive pixels retain their existing
laws. Marking the guide as needed also charges its generation to frame time.

This is an experimental adaptation of
[Compatibility-Guided Neighbor Selection for ReSTIR](https://research.nvidia.com/labs/rtr/publication/junkins2026compatibility/)
that enforces reciprocal matching for the shared-map estimator. The published
algorithm and its reported error reductions use a different neighborhood.
