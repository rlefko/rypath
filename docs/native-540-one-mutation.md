# One-mutation Enhanced Area replay at native 540p

The target workload traces one fresh four-wavelength visible-hero path and attempts
one spectral-refresh mutation per pixel. Full temporal and spatial reuse use one
shared reciprocal map, suffix caching and a fixed history cap of 20. Both input
and output measure 960×540. The target is 50 ms at p95 on Cornell and Prism and
100 ms on each Pavilion scene, including reconstruction.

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
fresh discovery alone over budget on all four scenes.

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
count. These compiler fields do not measure dynamic memory traffic.

| Compiled shader | Static spilled bytes | Temporary registers | Uniform registers | Static instructions | Captured bindings |
|---|---:|---:|---:|---:|---:|
| Unified | 8,720 | 96 | 256 | 516,321 | 56 |
| Fresh | 8,224 | 96 | 256 | 464,257 | 24 |
| Import | 8,656 | 96 | 256 | 490,323 | 32 |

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
independent pool crop, signed history 64 retained 0.911 of reference-aligned
fine ripple contrast and 1.038 of medium contrast. Native MetalFX retained
0.063 and 0.229. Contrast uses luminance difference-of-Gaussians bands
(0.6,1.3) and (1.3,2.5) pixels. Cross-products between independent reference
batches estimate signal power. This single sequence identifies the competing
errors; noise in a single frame can change the measured contrast.

## Reproduction

Set `scene` to the physical PBRT scene and `report` to an unused JSON path. Use
`--resource-profile large` for the Pavilion inputs. This example reproduces the
short complete-frame MetalFX arm. Add `--profile-stages` in a separate run to
measure work; diagnostics change execution cost. The reported visual error uses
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
