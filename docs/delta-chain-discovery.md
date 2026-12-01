# Delta Chain Discovery Experiment

`--area-discovery delta-unit` explicitly changes fresh Enhanced Area sampling.
The native viewer accepts the same option and records the selected policy and law in its measurement file and EXR captures.
It can perform more fresh transport work and changes individual sample values.
`canonical` remains the default in frame sessions, the frame benchmark and pipeline
qualification. This experiment changes no BSDF, physical throughput, canonical
path coordinates or independent PT reference. It makes no quality or speed claim.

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
three mutations, and three consecutive frames in an all-diffuse cavity. It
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

GPU checks use Metal API validation and the shared exclusive GPU lock. Retain
source/binary hashes and per-test output with each measured receipt. Broader
transmissive-scene quality and performance measurements remain separate work.
