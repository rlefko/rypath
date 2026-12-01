# Delta Chain Discovery Experiment

`--area-discovery delta-unit` explicitly changes fresh Enhanced Area sampling.
The native viewer accepts the same option and records the selected policy and law in its measurement file and EXR captures.
It can perform more fresh transport work and changes individual sample values.
`canonical` remains the default in frame sessions, the frame benchmark and pipeline
qualification. This experiment changes no BSDF, physical throughput, canonical
path coordinates or independent PT reference. The measurements below compare it with canonical discovery.

## Proposal And Weight

After existing hero wavelength preparation, the renderer evaluates the actual
prepared BSDF's `hero_connectible` predicate. Starting at the same depth as
canonical external discovery, the delta-unit proposal chooses desired survival
one when no active hero lane has connectible support. Diffuse, rough and mixed
connectible support retain the original desired survival. This is a proposal
adaptation, not a new physical model or a claim that delta paths cost nothing.

The original `prepare_gate` and `commit_gate` still handle every gate, including
unit gates. Survival uses the existing upward-quantized 24-bit threshold and
represented probability product, with the same minimum-probability backstop and
state validation. Unit gates increment the gate count while leaving probability
unchanged. Their random-word address is unused; other gates retain their exact
counter addresses. Physical beta is never divided by discovery survival.

An atom is observed with its actual accumulated discovery probability `a_j`.
Fresh selection retains the original score `alpha_j/(a_j*h_gen)` and readout.
For a single positive endpoint, the returned value is `F_j/a_j` on the discovery
survival event, with expectation `F_j`; signed XYZ and chart likelihoods retain
the original represented operations. Unit survival changes `a_j` and support
frequency, not `F_j`. Imported replay returns before discovery gating and still
evaluates the fixed owned atom with the canonical physical law. No second
Horvitz–Thompson factor is applied to imports.

## Identity And Admission

The mode requires full-domain, packed, one-event wavefront Enhanced Area without
direct split. Other requested modes fail explicitly. The selected shader must
declare Boolean function constant 48; a requested opt-in cannot silently use an
older library. Disabled use retains old-library compatibility.

Canonical discovery keeps law 1; delta-unit uses law 2 in `FrameInfo`, the exact
Area domain context and evidence metadata. The canonical transport law and
owned-record format remain unchanged. Sampling source identity additionally
binds `frame-area-discovery:delta-unit-v2`; every historical canonical sampling
identity is preserved. Qualification checks requested/effective policy, law and
capability before labeling or exporting a result.

A FrameSession's sampling policy is immutable and its history belongs to that
session. Changing policy requires a new session, which starts with empty history.
Domain-context comparisons include the discovery law. Reconstruction streams explicitly reject a different discovery policy, including
internal diagnostic sessions sharing one renderer. Rejection does not consume
or invalidate the stream history. Ordinary separately built sessions also have
the existing renderer/profile ownership isolation. There is no frame-history checkpoint load/resume API: EXR snapshots are
evidence, not resumable reservoir checkpoints. Their policy/law metadata and
sampling source identity distinguish the experiment; independent PT checkpoint
identity and reference sampling are unchanged.

## Reproducible Checks

```sh
cmake --preset release
cmake --build --preset release --target rypath_frame_benchmark rypath_pipeline_qualification rypath_hero_render_tests rypath_contribution_prefix_probe rypath_enhanced_discovery_tests -j3
ctest --test-dir build/release -R '^(render.enhanced_discovery|frame.qualification_identity|frame.area_evaluation_context|reconstruction.camera|cli.frame_benchmark|cli.pipeline_qualification)$' --output-on-failure
ctest --test-dir build/release -R '^(metal.hero_delta_discovery|metal.contribution_prefix|metal.reconstruction_discovery_policy)$' --verbose --output-on-failure
```

The portable oracle checks a diffuse/smooth-glass/rough-glass/smooth-conductor
schedule with exact dyadic probabilities. Its analytic chain survival is 1/64
canonically and 1/8 under delta-unit; actual gate commits and signed endpoint
readouts reproduce the corresponding means. It also checks unchanged diffuse
survival and rejection of malformed prior probability at a unit gate.

The same-AS control uses independent histories, 49 pixels, capacity 11, zero and
four mutations, and three consecutive frames in an all-diffuse cavity. It
requires exact raw XYZ, weighted history/temporal tuples and work, mutation and
suffix accounting.

A separate GPU probe constructs structurally valid diffuse, smooth glass, rough
glass, thin transmission and mixed-smoothness active-lane BSDFs, calls the
production connectibility predicate and Sink gates with known incoming betas,
and verifies represented probabilities and unchanged import gating for both
policies. This material/gate probe does not traverse an acceleration structure
or establish a real-scene mean or quality gain.

Twenty-one consecutive same-AS fresh samples traverse an attenuating diffuse
transmission sheet and two matched-index thin dielectric sheets to the sole
emitter. They require positive emission rescued from canonical discovery cuts
and the 16-fold compensation on surviving canonical samples. Serial 20 is an
explicit CPU-selected Philox branch control whose two gate words survive; the
test requires its positive canonical endpoint, so compensation cannot pass
vacuously. This AS test address was selected for branch coverage, not mean
evidence.

On the M4 Max, 54 same-AS submissions passed with Metal API validation.
The all-diffuse raw pixels, weighted reservoir tuples and accounting were
identical under both policies at zero and four mutation steps. In the
transmitted-emitter fixture, the unit gate reached the emitter in 21 of 21
trials. The canonical gate reached it once with the expected 16-fold weight
(Y 215.993 versus 13.4995). The standalone material/import and bidirectional
reconstruction-history rejection checks also passed.

GPU checks use Metal API validation and the shared exclusive GPU lock. Retain
source/binary hashes and per-test output with each measured receipt. Broader
transmissive-scene quality and performance measurements remain separate work.

## Pavilion night

![Five matched Pavilion night views with roof and pool detail](images/pavilion-night-delta-discovery.png)

Each column uses the same native 960×540 raster, camera, seed and display
transform. The two signed columns use history 64 and five spatial iterations.
At submission 104 the canonical raw roof mean was 0.02624, compared with 0.00814
under unit delta survival. The signed estimates were 0.01384 and 0.00555. The
displayed reference is the independent full frame at 512 SPP. The larger,
independent roof measurement averages 0.00555 over eight batches of 1,024 SPP
(batch standard error 0.00053).

The original 224-frame sequence contained a diffuse–mirror–glass–emitter
path selected at frame 82. Canonical discovery survived its three gates with
probability 0.18443. At twice the 8,192-SPP reference mean, raw exceedances
fell from 42 frames to eight, and signed exceedances fell from 64 to zero.
Mean positive *regional mean* excess fell from 0.00462 to 0.00058 before
denoising and from 0.00320 to 0.000009 after signed reconstruction. Over
the same frames, whole-image signed RGB MSE against the 512-SPP full-frame
reference rose 1.6%, and raw MSE rose 5.9%. These are fixed-frame diagnostics
on the sequence that motivated the experiment. Fine pool ripple gain against
the corrected 8,192-SPP pool crop was 0.909 for canonical signed history and
0.913 for unit delta survival.

A separate native MetalFX timing on seed 10391 gave 322.7 ms/frame under
canonical discovery and 330.3 ms/frame under unit delta survival (96 measured
stationary frames after eight warm-ups). Both attempted one mutation per pixel.
A native cold submission from the public implementation matched the research
build in all 1,555,200 raw RGB float words. The two sessions independently
built their acceleration structures. They also matched in all 518,400
mutation attempts, 166,896 accepts, 957,692 physical evaluations and 597,508
analytic nulls. The next submission matched the trial in all transition
counters, including 1,036,800 cached evaluations and 237,208 accepted
mutations. A separate native viewer run reported law 2 on all eight
submissions and displayed all six measured frames after warm-up.
The renderer still defaults to canonical discovery.

A separate viewer smoke on revision `a365e55` combined delta-unit discovery,
fresh/imported shade roles and exact lens reuse. All six measured Pavilion
night frames were presented after warm-up. Each frame verified its actual
source identity, discovery law 2 and enabled compact admission. This scene
reported zero cached finite-lens evaluations, so the run checks coexistence
and presentation rather than a lens-reuse speedup.

## Held-out comparison

Each of eight new seed sessions traced the same static view for 96 submissions. After eight warm-up submissions, each arm had 20.0 seconds of measured signed-pipeline time. The score integrates the last completed image over the viewing interval. A slow frame leaves the previous image visible. Raw and signed use the same presentation clock. MSE uses signed-linear RGB and an independent 512-SPP full-raster reference. Regional excursions below use the corrected 8,192-SPP mean.

| Quantity | Canonical | Unit delta | Paired change [approx. 95% interval] |
|---|---:|---:|---:|
| Completed submissions | 58 | 56.75 | -1.25 [-1.637, -0.863] |
| Raw full-frame MSE | 1.2825 | 1.23 | -0.052513 [-0.19216, 0.087138] |
| Signed full-frame MSE | 0.8587 | 0.81907 | -0.039628 [-0.25983, 0.18057] |
| Raw roof time above 2× (s) | 0 | 0.65904 | 0.65904 [-0.50014, 1.8182] |
| Signed roof time above 2× (s) | 0 | 0 | 0 [0, 0] |
| Signed positive regional roof excess | 8.7066e-05 | 9.5096e-05 | 8.0301e-06 [-0.00024424, 0.0002603] |
| Signed stone time above 2× (s) | 0 | 0 | 0 [0, 0] |
| Signed lantern MSE | 84.067 | 85.23 | 1.1628 [0.50826, 1.8173] |
| Signed pool MSE | 15.383 | 15.483 | 0.099964 [0.054894, 0.14503] |

Intervals above are paired Student-t intervals over eight independent seed sessions. The reference is held fixed. A zero interval means neither arm exceeded the threshold in the observed window. Eight sessions leave unobserved rare events possible.

The MSE values above average the image visible throughout the full 20-second
window. Contrast at the final visible image is a separate endpoint; it is not
the time average of contrast or the contrast at a common submission count.

At that deadline, canonical had completed 58 measured submissions for every
seed; unit delta had completed 57 for six seeds and 56 for two. Including the
eight warm-ups, the final visible source indices were 65, 64 and 63 respectively
(zero-based). Each endpoint was recovered once with its original frozen research
binary, seed, settings and reference identity. The original measured clocks
selected the source indices; recovery timings did not select new endpoints.
All 16 recoveries matched the saved raw and signed pool means at every original
submission, and the endpoint pool RGB MSE differences were zero. These regional
metric checks do not establish pixel identity with the original images or
invariance across independently built acceleration structures.

| Signed pool band at 20 s | Canonical gain [interval] | Unit delta gain [interval] | Paired gain change [interval] |
|---|---:|---:|---:|
| Fine | 0.9260 [0.8076, 1.0444] | 0.9257 [0.8021, 1.0493] | -0.00032 [-0.00635, +0.00571] |
| Medium | 0.9339 [0.8435, 1.0244] | 0.9335 [0.8397, 1.0273] | -0.00046 [-0.00469, +0.00376] |

These gains use signed linear luminance in the same pool crop and fine/medium
difference-of-Gaussian bands as the fixed-submission diagnostic below. Signal
power uses cross-products of the eight independent 1,024-SPP reference batches,
not their noisy self-products. Approximate 95% joint intervals combine separate
leave-one-seed and leave-one-reference-batch variance estimates with a Student-t
factor for seven degrees of freedom. Paired changes retain the common seed and
reference batches. The intervals are conditional on the original presentation
clocks; recovery adds no independent timing repetitions. Neither band's arm
interval lies entirely inside the predeclared [0.90, 1.10] acceptance range.
The paired differences span zero and do not establish a contrast improvement.

As a separate fixed-submission diagnostic, pool contrast was measured at the
common 96th submission. The reference signal power uses only cross-products of
independent batches. Approximate intervals below include seed and reference-batch
variation using separate leave-one-out estimates. A gain of 1 means the measured
image retains the reference-aligned spatial contrast in that band.

| Signed pool band | Canonical gain [interval] | Unit delta gain [interval] | Paired gain change [interval] |
|---|---:|---:|---:|
| Fine | 0.937 [0.862, 1.012] | 0.937 [0.861, 1.012] | -0.00039 [-0.00094, +0.00016] |
| Medium | 0.967 [0.908, 1.027] | 0.967 [0.907, 1.027] | -0.00018 [-0.00088, +0.00051] |

Neither signed arm crossed the roof threshold during the eight held-out viewing intervals. The whole-frame MSE difference is uncertain, and both lantern and pool MSE increased. The fine-ripple contrast interval extends below the 0.90 acceptance bound. These results support keeping the experiment opt-in. These held-out tests cover Pavilion night and a static camera. Cornell, Prism, Pavilion day and motion have not been qualified under the alternate discovery law.
