# Experimental Enhanced shading roles

`FrameConfig::enhanced_shade_roles` and the benchmark option
`--enhanced-shade-roles on` opt into two compiled variants of the existing
Enhanced shade entry. The fresh Area leaf uses role 1; temporal, spatial and
mutation replay use role 2. The default remains the generic role 0. Optional
Metal function constant 39 makes the Enhanced sink's fresh/imported predicate
constant during pipeline compilation. A mismatched nonnull request fails the
frame rather than being evaluated under the wrong role.

This changes execution only: the state ABI, queues, dispatch boundaries, random
variables, support, PDFs, weights, roulette and stopping rules stay the same.
Raw spectral accumulation remains separate from reconstruction. The option
requires packed one-event, full-domain Enhanced wavefront Area. Selective reuse,
the fresh direct collector and compact residual continuation are rejected.
Canonical direct split, suffix replay and pair compaction retain their existing
semantics. The integrated build requires the Wavefront 34 handshaking entry. Enabling roles
also requires its function constant capability.

The independent benchmark option `--shade-max-threads N` sets
`MTLComputePipelineDescriptor.maxTotalThreadsPerThreadgroup` for the selected
shade pipeline(s). Zero preserves the compiler default. Nonzero values must
cover the requested dispatch group width and be at most 1024; Metal still
validates device/pipeline limits. This is a compiler resource experiment and
does not change the actual dispatch width. The benchmark JSON settings record
both options. The native viewer exposes `--enhanced-shade-roles on|off`,
`--exact-mutation-reuse on|off` and `--primary-hit-reuse on|off`, all off by
default. It preserves native packed one-event execution and forwards these
options into the actual `FrameConfig`. The compiler thread-limit option remains
benchmark-only. The pipeline qualification CLI does not expose these controls.

Build and focused controls:

```sh
cmake --preset release
cmake --build --preset release --target rypath_hero_render_tests rypath_frame_benchmark -j3
ctest --preset release --no-tests=error -R '^cli.frame_benchmark$'
ctest --preset release --no-tests=error -R '^metal.hero_enhanced_shade_roles$'
```

The GPU control shares one physical AS between generic and specialized sessions
with independent history and records. It compares exact raw XYZ bits, published
history/temporal tuples, referenced owned records, accounting, mutation decisions
and suffix counters over three frames in diffuse-cavity and dispersive fixtures.
It covers full replay with zero mutations and prefix replay with one mutation,
a seven-path pool, pair compaction, and a compiler limit of 64 at group width 64.
The GPU test enables Metal API validation. Such exact bounded checks are stronger
than a mean check for these fixtures, but do not qualify production image quality
or performance.

For production screening, add `--enhanced-shade-roles on` to a matched existing
Enhanced frame benchmark invocation. Screen compiler limits independently using
`--shade-max-threads 64`, `128`, and `256` at a compatible fixed group width.
Keep raw captures and complete frame timings, compare against roles off / limit
zero, and retain cold compilation time, warm-up, repeated measurements and
scene-specific regressions. No speedup is claimed by this implementation.

Validation on 2026-12-01 for this implementation based on `d17920a`: Apple M4 Max,
macOS 26.6 (25G5065a), Xcode 26.6 (17F113), Apple Clang 21.0.0. The Release target
build above passed, including MSL compilation. `cli.frame_benchmark` passed
(2.10 s); `metal.hero_enhanced_shade_roles` passed all four fixture/replay cases
(169.48 s) with Metal API validation enabled. Pinned clang-format 18.1.8 and the
staged pre-commit checks passed. These are checks of this change; no historical
performance evidence is reused as qualification. Production scene quality,
production timing and independent compiler-limit screens remain unmeasured.

## Native viewer admission and receipts

The viewer rejects enabled options outside full-domain Enhanced Area. Shade roles
retain canonical direct split but reject compact continuation/collector execution.
Exact mutation and primary-hit reuse reject direct split; primary-hit reuse also
rejects dual reprojection. Scene opacity/vacuum and shader capability requirements
remain renderer session admission checks and fail visibly. Explicit `off` retains
previously supported independent, chart, selective and reconstruction workloads.

Completed raw frames pass the existing public frame qualification identity check
before reconstruction or presentation, using the submitted configuration and actual
frame metadata. Changing denoisers does not change this raw-frame identity check.
The presentation report continues counting distinct source frames through drawable
callbacks, with repeated/missing/unpresented observations accounted separately.

Report-level `requested_enhanced_shade_roles`, `requested_exact_mutation_reuse`
and `requested_primary_hit_reuse` record requests. Per-frame
`qualification_identity_verified`, `mutation_cached_evaluations`,
`primary_hit_cache_bytes`, `primary_hit_eligible`, `primary_hit_reused_queries`,
`primary_hit_captures`, `primary_hit_physical_queries` and `enhanced_pair_compaction` report actual admitted execution/accounting.
Zero cache hits are valid and do not mean the request was disabled. `FrameInfo`
has no independent shade-role/exact-reuse enabled bit, so the viewer does not
invent effective Boolean flags by copying the request. Capture metadata uses
explicit `_requested` names and actual cache count/storage fields likewise.

The viewer integration is execution plumbing; it changes no transport law,
selection weights, accumulation or reconstruction algorithm. CPU option/report
and public qualification identity tests cover the integration. Native presented
frame trials are separate hardware validation; the viewer build alone establishes
no presentation throughput or image parity result.

Viewer integration validation on the `db2ac37` base: Release `rypath_viewer`,
`rypath_viewer_options_tests` and `rypath_frame_qualification_identity_tests`
build successfully. `ctest --preset release --no-tests=error -R
'^(viewer.options|frame.qualification_identity)$'` passes both CPU tests. No new
GPU or native presentation run is included in these integration checks.
