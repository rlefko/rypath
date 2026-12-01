# Leaf Texture Graph Execution

Frame sessions select a leaf entry without the composite-interpreter stack only
after a conservative proof over every uploaded node, including dormant nodes. The graph
must be nonempty, every kind must be a known leaf, and every type must be scalar
or spectrum. Empty graphs, any composite or unknown node, and unsupported routes
retain the original general evaluator. Missing optional shader capability also
retains the generic evaluator, including compatible older libraries.

`--texture-graphs generic` or `FrameConfig::force_generic_texture_graphs` retains
the general evaluator as a reproducible control; `auto` is the default. Reports
identify `requested_texture_graphs` (`auto`/`generic`),
`effective_texture_graphs` (`leaf`/`generic`), and each frame's actual
`leaf_texture_graphs` boolean. This execution choice changes neither physical
source identity nor sampling identity.

The initial automatic coverage is native packed one-event hero wavefront
independent PT and zero- or one-mutation Enhanced Area replay. Independent film sampling
and the generic event entry are required. Other layouts, event counts, diffuse
event specialization, coherent film, compensated intersections, other Area
variants and two/four Enhanced mutations retain the generic graph evaluator.
Both existing hero-only and shared-diffuse coating policies are preserved. Raw
megakernel/offline and reconstruction graph consumers retain their original
entry; automatic coverage describes the frame transport PSOs, not every renderer.

The leaf entry calls the same existing leaf arithmetic, image filtering,
mapping and spectral reconstruction. It preserves root/type/wavelength guards
and publishes its temporary output only on success, matching the interpreter's
failure behavior. It consumes no RNG and changes no transport, precision,
queues, replay encodings or persistent GPU state. Camera rebasing changes
mapping data, not the proved kinds/types. The per-session constants are copied
from immutable renderer constants, so contrasting sessions never mutate one
another's PSOs. Resources retain the normal completion lifetime.

The optimization removes the general interpreter's 64-frame stack from the
specialized reachable call graph. [Metal function specialization](https://developer.apple.com/documentation/metal/using-function-specialization-to-build-pipeline-variants?language=objc)
provides the mechanism; a source/AIR stack removal alone does not establish a
runtime speedup. Scalar roughness/bump and alpha calls use the same entry, so the
proof covers them as well as spectral reflectance.

The retained shader control compares full/leaf validity and value bits over
procedural, mapped, image, invalid and boundary cases. Host proof controls cover
dormant composites and unsupported routes. Shared-AS frame controls compare raw
XYZ, selected Enhanced history/owned records and path/cache accounting, including
production EWA images, roughness, bump, stochastic alpha, high 64-bit sample
indices, shared/default coating and suffix-cache controls. Joined-source GPU
receipts are required before publication; CPU passes do not substitute for them.

`metal.frame_leaf_mutations` compares automatic and explicit generic evaluation
on the same AS with one mutation per pixel, including spectral refresh and
automatic policy resolved to legacy. It checks raw XYZ, selected history/owned
records, actual mutation law/attempts/accepts and path/cache accounting for
constant/image leaves, roughness, bump, alpha and both coating policies, plus
empty/composite fallback. Eligible fixtures require a real acceptance. Mutation
changes replay coordinates and wavelengths, while the immutable uploaded
kind/type proof remains valid. This extension preserves shader arithmetic and
the replay law. Its native execution and timing receipts appear below.

A historical isolated M4 Max pilot at source `8c79a89` motivated this port. One GPU
lease ran adjacent off/on/on/off trials at 960×540→1920×1080 native MetalFX,
independent visible-hero PT, seed 61002, material 0, two warmup and three measured
frames each. Completed pipeline wall was 194.140/157.871/158.934/198.814 ms:
pooled 196.477→158.402 ms (-19.379%). Raw GPU intervals were
179.327/148.084/145.264/187.625 ms. Both actual Pavilion scenes separately passed
shared-AS raw bit equality at four sample indices. This is historical evidence
on the isolated source, not a joined Enhanced result, a displayed-FPS claim or
a 50 ms acceptance. Frozen commands, startup measurements and receipts remain at
`.cache/validation/graph-root-leaf-execution-001/adjacent-night-001/`.

## One mutation on Pavilion night

Renderer `6da1561`, based on `0d8b120`, extends eligibility to exactly one
Enhanced mutation. The existing guards exclude empty graphs. Counts two and
four use the generic evaluator. The primary Release runtime relinks this host
guard with the original libraries and unchanged `c6f3d487…` metallib. These
measurements use native 960×540 MetalFX on the M4 Max.
Release test `f6705e6` passes seven fixture pairs (56 frames), including 611
accepted legacy mutations from 612 automatic-policy attempts.

Three balanced seeds (indices 1171–1173) provide three sessions per variant.
Each session has eight warmup and 96 measured frames. The four camera phases
each last 24 measured frames and hold the start camera, translate by 0.15,
hold the end camera and cut back. Timing covers complete raw rendering and
reconstruction CPU wall. Stage profiling and image captures are off.
Each row pools 288 measured frames. Brackets give the full range of the three
session summaries. P95 is descriptive because successive frames share history.

| Mutations / texture graphs | Mean ms [session range] | P95 ms [session range] |
| --- | ---: | ---: |
| 0 / auto | 291.4 [290.9–291.9] | 412.2 [410.0–414.1] |
| 1 / generic | 536.1 [508.6–590.6] | 745.0 [651.1–800.4] |
| 1 / auto | 392.7 [392.6–393.1] | 507.3 [506.8–507.9] |

The primary result includes the slower first generic session. In a separate
reverse-order repeat, seed 1171 measures 508.8/392.8 ms generic/auto. A separate
Pavilion day screen has two sessions of 24 measured frames per variant after
eight warmups and uses the same four camera phases. Its generic/auto mean frame
time is 477.6→379.2 ms.
The 100 ms Pavilion budget remains unmet.

Four fresh sessions per variant (indices 1000–1003) measure the last complete
displayed image within a two-second rendering budget, with no warmup. Reference
RGB is the independent 512-SPP/eight-batch Pavilion-night image. MSE compares
signed linear RGB values. Roof, stone and pool use the registered `A_Roof`,
`E_Stone` and `pool_light_water_counterexample` regions. Construction, readback
and scoring are excluded from the charged budget. First reconstruction
creation is separately reported and excluded.

| Mutations / texture graphs | Completed frames, mean | MetalFX MSE | Roof MSE | Stone MSE | Pool MSE |
| --- | ---: | ---: | ---: | ---: | ---: |
| 0 / auto | 7.00 | 0.18945 | 0.010165 | 1.289687 | 1.21163 |
| 1 / generic | 3.75 | 0.19630 | 0.010167 | 1.289544 | 1.27438 |
| 1 / auto | 5.00 | 0.19296 | 0.010165 | 1.289581 | 1.24008 |

All four seeds have a displayed image at two/four seconds. The 800 ms generic
row covers three seeds after one deadline miss. Highlight repair, motion quality
and rare tails remain unqualified.

Separate `f000893` diagnostics with the same guard compare auto/generic on one
physical AS. Controls cover zero/one mutation, wall/profile modes and seeds
1101/1102. Final raw XYZ, selected history and referenced owned records match at
sample 23. Cache/evaluation/null/mutation counters match on all 24 submissions.
The two wall controls with one mutation measure 468.3→364.6 ms (22.1% less).
The earlier cross-runtime AUTO screen measures 467.0→359.9 ms (22.9%). These
diagnostics use static cameras and the `f000893` runtime.

Retained reproduction inputs live under
`.cache/validation/pavilion-fresh-pair-001/`. The `production/binding.json` file
pins the host/library hashes. The `production/protocol.json` file fixes the seed
order, reference and settings. The `jobs/` and `receipts/` directories retain
complete argv/environment and results. Both seed-index sets map to actual seed
`2^60 + 1 + index`. Use fresh output paths when replaying commands. Standard
Release builds expose `--mutations 1 --texture-graphs auto|generic`. The focused tests
are `render.leaf_texture_proof` and `metal.frame_leaf_mutations`. The latter
includes cold pipeline creation in its 1800-second limit.

### Session memory

At native 960×540 on Pavilion night, two consecutive 400-frame one-mutation
sessions on `4c0c2c5` peaked at 5.400 and 5.413 GiB of sampled Metal resource
allocations. A separate zero-mutation control peaked at 5.400 GiB. Each used
native MetalFX through camera holds, translation and a cut. All three returned
to 38.97 MiB of Metal allocations 500 ms after session destruction. Eight
successive four-frame one-mutation sessions in one process returned to the
same byte count. The last seven retained 1,186–1,210 MiB of process footprint.
These completion-time samples exclude transient compilation peaks.
