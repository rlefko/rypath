# Stable native triangle callback experiment

A triangle intersection callback retaining the complete closest surface in a
`ray_data` payload does **not** reproduce the current native manual query exactly.
It remains an isolated test library and executable. No renderer option, production
shader, estimator, sampling law or default changes, and no performance pilot is
qualified.

## Contract and probe

Both arms traverse the same native triangle acceleration structure. The query arm
calls production `trace_validated_surface`. The callback forces nonopaque traversal,
disables culling and any-hit termination, and updates outer distance, instance,
geometry, primitive and barycentrics for a closer offer or a lexicographically
earlier identity at exactly equal binary32 distance. The returned hardware surface
cannot overwrite the payload. An additional callback arm always rejects while
collecting its own best offered surface; it diagnoses pruning without claiming to
be an equivalent optimization.

The original six fixtures cover single triangles, shared edges/vertices, duplicate
primitives, coplanar overlaps, coincident instances and separated layers. Four
placements cover identity, mirrored/nonuniform scale, shear and axis permutation.
Rays include grazing, parallel/coplanar, front/back faces, finite segment endpoints,
signed zero, deterministic interiors/misses and invalid input. Invalid rays share
the production query's validation guard; they do not independently exercise a
callback validator. New fixtures add 128 overlapping coplanar triangles with
permuted bounds and 65 differently scaled coincident instances.

A separate CPU double oracle transforms vertices into world space and scans
projected triangles. All three arms check ordinary interiors/misses against its
existing numerical tolerances. Exact segment endpoints, grazing/shared-edge rays
are covered by the native differential only: the oracle uses open endpoints and
the native profile retains its documented near-edge limitations. A 512-byte output
guard checks excess dispatched lanes. The strict gate compares all nine packed
surface words, including distance and barycentric bits.

## Measured result

Measured 2026-11-30 from base `0d8b120` plus this isolated probe on Apple M4 Max
(40 GPU cores), macOS 26.6 (`25G5065a`), Xcode 26.6 (`17F113`), MSL 3.1 strict
floating point, Debug host, with Metal API validation enabled. Earlier opaque
intersector evidence at unmerged `2f40f87` reported 43 ties in 2,136 rays; that is
historical evidence, not a check on this implementation.

The callback passes all original 2,136 rays bit for bit. The expanded 2,848-ray
suite fails: the instrumented three-arm run reports **35** query/callback
full-field differences, all in the 128-coplanar fixture, and **6,624** independent
oracle comparisons pass. Preceding two-arm and three-arm runs reported 37 and 50 differences; exact
counts/choices depend on the tested traversal/instrumentation and are not an
acceptance threshold. Equal-distance offers and replacements are observed, so
merely retaining stable state in the payload is insufficient.

Concrete identity-transform counterexamples from the instrumented run:

- Ray `(1,1,3) + t (0,0,-2)`, default range: query selects primitive 42,
  callback 21, reject-all callback 5, all at `t_bits=0x3fc00000` (1.5).
  The bounded callback receives query primitive 42 at that same distance; its
  stable comparison selects 21. Thus even the query's offered/pruned candidate
  set is not the complete set of mathematical equal-distance triangles.
- Fixture ray 22: query selects primitive 47 at `t_bits=0x3fbffffe`, bounded
  callback selects primitive 49 at `0x3fbfffff`. The bounded callback never
  receives primitive 47; reject-all traversal recovers exactly the query's
  complete surface. The probe prints the deterministic ray construction and
  every result's distance/UV words to reproduce this witness.

The fixture's primitive `j` has vertices `(-e,-e,0)`, `(e,-e,0)`, `(0,e,0)`, where
`e = 0.5 + ((73*j) mod 128)/32` for `j=0..127`. No approximation tolerance can
make differing IDs or packed barycentrics an exact replacement contract.

Apple's [MSL specification](https://developer.apple.com/metal/Metal-Shading-Language-Specification.pdf)
documents triangle callbacks and payload side effects, but these measurements
reject equivalence of the resulting offer streams to this manual query. They do
not establish an Apple API defect or a physical-intersection error: the independent
oracle accepts both bounded native answers within the declared tolerances.

## Reproduce

```sh
cmake --preset debug
cmake --build --preset debug --target rypath_stable_intersector_probe -j3
ctest --preset debug -R '^metal.stable_intersector_control$' --no-tests=error
MTL_DEBUG_LAYER=1 build/debug/rypath_stable_intersector_probe \
  build/debug/rypath-stable-intersector.metallib
```

The baseline CTest checks the original six fixtures. The expanded standalone
command is an adoption gate and exits **1** on the measured counterexample; it is
intentionally not registered as a passing regression. Serialize hardware runs with
other GPU measurements. Cornell/Prism/Pavilion renderer timing is deliberately
unperformed because exactness fails before integration.
