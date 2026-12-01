# Exact spatial import dispatch investigation

This execution investigation keeps the existing estimator, path measure and
sampling schedule. It adds profile-only per-pass import categories and tests the
existing opt-in selected-null compaction against ordinary replay. It does not
introduce a new geometric proposal, infer an inverse chart, or enable compaction
by default. Timing qualification remains separate.

## Actual import categories

| Prepared request | Current execution | What the diagnostic establishes |
| --- | --- | --- |
| Structural selected-null | Dense shade publishes zero without transport, or compaction admission publishes zero without allocating a queue owner | Exact selected-null request, not a radiance-based shortcut |
| Canonical generic record | Ordinary deterministic replay to the selected contribution label | Structural generic chart; no inferred suffix |
| Owned light endpoint | Replay prefix and force the owned area, mass or world-direction endpoint | Endpoint ownership; no claim that evaluation is cheap |
| Owned interior, successful suffix receipt | Replay to the forced pivot, validate its chart/first-eligible label and live boundary PDF, then apply the exact sequential suffix | Actual successful 0/1/2-operation receipt |
| Owned interior, suffix cache miss | Keep the untouched post-pivot walk and continue ordinary deterministic evaluation | Actual failed suffix query and exact fallback |
| Owned interior without suffix query | Ordinary selected-prefix/full evaluation, unsupported context, or source/result identity requiring recapture | Interior category alone does not establish cache eligibility |

`spatial_import_shared.h` classifies valid nonnull source records only. It does
not read suffix contents or interpret a chart tag as a successful cache result.
Fresh canonical paths are counted as physical evaluations but not imports.
Selected-null requests remain separate even when their source is generic.
The unadopted terminal-surface chart is not silently called a supported endpoint.

The suffix lookup already checks immutable source/result identity, nonzero
context token, selected-prefix mode, active interior chart, exact tape coverage
and live immediate PDF when required. Its hit/miss counters are the only reported
receipt outcomes. Subtracting hits and misses from the number of interior imports
counts requests that never reached a suffix query; it does not identify a cause
or mean that those paths were eligible for a cache hit.

## Existing exact execution candidate

`--area-pair-compaction on` performs an admission pass over all requests. A
selected-null request publishes its exact zero contribution/evaluator receipt;
a nonnull request enters the work list once. Admission never loads ray, BSDF or
hero pools. Compacted owners claim their destination before initialization,
validate list bounds and duplicates, and retain the same raw sample, target,
selection entropy and history publication. Overflow or inconsistent ownership
fails visibly. Every nonnull request still enters the canonical evaluator.

The candidate therefore saves queue initialization and dispatch work for
structural nulls. It does not remove a real black path based on evaluated
radiance, skip an expensive nonnull owner, or replace prefix replay with an
unqualified endpoint/suffix approximation. Its benefit depends on actual null
fractions and admission overhead. Production defaults remain unchanged.

## Per-pass diagnostics

For supported `--profile-stages` Enhanced packed one-event frames with full reuse
selection, every completed `path_work.passes[]` evaluation row now contains:

```json
"imports": {
  "available": true,
  "structural_nulls": 0,
  "cached_mutations": 0,
  "generic_replay": 0,
  "owned_endpoint": 0,
  "interior": 0,
  "suffix_hits": [0, 0, 0],
  "suffix_misses": 0
}
```

The existing pass labels distinguish fresh, temporal-forward, temporal-reverse,
mutation and each spatial map. Cached temporal leaves have no dispatch row.
Finalize has no import counts. Inactive or unsupported diagnostics set
`available=false`, including selective masks whose excluded owners are not
structural selected-nulls. The category atomics are specialized out of wall-mode
initialization/refill pipelines; they are not added to the shade entry.

Each complete nonfresh leaf must satisfy

```text
generic + owned_endpoint + interior + structural_nulls + cached_mutations = pixels
physical_evaluations + structural_nulls + cached_mutations = pixels
sum(suffix_hits) + suffix_misses <= interior
```

Fresh leaves have zero imports. All category sums use bounded arithmetic. A bad
GPU partition fails the frame; duplicate or invalid host diagnostic publication
invalidates the diagnostic. Counters are read only after command completion and
published once per complete leaf, so repeated queue quanta do not recount owners.
The standalone probe used Wavefront contract 32. Integrated contract 34 appends
three counters after the exact-mutation and primary-hit counters (84 to 96 bytes). No record, history or contribution-path law changes.

## Validation

The implementation is based on `d17920a`. Release targeted builds of the benchmark,
hero-frame controls, structural classifier and diagnostic tests pass with
AppleClang 21.0.0 on macOS arm64 and Metal compiler 32023.883. Portable checks pass:

```sh
cmake --preset release
cmake --build --preset release --target rypath_frame_benchmark \
  rypath_hero_render_tests rypath_spatial_import_tests rypath_gpu_diagnostics_tests -j 3
ctest --preset release -R '^(render.spatial_import|frame.gpu_diagnostics)$' --no-tests=error
```

The GPU-independent benchmark CLI check also passes. The structural oracle covers generic, all four owned-light tags, interior,
selected-null exclusion, malformed records and unsupported terminal surfaces.
The diagnostic oracle checks the complete-leaf partition, duplicate publication,
overflow, excess suffix receipts and malformed null/category totals.

The bounded GPU control is `metal.hero_spatial_imports`. It uses independent
histories on the same AS, three 7x7 scenes, three cold/warm frames per scene,
11-owner queues, selected-prefix replay and suffix caching. It compares compact
and ordinary replay raw pixels, published weighted tuples, actual path-step
counts and all per-pass categories/receipts. The depth-six cavity uses albedo .9 so later selected atoms exceed the two-operation
tape. The test requires witnesses of structural null, generic, owned-endpoint,
interior, successful suffix work and actual cache-miss fallback.

On the M4 Max, Release with Metal API validation passes `metal.wavefront_queue`
in 14.62 seconds and the initial bounded spatial control in 87.01 seconds.
The explicit late-atom fixture passes in 81.89 seconds. The renderer implementation
is `2d59bc6`; the latter run changes only the test cavity depth/albedo and requires
nonzero miss witnesses. Its aggregate spatial categories are 208 generic, 656
owned-endpoint and 312 interior imports. Across all evaluation phases it records
784 structural nulls, 266 actual suffix hits and 142 actual suffix misses. These
are work witnesses, not independent statistical samples. Raw pixels, published
weighted tuples, per-pass categories, suffix outcomes and actual path-step counts
match compact and dense execution exactly. All GPU checks held the shared
exclusive execution lock. Local logs are `.cache/validation/spatial-import-001/`
(`parity.log`, `late-atom-parity.log`, `late-atom-details.log`).

No four-scene timing, sustained performance, equal-quality speedup or default
promotion is established by these controls. A source chart tag is not evidence
that its local geometric mutation is reversible; that is a separate
representation requirement.
