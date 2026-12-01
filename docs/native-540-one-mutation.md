# One-mutation Enhanced Area replay at native 540p

The target workload traces one fresh four-wavelength visible-hero path and attempts
one spectral-refresh mutation per pixel. Full temporal and spatial reuse use one
shared reciprocal map, suffix caching and a fixed history cap of 20. Both input
and output measure 960×540. The target is 50 ms at p95 on Cornell and Prism and
100 ms on each Pavilion scene, including reconstruction.

The combined execution changes reduced Cornell's motion-sequence mean
from 165.7 to 155.7 ms and Prism's from 227.0 to 223.1 ms.
Pavilion's translation frames saved 18 ms by day and night. Across the
entire sequence, the mean change was about 1 ms or less on Pavilion.
All four combined p95 values exceeded the targets. The [paired timings](#combined-public-implementation)
and [viewer measurements](#viewer-presentation) distinguish the effect on
ordinary frames from the change in slow frames.

## Merged renderer baseline

On Apple M4 Max, macOS 26.6 (25G5065a), source `d17920a`, the following are
mean completed-frame wall milliseconds. The short static comparison uses seed
90111, four warm-up frames and eight measured frames per arm. Each arm runs in
its own process with native Metal triangle and instance acceleration structures.

| Scene | Independent raw | Independent + MetalFX | Enhanced 0 + MetalFX | Enhanced 1 raw | Enhanced 1 + signed | Enhanced 1 + MetalFX |
|---|---:|---:|---:|---:|---:|---:|
| Cornell | 29.5 | 33.2 | 110.6 | 148.2 | 155.1 | 148.4 |
| Prism | 31.5 | 35.7 | 140.6 | 197.1 | 206.9 | 202.7 |
| Pavilion day | 84.8 | 88.4 | 221.5 | 310.8 | 315.6 | 313.3 |
| Pavilion night | 91.7 | 90.8 | 223.3 | 311.9 | 320.1 | 315.3 |

Separately instrumented raw frames use four measured frames after four warm-ups.
The numbers below are mean GPU pass milliseconds. Command boundaries include
bookkeeping. Every one-mutation submission attempted 518,400 transitions.

| Scene | Independent | Enhanced fresh | Mutation | Spatial and cached temporal | Finalize |
|---|---:|---:|---:|---:|---:|
| Cornell | 28.5 | 67.2 | 42.9 | 35.4 | 2.3 |
| Prism | 29.9 | 73.3 | 62.6 | 58.9 | 2.6 |
| Pavilion day | 88.3 | 122.4 | 92.7 | 82.9 | 2.8 |
| Pavilion night | 89.6 | 125.4 | 91.5 | 83.0 | 2.6 |

On Prism, fresh discovery executed 1.275 million path steps per frame against
1.291 million in independent PT. The different work inside each step matters
more here than bounce count. Even eliminating the mutation pass would leave
fresh discovery alone over budget on all four scenes. Conversely, mutation
plus spatial reuse already cost 78.3, 121.5, 175.6 and 174.5 GPU ms
respectively. Those two passes exceed the entire per-scene budget even if
fresh shading were free. Both sides need a different cost structure.

## Execution experiments

- [Specialized shading](enhanced-shade-roles.md) compiles fresh discovery and
  imported contributions independently. Each variant keeps the stored path
  state, draw sequence and actual dispatch width.
- [Exact pinhole reuse](exact-mutation-reuse.md) retains the proposed lens
  coordinates and reuses the current evaluation only when the camera and chart
  make it identical. Finite apertures take the ordinary evaluation.
- [Primary-hit reuse](primary-hit-reuse.md) compares the complete ray, owner
  and frame serial before reusing a native hit on eligible opaque geometry.
  Spectral shading and subsequent traversal still run. The scene certificate
  excludes both Pavilion scenes.
- [Import diagnostics](spatial-import-dispatch.md) partition each replay pass
  into structural nulls, generic paths, owned endpoints and interior charts.
  A source endpoint still needs a correct target-side prefix and visibility.
  The counters distinguish actual suffix hits from a path carrying the chart tag.

A 96×54 Prism Metal capture linked each compiled shader to its actual command
bindings. The compiled fresh shader reduced static spills by 496 bytes and the
import shader by 64 bytes. Both retained the unified shader's temporary register
count. The byte counts describe the compiled program. Measuring memory traffic
requires runtime counters.

| Compiled shader | Static spilled bytes | Temporary registers | Uniform registers | Static instructions | Captured bindings |
|---|---:|---:|---:|---:|---:|
| Unified | 8,720 | 96 | 256 | 516,321 | 56 |
| Fresh | 8,224 | 96 | 256 | 464,257 | 24 |
| Import | 8,656 | 96 | 256 | 490,323 | 32 |

The Pavilion night scene enabled the leaf-texture specialization in the actual
production pipeline. Exporting its three selected pipeline descriptors confirmed
that only the shading role differed. A geometry-free attempt to obtain the
compiler statistics for those exact descriptors reached its 240-second cutoff
before Metal finalized the capture. It peaked at 566 MiB process-group resident
memory under normal system memory pressure. The Prism resource counts above
apply only to Prism. The Pavilion pass and wall times use actual rendered frames.

### Direct-light visibility

A diagnostic compared four fresh-frame modes on one acceleration structure.
It recorded every issued shadow segment, then either replayed its saved
visibility or queried the same segment and checked the saved answer. All
modes matched raw XYZ, samples, coverage and selected records. A deliberately
corrupted receipt failed. The 320×180 raster preserved the 960×540 camera
and lens convention. Each mean uses 12 paired frames after four warm-ups.

| Scene | Fresh frame, ordinary | Shadow segments/frame | Visible | Native query and check minus receipt replay | Ordinary minus replay |
|---|---:|---:|---:|---:|---:|
| Prism | 11.205 ms | 28,730 | 94.3% | 0.269 ms [0.100, 0.439] | −0.191 ms |
| Pavilion night | 18.711 ms | 45,228 | 11.4% | 0.969 ms [0.752, 1.185] | 0.710 ms |

Brackets give descriptive paired 95% intervals. The diagnostic control itself
cost time. These differences measure the tested whole-frame substitutions
at 320×180. The result depends on raster size and ray distribution. Replaying
a saved answer requires the identical shadow segment. The measured magnitude gives
fresh reservoir bookkeeping and repeated prefix shading priority over deferred
shadow tests. A separate finite-model oracle for delayed visibility preserves
the identity of a selected occluded candidate and its positive selection
weight, including when it becomes visible after a shift.

## Pavilion night reconstruction

On a 224-frame stationary sequence, the B roof region's independent 512-SPP
reference had mean luminance 0.0051403. The selected lineage responsible for
the largest green excess originated in pixel (728,77) at zero-based frame 82.
Raw regional mean luminance remained above twice its reference for frames
82–125. All four signed reconstructions used five spatial iterations and the
same raw sequence and guides as the native MetalFX comparison.

| Output | Frames above twice the roof reference | Last frame above threshold |
|---|---:|---:|
| Raw | 44 | 125 |
| Signed history 1 | 42 | 123 |
| Signed history 8 | 51 | 132 |
| Signed history 16 | 62 | 144 |
| Signed history 64 | 75 | 166 |
| Native MetalFX | 0 | — |

A trial that reduced signed history in response to disagreement between fast
and slow luminance estimates moved the last crossing to frame 158. It also
increased the count to 76 and the 224-frame mean positive per-pixel luminance excess
from 0.00449 to 0.00641. It failed the duration and brightness criteria.

The result for detail went the other way. At frame 224, against an 8,192-SPP
independent pool crop, signed history 64 retained 0.909 of reference-aligned
fine ripple contrast and 1.039 of medium contrast. Native MetalFX retained
0.063 and 0.229. Contrast uses luminance difference-of-Gaussians bands
(0.6,1.3) and (1.3,2.5) pixels. Cross-products between independent reference
batches estimate signal power. This single sequence identifies the competing
errors. Noise in a single frame can change the measured contrast.

The 8,192-SPP crop references use eight independent batches each. Cropping
a screen window preserved lens rays but changed the renderer's minimum
texture differential. A reference-only run restored the 960×540 differential
floor and verified all six bound float words on the GPU on each of the 24,576
submissions across roof, stone and pool. The corrected roof mean was
0.0055513 (batch SE 0.0005333). Raw and signed history 64 exceeded twice
this mean for 42 and 64 frames respectively. Stone mean was 0.0134980
(SE 0.0013137), versus 0.0325037 (SE 0.0223043) at 512 SPP.
Neither raw nor signed regional stone means exceeded twice the corrected
value in the 224-frame sequence. On the pool, the crop correction changed
the fine signed gain from 0.9114 to 0.9093. Reference uncertainty still
matters when testing a 10% contrast bound.

### Where the roof highlight entered the estimator

The largest excess in the roof patch traces back to a fresh path at pixel
(728,77), frame 82. It traversed a diffuse surface, a mirror and both sides
of a dielectric before reaching area emitter 0. The four active wavelengths
were 498.02, 562.81, 641.81 and 406.90 nm. The delta predecessor gave the
emitter hit unit ordinary MIS weight. Replaying on the same acceleration
structure reproduced the fresh tuple and raw image exactly. Independently
projecting the recorded spectral product to XYZ agreed within 5.1e-8 relative. At this pixel the independent 8,192-SPP mean green was 0.003938 (batch standard error 0.000053), while the traced raw peak reached 95.6265.

The three fresh discovery gates survived with joint probability 0.18443.
The recorded selected target was 218.8531. Dividing by its discovery
probability gives 1186.6602, consistent with the published fresh normalizer
1186.66016. This identifies a rare, large *valid* finite-path contribution
before either spatial or temporal reuse. A signed-channel clamp or a
smaller history cap would address a different mechanism.

Over 224 frames, the pixel with the largest positive green error in each
region could change. On the roof, the same ancestor supplied that peak for
75 consecutive frames. On the stone, the longest consecutive run was 17
frames, and 35 distinct ancestors supplied the peak across the sequence.
The lag-one correlations of raw regional mean luminance were 0.921 and 0.901
respectively. The earlier fixed-pixel 104-frame stone trace used a different
raster and workload. The two experiments tracked different populations.

## Compact state between imported path events

A separate experimental build kept the 292-byte backing allocation and
persisted 128 bytes for certified generic and owned-endpoint replay states.
It reconstructed the other 164 bytes at the next event. The 128 bytes include
the rolling first-pivot information needed to detect when a donor's generic
chart becomes invalid at its target. Requests that could capture a suffix
or use an interior chart retained the full state.

The correctness test moved the camera between a smooth-conductor cavity and
a diffuse cavity inside one immutable scene. It generated 45 positive
future-endpoint winners and exercised 45 target-side rejections in each of
two replay modes. All 48 submissions matched raw pixels, selected records,
history, suffixes and accounting. A diagnostic warm Prism frame used the
narrow representation in 948,560 of 962,497 spatial events and zero of
984,530 mutation events. On Pavilion night, it covered 550,771 of 550,973
spatial events and zero of 596,116 mutation events. Both scenes required
full state for the proposals that could capture a suffix. These are logical
records. Hardware memory transactions depend on the generated code and cache.

The shorter representation increased completed native MetalFX frame time
on both scenes in a single pair of uninstrumented runs (four warm-ups and
eight measured frames per arm). Prism went from 197.38 to 201.01 ms and
Pavilion night from 309.52 to 313.94 ms. Sample and mutation accounting, aggregate mutation-acceptance counts,
suffix activity and command counts agreed in every paired submission. This prototype stays out of the public
renderer.

## Sustained completed-frame timing

Three seeds (10391–10393) each supplied eight warm-ups and 96 measured frames per scene, denoiser and camera workload. Each cell reports mean ms / nearest-rank p95 ms / FPS. FPS is 1,000 divided by the mean. The stationary and motion distributions each contain 288 frames per cell. Motion used 24 frames each of initial hold, translation, final hold, and a cut followed by a hold. Every submission completed 518,400 fresh paths and 518,400 mutation attempts. Startup is excluded.

| Scene | MetalFX static | MetalFX motion | Signed static | Signed motion |
|---|---:|---:|---:|---:|
| Cornell | 150.1 / 153.1 / 6.66 | 165.3 / 217.4 / 6.05 | 155.5 / 158.6 / 6.43 | 171.4 / 223.8 / 5.83 |
| Prism | 200.5 / 203.7 / 4.99 | 227.9 / 315.8 / 4.39 | 205.5 / 208.9 / 4.87 | 233.5 / 322.5 / 4.28 |
| Pavilion day | 322.3 / 330.3 / 3.10 | 348.9 / 451.5 / 2.87 | 324.3 / 331.6 / 3.08 | 351.3 / 454.5 / 2.85 |
| Pavilion night | 321.5 / 332.2 / 3.11 | 347.1 / 448.8 / 2.88 | 324.2 / 333.1 / 3.08 | 349.5 / 450.2 / 2.86 |

![Distribution of completed denoised frame times](images/native-540-one-mutation-distributions.png)

With the stationary camera, the two temporal evaluations per pixel were cached. During translation both needed target-camera evaluation. In the last 24-frame phase the first frame discarded history and subsequent held frames could cache it again. These conditions are visible in the per-frame counter receipts.

## Execution comparisons

Values below are uninstrumented complete-frame wall means in milliseconds. Each pair compares switches within one executable at fixed settings. The exact lens comparison uses null compaction in both arms. Both Pavilion cameras have a finite aperture, so they recorded zero cached lens proposals and measure the cost of enabling the option when it is ineligible. Primary-hit comparisons use two seeds, with four warm and eight timed frames per arm/seed. The other short comparisons use one seed and the same frame counts. Dashes mark scenes outside the opaque first-hit certificate.

| Scene | Exact lens flag off / on | First hit, original off / on | First hit, fewer writes off / on | Null compaction off / on |
|---|---:|---:|---:|---:|
| Cornell | 142.9 / 143.8 | 147.8 / 152.2 | 147.4 / 149.2 | 146.1 / 141.7 |
| Prism | 203.9 / 199.7 | 198.0 / 202.7 | 198.8 / 199.3 | 196.8 / 200.7 |
| Pavilion day | 314.4 / 311.2 | — | — | 309.4 / 312.0 |
| Pavilion night | 317.3 / 321.3 | — | — | 309.9 / 316.1 |

On eligible scenes the first-hit cache reserves 87,091,200 bytes across both frame slots. The reduced-write schedule omits stores after the last possible consumer. A matching ray skips one physical intersection while still evaluating spectral response and all later transport. On seed 90111 the strict cache saved 16,162 of 324,012 eligible queries per Prism frame and 9,322 of 182,039 on Cornell. Restricting writes cut captures from 1,538,989 to 518,400 on Prism and from 1,091,356 to 518,400 on Cornell. The saved intersections persisted in both versions.

| Scene | Unified shade | Split roles | Split limit 32 | Split limit 64 | Split limit 128 | Skip zero, off / on |
|---|---:|---:|---:|---:|---:|---:|
| Prism | 197.0 | 196.7 | 197.9 | 196.6 | 196.1 | 197.9 / 200.9 |
| Pavilion night | 306.8 | 303.7 | 305.9 | 303.9 | 308.1 | 310.5 / 306.4 |

The actual shader dispatch width remained 32. The separate zero-slot trial skips exact positive-zero fresh reservoir updates. Whole-frame measurements include native MetalFX. The sustained measurements below use three seeds and longer sequences.

## What spatial reuse actually imported

Counts are means from the instrumented canonical arm after warm-up. A structural null can avoid transport. An owned light endpoint still needs target prefix shading and visibility. A qualifying interior record can use the suffix tape only when its additional checks succeed.

| Scene | Null | Generic | Owned endpoint | Interior | Suffix hits/frame | Misses/frame |
|---|---:|---:|---:|---:|---:|---:|
| Cornell | 44.057% | 0.436% | 42.757% | 12.749% | 55350.5 | 2546.5 |
| Prism | 0.010% | 42.712% | 56.062% | 1.216% | 5890.5 | 0.0 |
| Pavilion day | 10.745% | 59.362% | 29.844% | 0.049% | 59.5 | 29.0 |
| Pavilion night | 8.901% | 65.473% | 25.590% | 0.036% | 47.8 | 7.0 |

### Combined public implementation

The combined arm enables role-specific shading and exact lens reuse, which also enables pair compaction. The control uses the same Release executable with all three switches off. Both arms use one fresh path, one mutation and native MetalFX, with four warm-ups and eight measured native frames, seed 10392. The opaque first-hit cache stays off.

| Scene | Default, ms | Combined, ms | Combined / default |
|---|---:|---:|---:|
| Cornell | 146.1 | 138.3 | 0.947 |
| Prism | 196.6 | 194.9 | 0.991 |
| Pavilion day | 308.7 | 307.9 | 0.997 |
| Pavilion night | 310.1 | 311.1 | 1.003 |

Each combined configuration also ran on the same public build over the hold, translation, hold and cut sequence. Baseline and candidate alternated first position by scene and seed. Each comparison contains three independent timing seeds and 288 measured frames per arm. The last column gives the range of within-seed changes in mean frame time, candidate minus control. A negative value favors the experiment.

| Scene | Control mean / p95 / FPS | Combined mean / p95 / FPS | Translation means, ms | Paired mean change, ms |
|---|---:|---:|---:|---:|
| Cornell | 165.7 / 217.5 / 6.04 | 155.7 / 200.9 / 6.42 | 216.3 / 200.2 | -10.3 to -9.7 |
| Prism | 227.0 / 314.8 / 4.40 | 223.1 / 307.5 / 4.48 | 312.7 / 305.7 | -4.1 to -3.8 |
| Pavilion day | 347.1 / 449.0 / 2.88 | 346.0 / 432.2 / 2.89 | 443.9 / 426.1 | -1.5 to -0.8 |
| Pavilion night | 345.4 / 444.4 / 2.90 | 345.5 / 423.7 / 2.89 | 439.4 / 421.0 | -1.2 to +1.3 |

The startup ranges combine the short stationary launch and all three motion launches per arm. They include loading the scene and creating the session, in seconds, before the warm-ups. The Metal compiler cache was left under OS control. Reconstruction creation occurred during the first warm-up.

| Scene | Control startup range, s | Combined startup range, s |
|---|---:|---:|
| Cornell | 0.71–18.94 | 1.11–14.00 |
| Prism | 0.76–19.07 | 0.71–33.26 |
| Pavilion day | 16.21–117.08 | 16.07–209.27 |
| Pavilion night | 16.72–116.26 | 16.07–200.82 |

### Work inside the fresh and replay passes

These paired means are GPU milliseconds per pass from separate instrumented runs, four measured frames after four warm-ups. The order within each cell is control / experiment. The first-hit experiment in this table uses the original write schedule. Compilation limits and diagnostic runs were excluded from the sustained frame-time distributions.

| Scene | Experiment | Fresh | Mutation | Spatial |
|---|---:|---:|---:|---:|
| Prism | Shading roles | 72.4 / 70.1 | 60.8 / 60.4 | 56.9 / 57.1 |
| Pavilion night | Shading roles | 124.6 / 123.0 | 90.3 / 89.8 | 82.5 / 81.6 |
| Prism | Exact lens reuse | 72.9 / 74.4 | 61.5 / 59.3 | 58.5 / 59.9 |
| Pavilion night | Exact lens reuse | 128.7 / 128.4 | 90.2 / 90.1 | 80.9 / 81.3 |
| Cornell | Opaque first hit | 63.6 / 64.2 | 41.3 / 42.3 | 34.6 / 35.0 |
| Prism | Opaque first hit | 71.5 / 73.2 | 60.2 / 61.5 | 56.5 / 57.5 |

### Viewer presentation

For native MetalFX, four startup submissions preceded 20 measured submissions per scene. Metal drawable presentation callbacks verified that each measured sample reached the display. Each row summarizes the 19 intervals between its measured presentations.

| Scene | Distinct displayed / submitted | Mean display interval, ms | p95 display interval, ms |
|---|---:|---:|---:|
| Cornell | 20 / 20 | 149.1 | 158.3 |
| Prism | 20 / 20 | 200.0 | 208.3 |
| Pavilion day | 20 / 20 | 318.4 | 333.3 |
| Pavilion night | 20 / 20 | 317.5 | 333.3 |

The combined execution flags were also exercised through the interactive viewer. Each raw frame passed the viewer’s configuration check before reconstruction. The compact admission and mutation-cache counters were read back from the frame. Finite-lens Pavilion recorded zero cached lens proposals.

| Scene | Combined distinct / submitted | Mean display interval, ms | p95 display interval, ms |
|---|---:|---:|---:|
| Cornell | 20 / 20 | 142.1 | 150.0 |
| Prism | 20 / 20 | 196.5 | 200.0 |
| Pavilion day | 20 / 20 | 321.1 | 333.3 |
| Pavilion night | 20 / 20 | 323.7 | 333.3 |

## Engineering decision

The fresh pass costs 67–125 GPU ms in the baseline. Its shadow visibility
queries accounted for a small fraction of the matched diagnostic workloads
on Prism and Pavilion night. The first next experiment should account separately
for shading the physical path, selecting fresh reservoir contributions, and
moving state between bounces. Use matched rays and the same native acceleration
structure. Require exact raw XYZ, selected contribution and density, acceptance,
and history before interpreting complete-frame speed. For the next replay prototype,
retain the two geometric neighbors of an eligible diffuse reconnection point
and measure how often they reconstruct a reversible local move. The existing reservoir lacks the successor information needed to
evaluate the reverse proposal. The paper’s reported
15.53 ms at 1080p used an RTX 5880 Ada and a different workload. Our extra
Area, spectral and mutation costs need direct measurement.

The [local-mutation balance study](https://github.com/rlefko/rypath/pull/91)
checks the mixture law on a finite model. Implementing its geometric move
requires storing enough information to reproduce the successor and reverse
proposal density on the target surface. The [mirror and glass discovery
study](https://github.com/rlefko/rypath/pull/93) measures an alternate
sampling law across eight held-out Pavilion night seeds. On the original
roof sequence it reduced signed threshold exceedances from 64 frames to
zero. Under the independent 20-second comparisons, both signed arms spent
zero seconds above the threshold. Lantern and pool errors increased under
the trial. At the deadline, fine ripple gain was 0.926 in both arms. The
approximate intervals included values below 0.90. Canonical discovery,
fixed history cap 20 and the existing spectral-refresh transition remain the
production settings.

## Reproduction

Set `scene` to the physical PBRT scene and `report` to an unused JSON path. Use
`--resource-profile large` for the Pavilion inputs. This example reproduces the
short complete-frame MetalFX arm. Add `--profile-stages` in a separate run to
measure work. Diagnostics change execution cost. The reported visual error uses
signed linear RGB before exposure or display conversion.

```sh
build/release/rypath-frame-benchmark --scene "$scene" --width 960 --height 540 \
  --seed 90111 --material-seed 0 --execution wavefront \
  --intersections native --resource-profile standard --shadow-traversal query \
  --as-build default --spectral-transport hero --hero-wavelengths visible \
  --target-scale 1 --capacity 131072 --quantum 8 \
  --group-width 32 --packet-layout packed --packet-events 1 \
  --estimator area-replay --area-path-domain enhanced --area-contribution-replay prefix \
  --area-output conditional-mean --area-mutation-policy spectral-refresh --area-stencil paired-gaussian16 \
  --area-suffix-cache on --area-pair-compaction off --area-temporal-cache on \
  --area-temporal-reprojection off --area-spatial-mode stochastic-shared --area-history-cap 20 \
  --diffuse-events generic --area-history-cap-policy fixed --coating-proposal hero-only \
  --film-jitter independent --texture-graphs auto --output "$report" \
  --frames 8 --warmup 4 --mutations 1 \
  --reconstruction metalfx --guide-cache on --output-width 960 \
  --output-height 540
```

[ReSTIR PT Enhanced](https://research.nvidia.com/labs/rtr/publication/lin2026restirptenhanced/) ·
[Area ReSTIR](https://research.nvidia.com/labs/rtr/publication/zhang2024area/) ·
[Mutations and weighted reservoirs](https://arxiv.org/abs/2211.00166) ·
[Apple GPU shader profiling](https://developer.apple.com/videos/play/tech-talks/111373/)
