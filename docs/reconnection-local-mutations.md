# Reconnection-local mutation arithmetic and representation gate

This is an experimental transition kernel and finite weighted-measure oracle.
It adds no renderer policy, dispatch, default change, physical model change or
claim of faster rendering. The current spectral proposal remains unchanged.

The proposed rendering adaptation of Sawhney et al.,
[§4.3 and Appendix C](https://arxiv.org/html/2211.00166), would perturb one
eligible diffuse reconnection vertex, hold the rest of the path fixed, test
both adjacent connections, and choose between local and existing spectral
proposals with equal probability. Ineligible states use spectral exclusively.
The paper stores the successor vertex and inverts the predecessor's sampling
map. Its Equation 20 is a primary-sample-space transition ratio, including the
PDFs of the two affected outgoing directions and successor geometry. It cannot
be transplanted into our world-direction chart without changing measure.

## Transition contract

Let `mu` be the declared augmented path measure: film, lens and wavelength
coordinates, replay-tail identity, contribution label and owned path-chart
coordinates. Unused coordinates remain latent; pinhole lens coordinates do not
disappear. Chart measures include their own area, direction or counting
coordinates. The evaluator's `h_eval` is a density in this measure, not the
measure itself. A finite oracle cell has mass `mu[x]`; its mass need not be
uniform, even when film/lens/spectral coordinates are uniform.

For eligibility `e(x)`, define the complete proposal density in one common
measure as

```text
s(x) = 1/2 if e(x), otherwise 1
l(x) = 1/2 if e(x), otherwise 0
q(x,y) = s(x) q_spectral(x,y) + l(x) q_local(x,y)
```

Evaluate eligibility again at `y` for the reverse density. Include overlapping
components, self proposals, inverse multiplicities and actual chart Jacobians.
For finite transition probabilities `Q`, the required density is
`q(x,y) = Q(x,y)/mu[y]`. For an inverse sampling map `I` into primary coordinates,
a local chart density contains `k(I(y)|I(x)) * abs(det D I(y))`; the full
inverse includes the unchanged-successor constraints. A symmetric primary
perturbation does not make this chart proposal symmetric. A blocked connection,
changed first-eligible label, zero reverse support or unsupported inverse rejects
that attempt. Do not retry or reassign its probability to spectral.

With positive target density `t`, ideal acceptance and the correction for the
**actual represented** acceptance probabilities are

```text
A_ideal(x,y) = min(1, t(y) q(y,x) / (t(x) q(x,y)))
W_accepted = W * q(y,x) A(y,x) / (q(x,y) A(x,y))
W_rejected = W
```

The implementation in
[reconnection_mutation_shared.h](../src/reconnection_mutation_shared.h) retains
scaled mantissas/exponents, rescales both MH scores by one common exact
power of two before imposing serialized exponent bounds, uses the existing
strict represented-dyadic decision
primitive, and computes the weight correction from that same dyadic in both
directions. It returns UCW `W`, whereas production Area stores `Z=W*t`.
An adapter must make that conversion explicitly. Zero proposal target or reverse
support rejects without entropy. Invalid inputs, incomplete decisions or an
unrepresentable accepted weight fail visibly; they are not MH rejections.
The complete step count remains fixed, including self and rejected proposals.

For a properly weighted input, `E[W h(X)] = integral h dmu`. Accepted incoming
weighted flow from `x` to `y` is

```text
mu[x] Q(x,y) A(x,y) correction(x,y)
  = mu[y] Q(y,x) A(y,x)
```

Adding retained rejection flow recovers mass `mu[y]`. This applies to signed
integrands and nonstationary properly weighted starts; it does not require
burn-in. The identity is exact in real arithmetic with actual probabilities.
Rounded density and weight arithmetic introduce numerical error. A caller must
supply densities matching its sampler, including rounding or a separately
justified error envelope. The arithmetic helper does not construct or validate
a geometric proposal, establish finite-FLOAT unbiasedness, or prove that any
renderer chart has the required inverse.

## Concrete production integration gate

The existing `interior_zomega` record owns pivot triangle UV and world direction,
not a successor point. Moving UV while retaining direction translates the
outgoing ray, changing the suffix. Recomputing a direction toward a previously
traced successor also does not preserve its owned coordinate: our FLOAT plane
fixture reconstructs successor Y as `0x1.666668p-1` instead of the original
`0x1.666666p-1`. The fixture uses pivot `(0x1p-5, 0x1.6p-2, 0)` and successor
`(binary32(.3), binary32(.7), 1)`, with normalized direction and ordinary
multiply/divide arithmetic under contraction disabled. This demonstrates a
representation failure in that proposed adapter, not a renderer intersection
failure or evidence that all geometric mutations are impossible.

The actual implementation confirms the missing contracts:

- `enhanced_wire::Record` has 48 bytes and stores no successor UV/identity.
  `enhanced_hybrid_runtime::candidate` forces the pivot and launches the stored
  direction; the next native hit supplies the successor as an ordinary hit.
- `rypath_area_mutation_prepare` preserves the source record and changes replay
  coordinates only. Its finish path verifies that proposal payload. A local
  record mutation requires a distinct owned proposal record and receipt, rather
  than overwriting the selected source before acceptance.
- The two-operation suffix tape stores spectral operations, terminal factors
  and evaluator-context identity. It is an execution cache, not an owned
  successor coordinate or an inverse-scattering certificate. It cannot by itself
  establish unchanged successor geometry or the local transition density.

A correct bounded renderer slice therefore needs a successor-owning chart with
both adjacent visibility receipts, predecessor sampling inversion (or another
explicit reversible proposal), first-eligible validation in both directions,
true proposal densities in the new chart measure, and enough inverse/latent
state to recover the selected source. It must preserve film/lens/spectral/tail
and contribution-label identity, recompute affected spectral BSDF/MIS factors,
and define cache invalidation. Its new law/version and proposal-record lifetime
must survive accept/reject and historical bank rotation. These changes are not
pretended by a new policy that only perturbs existing UV or a replay seed.

## Validation on the isolated implementation

Base revision: `d17920a`. Environment: AppleClang 21.0.0, C++20 on macOS arm64;
Metal compiler 32023.883. These checks concern this experiment, not historical
renderer qualification:

```sh
cmake --preset debug -DRYPATH_ENABLE_METAL=OFF
cmake --build --preset debug --target rypath_reconnection_mutation_tests -j 2
ctest --preset debug -R '^render.reconnection_mutation$' --no-tests=error
```

Debug and ASan/UBSan each pass the focused CTest. The 32-state oracle
independently constructs full proposal rows over film, lens,
wavelength and four pivot cells, with nonuniform cell mass, eligibility changes,
one blocked adjacent link, local/spectral self-overlap and one-way local support.
It enumerates weighted accepted/rejected paths from a nonstationary start through
0/1/2/4 steps, checks every indicator and signed contributions, and checks
represented decision equality boundaries, exponent-separated acceptance and
weight preflight. Large mixture components are halved before the final range
check; common out-of-range MH score factors cancel without discarding valid
ratios. Accepted uphill/downhill return values, entropy counts and status are
checked through the completed transition interface. Maximum pair-flow absolute residual is `4.65661e-10`.
Negative controls detect omitted weight correction, omitted state-dependent
component selection and omitted cell-mass conversion, with residuals
`0.032517`, `0.00292969` and `0.00390625`, respectively. Tests bound numerical
error; they do not prove a continuous renderer kernel correct.

The compile-only Metal adapter can be checked without device access:

```sh
xcrun --sdk macosx metal -std=metal3.1 -fno-fast-math -c \
  tests/reconnection_mutation_probe.metal -o /tmp/rypath-reconnection-mutation-probe.air
xcrun --sdk macosx metallib /tmp/rypath-reconnection-mutation-probe.air \
  -o /tmp/rypath-reconnection-mutation-probe.metallib
```

Both compile and link pass. Two existing no-message `static_assert` warnings
come from `enhanced_reservoir_shared.h`. No GPU execution, real-scene eligibility,
continuous chart inverse/Jacobian check, complete-frame parity, quality study or
performance measurement has been run for this kernel. Renderer integration
remains gated on the representation contracts above.
