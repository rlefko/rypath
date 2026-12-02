# Profiling Enhanced replay by path class

An imported sample with an owned light endpoint can still require several
material evaluations and a visibility query. The opt-in benchmark and viewer switch
`--route-replay-classes on` measures this work separately on native Metal.

The full Enhanced wavefront engine retains one fresh visible-hero path per
pixel and its existing mutation law. A persistent slot receives a class when
its owner is initialized. On each imported shading round, the engine partitions
live slots into three compact queues and dispatches a shader for each class.
A generic record still searches for an earlier eligible reconnection vertex.
An endpoint record still reevaluates its recipient prefix and visibility. An
interior record uses the existing suffix-cache eligibility checks.

The benchmark accepts this switch with full, unsplit Enhanced reuse and packed
one-event wavefront execution. Routing enables exact-null admission and
separates the fresh and imported shaders. Set `--area-pair-compaction on` and
`--enhanced-shade-roles on` in the control as well. The three class counts must
sum to the current queue size before any indirect shader dispatch. At a
capacity of 131,072 slots the dispatch buffer grows by 2,097,200 bytes.
Stage profiling reports generic, endpoint and interior times separately for
mutation, temporal replay and spatial replay. A temporal pass served entirely
from cache has no temporal shading dispatch.

## M4 Max baseline

These are native 960×540 input and output, one fresh path per pixel and a static
camera. On merged revision `226ab6f`, each uninstrumented arm had four warm-up
and eight timed frames with seed 90111. Full Enhanced used one spectral-refresh
mutation, one shared spatial map, selected-prefix replay and a fixed history
cap of 20. The table gives mean completed-frame wall milliseconds. The GPU
fresh, mutation and spatial columns came from separate four-frame profiled raw
runs and include their wavefront scheduling.

| Scene | Independent PT raw | Independent + MetalFX | Enhanced + MetalFX | Fresh GPU | Mutation GPU | Spatial GPU |
|---|---:|---:|---:|---:|---:|---:|
| Cornell | 29.30 | 32.58 | 146.94 | 62.82 | 40.80 | 34.04 |
| Prism | 31.04 | 34.18 | 198.44 | 72.31 | 60.59 | 57.67 |
| Pavilion day | 85.09 | 87.40 | 306.39 | 121.50 | 92.25 | 82.62 |
| Pavilion night | 90.56 | 89.45 | 311.71 | 124.48 | 90.32 | 82.77 |

The native Pavilion night run built 123 bottom-level structures and one
top-level structure, retaining 808,712,640 bytes. The build occurred during
startup. Its shadow traversal request used the native query path.
The night PT and PT + MetalFX arms use separate short runs. Measuring the
incremental cost of reconstruction requires paired timings. Across all four
scenes the fresh Enhanced stage by itself exceeds the target of 50 ms on
Cornell and Prism or 100 ms on Pavilion.

Small native frame captures with routing disabled reported 8,656 spilled bytes
for the Prism packed shading kernel and 14,192 for Pavilion night. Both listed
96 temporary registers. These are compiler allocations. The observed device
counter set exposed only timestamps. Dynamic spill traffic, achieved
occupancy and ray-tracing-unit utilization require additional runtime counters.
The two captures used different host build identities. Each figure describes
its own captured shader. Apple's guidance describes the distinction between
pipeline statistics and runtime GPU measurements. [Apple GPU profiling guidance](https://developer.apple.com/videos/play/tech-talks/111374/)

Lin, Kettunen and Wyman measured 1920×1080 on an RTX 5880 Ada. Their Table 1
averages Veach Ajar, Carousel, Opera House and Bathroom. Its all-improvements row totals
15.53 ms, including 6.77 ms for initial sampling, 3.20 ms for temporal reuse,
3.73 ms for spatial reuse and 1.83 ms for other work. The timed configuration
uses three spatial pairings and includes duplication-based history weighting.
The table has no MCMC pass. Comparing those pass budgets with our
fresh, spatial and mutation measurements identifies the gap without assuming a
fixed ratio between GPUs. [ReSTIR PT Enhanced, Table 1](https://research.nvidia.com/labs/rtr/publication/lin2026restirptenhanced/lin2026restirptenhanced.pdf)

## Correctness checks

`metal.hero_replay_routes` compares raw pixels and owned reservoir history
with the same scene acceleration structure. It exercises full and prefix replay
on a cavity and a dispersive scene, with cold and warm history, and checks
mutation decisions and suffix-cache accounting. The benchmark also checks
complete sample accounting and requested versus effective routing for each
frame. Image-error comparisons for changes to the sampling distribution
require independent seeds and a separate reference.

The shared-scene test exercised 2,118 generic, 136 endpoint and 162 interior
imports across the fixtures. All four scene/replay combinations preserved the
raw image, reservoir records and mutation decisions. The queue reset test
overwrites the class buffer with nonzero bytes, resets it on the GPU and
checks the counts, all three indirect dimensions and the untouched live queue.

## Class measurements

Both wall columns give mean completed-frame milliseconds with native MetalFX.
The control enables exact-null admission and separate shader roles. The routed
arm adds class queues. Each arm had four warm-ups and eight measured frames
with seed 90111. Order alternated by scene. The two right columns give mean GPU
shading milliseconds from separate four-frame raw profiles, in generic (G),
owned endpoint (E), interior reconnection (I) order.

| Scene | Control wall | Routed wall | Mutation G / E / I | Spatial G / E / I |
|---|---:|---:|---:|---:|
| Cornell | 139.26 | 148.40 | 1.75 / 19.25 / 16.44 | 1.66 / 19.13 / 9.91 |
| Prism | 197.41 | 211.83 | 31.34 / 24.08 / 5.42 | 30.05 / 24.38 / 4.71 |
| Pavilion day | 307.94 | 348.86 | 55.45 / 34.46 / 11.40 | 51.19 / 32.85 / 10.22 |
| Pavilion night | 320.03 | 361.00 | 72.24 / 27.98 / 8.79 | 63.49 / 27.23 / 7.91 |

On Pavilion night, spatial replay averaged 339,413 generic imports, 132,657
owned endpoints and 187 interior imports per frame. Shading the generic queue
took 63.49 ms. Even the sparse interior queue took 7.91 ms across its dispatches.
The same split increased completed-frame time on every scene. The switch is
useful for measuring where paths spend time and stays off by default.

On Cornell, roughly 222,000 mutation imports per frame had an owned light endpoint,
compared with 2,263 generic and 66,093 interior imports. The respective
endpoint, generic and interior shader times were 19.25, 1.75 and 16.44 ms.
On Prism, the 221,421 generic imports cost 31.34 ms while the 290,624
endpoint imports cost 24.08 ms. Optimizing only the arithmetic that combines
the final reservoir weights leaves this replay work in place. These are
instrumented shader intervals on a routed frame. Switching on classification
also changes the dispatch workload, so use paired completed frames to evaluate
an execution speedup.

To repeat the comparison, use the same scene, release build, seed and native
resolution for both arms. Start with the full Enhanced one-mutation settings
in [the native 540p protocol](native-540-one-mutation.md). Enable
`--enhanced-shade-roles on --area-pair-compaction on` in both arms, and toggle
`--route-replay-classes off|on`. Time with `--profile-stages off`. In a separate
raw run, enable `--profile-stages on` and inspect each completed frame's
`gpu_stages.stages` and `path_work.passes[].imports`. The uninstrumented
benchmark's `pipeline_cpu_wall_seconds` includes native reconstruction.
