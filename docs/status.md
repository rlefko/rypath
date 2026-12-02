# Project status

The native-1080p Enhanced Area pipeline supports zero or more corrected
mutations, visible-hero spectral transport, Metal hardware traversal and
either signed temporal reconstruction or native MetalFX. Its optional
one-map spatial estimator roughly halves frame time against exhaustive
four-map reuse on the M4 Max. The 50 ms Cornell/Prism and 100 ms Pavilion
budgets remain open. Initial Enhanced path and reservoir construction alone exceeds them in the native 540p screen.
[Zero-mutation performance study](zero-mutation-performance.md)

The [replay-class profile](replay-class-profiling.md) separates imported generic,
light-endpoint and interior shading on the M4 Max.

The [native 540p one-mutation study](native-540-one-mutation.md) separates fresh
spectral shading, mutation replay and spatial imports. Independent PT with native
MetalFX clears the mean budgets in the short static screen. Full Enhanced with a
mutation remains above the p95 targets. Combining specialized shading and exact
lens reuse cut motion-sequence p95 from 218 to 201 ms on Cornell and 444 to
424 ms on Pavilion night in the three-seed M4 Max comparison.

The native 960×540 investigation measures direct reuse, selective reuse and
signed reconstruction independently. Short full-domain screens and eight held-out
Cornell seeds favor ordinary compensated roulette for the residual. The experiment
has not qualified a faster production configuration across all four scenes.
[Native 540p experiments](native-540-experiments.md)

The leaf graph candidate for one Enhanced mutation passes bounded same-AS
exactness controls and measures 392.6–393.1 ms mean native MetalFX Pavilion night
frame time across three sessions
([measurements](leaf-texture-graphs.md#one-mutation-on-pavilion-night)).

The finite-depth Enhanced implementation includes reciprocal Gaussian spatial
maps, camera-only dual-motion reprojection, owned terminal and interior
reconnection on supported surfaces, bounded spectral suffix caching and
selected-null compaction. The chapter on the estimator records the paper
mechanisms covered and the material-dependent fallbacks.
[Enhanced ReSTIR implementation](restir-enhanced.md)

Native comparisons against independent references show persistent bright
patches on the Pavilion night roof and stone. A 104-frame trace captured a
large raw luminance excursion followed by a longer-lived signed reconstruction.
The pool reflection and day textures require separate checks when evaluating
changes to denoising or reservoir confidence.
[Highlight and texture measurements](zero-mutation-performance.md#pavilion-night-highlight-persistence)

The optional duplication-based confidence cap shortened the roof excursion,
but a bright stone sample survived all 104 frames with zero local duplicates.
Both native night seeds had higher whole-image denoised error with the cap.
Fixed confidence remains the default.
[Duplication-cap study and native crops](duplication-cap-study.md)

Cold expansion arithmetic repairs a reproduced Enhanced geometric-cancellation
failure. Its 185 GPU geometry controls pass, and the formerly failing native
Pavilion-night sequence completes all 40 submissions with finite final raw and
reconstructed FLOAT captures. This is numerical recovery, not scene-quality or
performance qualification; see the [validation record](restir-enhanced.md#geometric-cancellation-recovery).

The [Enhanced execution investigation](enhanced-performance.md) confirms a native
zero-mutation regression relative to contribution-prefix replay. Exact diagnostic
counts show fewer path-step calls, while current shader profiles show greater
spill storage. Outlining, completion-state, queue and fresh-reservoir experiments
provide no useful recovery and remain unadopted; their failed image controls are
preserved. Explicit field serialization and independent raw-buffer readback now
qualify the bounded diffuse complete-event probe. Its paired Xcode capture reduces
spill storage about 12%, with unchanged register allocation; production-frame
qualification remains open. The integration at `3dc8b9d` passes all 311 required
Debug tests and a full Release build, without meeting the frame-rate targets.

The fixed four-scene lower-resolution study completes 3072 evaluation frames
and 424 finite FLOAT captures with independent artifact/metric review. Enhanced
reduces the reported Cornell/Prism raw MSE relative to PT, but signed temporal
reconstruction produces higher MSE than reconstructed PT. Pavilion has large
seed variation; highlight repair is unestablished. The study has no prior Area
quality arm and supplies no native-FPS or equal-quality speedup claim. See the
[quality evidence](enhanced-performance.md#lower-resolution-quality-screen).

The [hero execution follow-up](hero-execution.md) combines exact temporal
memoization with smaller current, historical and sampled-light state. Its short
native-1080p Area-one screen retains exact final raw/reconstructed FLOAT pixels
in Cornell, Prism and Pavilion day/night. Command-level diagnostics and the
paired timing protocol are in [hero performance](hero-performance.md).
The 10× speedup and native-1080p 20–30 FPS targets remain unmet; the short static
screen does not qualify sustained or moving-camera performance. Further shader
scheduling and contribution-path reconnection remain measured follow-up work.

[Compact native triangle metadata](geometry.md#compact-native-triangle-metadata)
reduces Pavilion retained AS memory by 28.28% with exact final raw/denoised controls.
Its short screen establishes no rendering speedup; full procedural and compensated
hint records remain unchanged.

[Spectral noise controls](spectral-color-noise.md) add visible-CDF hero sampling
and explicit spectral-refresh/reciprocal spatial reuse. At `2fa3266`, the bounded
Cornell/Prism study improves Cornell strongly but fails Prism RGB-error gates,
including a signed-reconstruction regression. Both relative native cost gates
pass, while throughput remains about 0.30 FPS. New reuse settings remain
experimental; automatic selection still uses legacy mutation and adjacent sources.

[Hero wavelength PT](hero-wavelength.md) originally added four uniform visible wavelengths,
hero-driven continuation and cumulative spectral/direct-light balance MIS.
It is explicit through `--spectral-transport hero`; automatic selection retains
the prior scalar/packet behavior. Coated materials use a compensated hero-only
fallback. A 16-seed raw screen strongly reduces Cornell variance, while Prism
shows no established variance benefit and higher cost. One Prism regional mean
safeguard remains failed; a controlled roulette diagnostic reduces the discrepancy
without establishing its sole cause. This limits default adoption, not availability
for explicit comparisons. Historical scalar/packet results below do not measure hero.

The reconstruction repair includes [identical-frame capture and replay](reconstruction-diagnostics.md),
connected surface filtering, explicit signed variance policies and experimental
MetalFX input/appearance guides. Scene-quality qualification remains open;
existing performance and quality figures below remain historical.

The eight [golden-pipeline stages](golden-pipeline.md) have implemented baselines:
resident frames, native traversal, wavefront PT, full-replay Area reuse with
corrected MCMC, separate reconstruction, a native viewer and bounded end-to-end
studies.
The **native-1080p 20–30 rendered FPS target is not met across the scene suite**.
The [audited qualification record](pipeline-qualification.md) covers 17 quality
jobs (26,240 frames and 1,980 EXRs) and 108 native timing runs (3,024 frames) at
historical source `0ef51ba`. Pavilion day/night stress performance was not measured
in this snapshot; broader stress coverage remains open.

The [ReSTIR importance repair](restir-importance.md) adds source-target MIS and
final-selection marginalization. Its completed 212-job, six-seed 160×90 raw-MSE
screen shows scene-dependent gains and retained Pavilion tails; Cornell is worse
than eight independent estimates averaged, and no incremental mutation benefit
is established. Native follow-up stopped on a cold Pavilion-day GPU reservoir
validation failure after ten jobs completed; native and equal-time/total-work
acceptance remain open. Contract 5 fixes the identified rejection of representable
subnormal contributions; the failed cold frame now completes with Metal API
validation and nine focused Release tests pass. This recovery does not replace
the failed study or qualify performance. Earlier Area studies below measure the superseded
estimator; independent sampling remains the viewer default.


The reconciled MCMC-stage integration `df65c62` passes all 247 mandatory Debug
tests. Hero's analytical glass/TIR and CLI controls pass five focused tests at
`b3e0f05`; six focused sanitizer checks passed at `ddc87d2`. Each pull request
records its current publication checks separately. Mechanical checks do not
qualify scene quality or performance.

The [core execution follow-up](core-performance.md) enables exact guide reuse.
At `54fa952`, native static complete-pipeline p95 falls **4.5–29.5%** across the
six scenes versus frozen `b8dc9cc`, with matching final raw/reconstructed captures.
Only defocus meets p95 ≤50 ms in all three seeds; none meets p95 ≤33.33 ms in all
three. Query shadows, default AS builds and packed one-event execution remain the
defaults after the alternative policies miss their adoption gates. Moving frames
regenerate guides; this does not remove the coated scene's shading cost.

At historical source `0ef51ba`, the following viewer comparison was measured.
The [viewer](viewer.md) defaults to independent sampling and signed temporal
[reconstruction](reconstruction.md). Independent/temporal has lower post-cap
physical MSE than Area-one/temporal in all six static fixtures. Opt-in
[Area reuse](area-reuse.md) performs complete destination replay, with
[one corrected MCMC step](mcmc-mutations.md) and zero/two/four-step ablations.
This is a correctness baseline, not the published optimized reconnection method.
MetalFX remains explicit; its measured limitations apply to our integration,
not to the framework generally.

In that historical qualification, three-seed native complete-pipeline throughput
spans 2.93–21.97 FPS for independent sampling and 0.48–6.66 FPS for Area-one.
Only 2/90 primary runs meet
p95 ≤50 ms (two defocus/independent seeds); none meet approximately 33.33 ms,
and no scene/arm passes all three seeds. Four audited sustained runs add 1,784
frames and meet their duration requirements; none reaches 20 FPS. Next optimization
targets are stronger importance sampling, replay/reconnection efficiency and
guide/filter cost, with measured quality benefits. Offline acceptance remains separate.

Pavilion scene support merged in [PR #50](https://github.com/rlefko/rypath/pull/50).
[PR #51](https://github.com/rlefko/rypath/pull/51) delivers the subsequent transport,
sampling and performance fixes. The remaining Pavilion convergence investigation
is explicitly deferred to follow-up at the maintainer's request; its failed
quality qualification remains recorded. This is not completed PBRT parity.

The selected scene slice supports spectral packet transport, native geometry,
PT/BDPT connections and splats, raw FLOAT EXR output and separately accumulated
authored film clamping. See the [model record](pavilion-validation.md),
[architecture](architecture.md) and [closure history](pavilion-closure-validation.md).

## Renderer 27 evidence

Implementation revision `2cba19f4` passes **230 mandatory Debug tests**, **17 focused
Release tests with Metal API validation**, the separate CLI raw-output check and
**12 independent decoder tests**. All eight jobs in its
[CI run](https://github.com/rlefko/rypath/actions/runs/45003602662) pass. These
results identify the measured implementation revision; later documentation-only
commits have their own publication checks.

Packet PT now uses eta-compensated outer roulette; BDPT keeps its existing walk.
Contracts are **3/12/27/9/2**. The 1,008-byte Vertex uses a 1,024-byte slot.
All 37 generated-path fixtures pass: 313/313 canonical strategy records agree,
versus 33/313 for the inconsistent-density control. Selected shallow PT and BDPT
captures match renderer26 exactly. See [roulette validation](packet-roulette-validation.md).

The completed performance study passes all six 64-spp gates, with **48 captures
and 48 same-arm output audits**. At 320×170, mean render/accumulation time is
**47.9% lower by day** and **17.7% lower by night** than the frozen fast renderer14
baseline. This compares rypath revisions, not PBRT or time to equal image quality.
Both **1600×850 day-256/night-512** images and all four modified-reference raw/clamped
companions are complete, with finite/count/provenance audits and retained previews.

The fresh quality study completed **384 native captures and 256 records**, using
64 runs per renderer and scene. All **36 raw RGB mean safeguards pass**, but
**0/48 simultaneous variance/tail bounds pass**. The common uncertainty margin
multiplies point ratios by 251.9; 42/48 point ratios are at most 1.25. Raw pool/glass
and two night-tail excesses remain. Passing the permissive mean safeguards does
not establish equal converged images, and the current margin's driver is unresolved.

## Deferred follow-up

The [Pavilion investigation record](pavilion-convergence-follow-up.md) preserves
exact metrics, consumed seeds, source/model identities, images, artifact locations
and a concrete restart sequence in [issue #52](https://github.com/rlefko/rypath/issues/52).
Raw bias versus variance, per-sample clamping's
effect on the limiting image, secondary specular texture footprints, and time to
a shared quality target remain open. No further Pavilion study is running.

Full pinned-corpus coverage and offline MVP acceptance remain unestablished.
Unsupported geometry/media receive explicit diagnostics; broader materials,
cameras, media and mesh support remain on the [roadmap](roadmap.md).
