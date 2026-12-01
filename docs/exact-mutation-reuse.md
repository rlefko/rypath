# Exact mutation reuse experiment

`--exact-mutation-reuse on` enables an experimental evaluator substitute for
Enhanced Area mutations. It enables compact owner admission internally; compare
against `--exact-mutation-reuse off --area-pair-compaction on` to hold admission
constant. The default is off. This is an execution experiment, with unchanged
proposal, target, MH correction, step count and raw estimator.

Only pinhole lens-block proposals with a canonical generic selected chart and
unit chart density qualify. Pinhole ray generation never reads lens words;
generic replay retains the original tape and does not reconstruct an owned
endpoint. Reconnected charts and finite aperture always replay. An unchanged
geometric path alone is insufficient to establish identical numerical tuples:
owned-chart reconstruction can change arithmetic and the selected target density.
The wavelength word, film and tail coordinates remain unchanged by this shortcut.

Prepare retains the proposed payload, copies the generic record and suffix into
an independent fresh result bank, publishes the cached XYZ and density, then uses
the ordinary mutation finish and acceptance path. Accepted lens coordinates are
therefore retained even when the physical ray is unchanged. Normalization and
attempt/accept counters retain the full schedule. Admission claims exactly one
owner completion for cached work and never enters the transport pools. Cached,
physical and analytic-null evaluations remain disjoint; the report exposes
`mutation_cached_evaluations` separately and includes it in `cached_evaluations`.
The Area/Wavefront wire versions are 25/32.

The same-AS regression is `rypath_frame_leaf_texture_tests --exact-mutations`.
It compares exact raw FLOAT pixels, selected payloads, normalizers, target
fractions/exponents, selected records, temporal tuples, attempts and accepts,
with independent histories and suffix storage. Both arms use compact admission.
It includes a generic sky with positive cache coverage, a surface fixture with
owned fallbacks, and a finite-aperture negative control, using a five-slot pool
and repeated submissions including a sample index beyond 32 bits.

At the experimental change based on `d17920a`, the Debug same-AS regression
passes all twelve submissions with Metal API validation on the local Apple GPU.
The surface fixture records 347 hits, the pinhole sky 615 hits, and the finite
aperture control zero hits. Exact accounting, leaf proof and benchmark CLI tests
also pass. These bounded controls establish no scene-quality or speed benefit.
The first scheduling trial exposed a history-frame admission failure: temporal
memoization advanced the leaf after its reuse flag had been stamped. The actual
initialized leaf now stamps that flag immediately before wavefront reset.

Commands: `cmake --preset debug`; `cmake --build --preset debug --target
rypath_frame_leaf_texture_tests rypath_frame_benchmark -j3`; `MTL_DEBUG_LAYER=1
build/debug/rypath_frame_leaf_texture_tests --exact-mutations`; `ctest --preset
debug -R 'frame.area_evaluation_context|render.leaf_texture_proof|cli.frame_benchmark'`.
GPU execution was serialized with the project's shared validation lock.
Performance measurements remain separate.
