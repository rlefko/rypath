# Native 540p transport and reconstruction experiments

The experiments render 960×540 and reconstruct at 960×540 on an M4 Max.
Every pixel receives a fresh visible-hero spectral trajectory each frame.
They keep hardware triangle traversal, signed linear radiance and the
scene's original material, lens and transport settings. Compare these
experiments with independent PT and full zero-mutation Enhanced Area reuse.

## Why change the fresh path

On revision `7d17626`, at a static camera, bare PT took 31.8, 34.5, 96.0
and 98.3 ms per completed frame on Cornell, Prism, Pavilion day and Pavilion
night. Enhanced fresh discovery alone took 66.6, 76.0, 130.8 and 137.6 ms,
even though it performed fewer path steps. Each figure averages 16 timed
frames after eight warm-up frames. The first optimization target is the
cost of a step. Xcode GPU captures attribute 83.9% and 85.5% of sampled shader
cost to packet shading on Prism and Pavilion night. Both shaders allocate
192 registers. Spills in the captures are 8,736 and 14,160 bytes respectively.
These counters describe the captured workloads; frame rates require separate
uninstrumented timing.

## Sampling policies

The [direct split](direct-lighting-split.md) gives the two first-surface
direct-light techniques to a reservoir. The same fresh trajectory contributes
camera emission and remaining transport once. Canonical continuation is an
oracle for this partition. Its external survival probability can become very
small at depth, producing large surviving residuals. Compact continuation
switches to ordinary compensated roulette after the direct prefix. The
ordinary-path collector instead gathers the two candidate atoms as ordinary PT
walks the original trajectory. It supports full coverage.

[Selective reuse](selective-reuse.md) chooses a complete estimator per pixel
before observing current radiance. Predetermined coverage, guide-based
coverage, mixed dispatch, and separate compact queues can be compared
independently. A selected singleton still contributes its full estimator.
Incomplete reciprocal pairs cannot substitute a one-way donor. The qualifier
records actual route counts and errors around fixed mask boundaries.

These are rypath adaptations of
[Area ReSTIR](https://research.nvidia.com/labs/rtr/publication/zhang2024area/)
and [ReSTIR PT Enhanced](https://research.nvidia.com/labs/rtr/publication/lin2026restirptenhanced/).
They have distinct history identities and opt-in controls.

## Reproduced failure and decision criteria

In the 104-frame native 1080p Pavilion night replay, one finite, large sample
reached the area light through a coated surface and glass. Its reservoir
survived 104 frames without a matching spatial neighbor. Over the fixed roof
grid, raw output exceeded twice the reference brightness on 46 frames; signed
history limits 64, 16, 8 and 1 exceeded it on 100, 74, 56 and 45 frames.
Native MetalFX exceeded it on 19. First-surface canonical reuse removed that
roof excursion in the same replay, but increased excess energy on one stone
patch. The full signed image still needs a separate reflection-detail test.

Across eight static Cornell seeds with a 512-SPP independent reference,
canonical direct reuse had mean warm raw RGB MSE 4.433. Compact continuation
reduced it to 0.0306. Full Enhanced measured 0.0290 and independent PT 0.0308.
Warm signed reconstructed MSE was 0.0744, 0.00121, 0.00971 and 0.00120
respectively. These are per-frame comparisons. Equal elapsed time favors
methods that deliver more frames.

An adoption decision requires complete denoised p95 at or below 50 ms on
Cornell and Prism and 100 ms on each Pavilion scene. Use three timing seeds,
eight warm-up and 96 measured submissions, stationary and translated views
and a camera cut. Count distinct displayed frames separately. For sampling
changes compare eight held-out seeds against independent batched reference
images, including signed bias, tails, motion and protected image regions.
Require at least 50% less roof excess and duration and reference-aligned
reflection contrast within 10%. For execution-only changes also require
matching raw output and history on the same acceleration structure.
