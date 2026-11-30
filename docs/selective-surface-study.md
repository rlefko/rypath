# Selective Surface Reuse at Native 540p

The experiment asks whether one ordinary hero-wavelength path per pixel can support useful Area reuse within a 50 ms frame on Cornell and Prism, or 100 ms on Pavilion. Full Enhanced remains an independently selectable control. Each experiment uses native 960 × 540 input and output, one fresh sample, zero mutations, prefix replay, a fixed history cap of 20, one shared reciprocal spatial map and signed temporal reconstruction. The implementation and controls are available in the frame benchmark, qualification tool and interactive viewer.

## Sampling and execution

The ordinary path contributes first-surface next-event estimation and the complementary BSDF-sampled emitter hit to the selected reservoir domain. Its other contributions remain in the residual. Inactive pixels retain the entire ordinary path sum. Every pixel owns precisely one fresh trajectory. The routing decision precedes the current path sample. Compact execution dispatches the two fresh owners through separate programs and retains the same film, wavelength, material and roulette samples as mixed execution.

The optional `surface-pairs` layout keeps the interleaved routing mask and chooses one of three perfect matchings within each translated cell from center-pinhole geometry. Invalid endpoints become singletons. Both orientations of an edge see the same ordered cell. The four reciprocal maps still participate in the proposal probability and confidence calculation. This geometry score is an adaptation for the existing Area reservoir. The Enhanced paper and subsequent compatibility-guided neighbor work motivate the experiment. [ReSTIR PT Enhanced](https://research.nvidia.com/labs/rtr/publication/lin2026restirptenhanced/) · [Compatibility-Guided Neighbor Selection](https://research.nvidia.com/labs/rtr/publication/junkins2026compatibility/junkins2026compatibility.pdf)

## Reproduce the comparison

Start with this command on a release build. Replace the scene path for the other views and use their supported resource profile. Independent PT, full Enhanced and the existing block layout are separate controls. The source benchmark measures completed-frame wall time. The interactive viewer reports distinct source frames from presentation callbacks.

```sh
build/release/rypath-frame-benchmark \
  --scene tests/fixtures/pbrt-render/cornell-box-adapted.pbrt \
  --output /tmp/rypath-selective-cornell.json \
  --width 960 --height 540 --output-width 960 --output-height 540 \
  --seed 90221 --frames 96 --warmup 8 --motion-offset .15 \
  --spectral-transport hero --hero-wavelengths visible --execution wavefront \
  --intersections native --shadow-traversal query --as-build default --capacity 131072 \
  --estimator area-replay --area-path-domain enhanced --area-contribution-replay prefix \
  --area-output conditional-mean --mutations 0 --area-mutation-policy spectral-refresh \
  --area-stencil paired-gaussian16 --area-spatial-mode stochastic-shared \
  --area-history-cap 20 --area-suffix-cache off --area-direct-split on \
  --area-direct-continuation collector --selective-reuse eighth \
  --selective-layout interleaved --selective-execution compact \
  --reconstruction temporal --variance-policy conservative
```

The numerical controls compare exact raw XYZ and ordered reservoir histories between compact and mixed execution on one immutable acceleration structure. A separate check compares the active cold collector tuple against full-coverage collection and the inactive pixels against ordinary PT. Geometry tests verify endpoint involution, incompatible materials, image boundaries and positive donor counts.

Static image qualification uses independent evaluation seed indices 920–927 and eight reference batches totaling 512 SPP. The cold comparison takes the last completed denoised frame at 800 ms. The warm comparison allows another 800 ms after four initial frames. Error uses signed scene-linear RGB. Reference-aligned detail uses spatial frequency bands. A seed session is the unit of uncertainty. Presentation images use fixed Reinhard and sRGB after scoring.

## M4 Max observations

The merged baseline at `0d8b120` gave the following completed-frame wall means across 16 measured frames after eight warm-up frames. The camera held, translated, held and cut back. The reuse increment subtracts fresh-only Enhanced with signed reconstruction from full Enhanced with the same reconstruction.

| Scene | Bare PT | PT + signed | Enhanced fresh + signed | Full Enhanced + signed | Reuse increment |
|---|---:|---:|---:|---:|---:|
| Cornell | 31.7 ms | 41.0 ms | 73.8 ms | 129.0 ms | 55.2 ms |
| Prism | 33.4 ms | 42.8 ms | 83.8 ms | 174.2 ms | 90.4 ms |
| Pavilion day | 83.7 ms | 97.5 ms | 134.1 ms | 250.2 ms | 116.1 ms |
| Pavilion night | 87.2 ms | 100.2 ms | 139.3 ms | 252.4 ms | 113.1 ms |

In a matched 16-frame Cornell screening run, changing the original interleaved spatial map to the geometry-matched map raised the mean count of selected pixels with a reciprocal partner from 7,705 to 36,039 out of 64,800. Complete wall time changed from 89.2 to 90.0 ms with mixed fresh execution. Each edge contributes two paired pixels. Pair count measures opportunity for reuse. Reference error and presentation rate determine its value.

For the interleaved one-eighth collector, the eight-seed cold 800 ms comparison on Cornell gave mean signed-linear RGB MSE differences of +0.00139 versus ordinary PT and −0.0442 versus full Enhanced. On Prism the differences were +0.0205 and −0.1373 respectively. Positive values indicate higher error. The Cornell and Prism inactive raw pixels matched ordinary PT component by component across all eight final captures.
