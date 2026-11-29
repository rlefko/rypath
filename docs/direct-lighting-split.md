# Experimental direct-lighting Area split

`--area-direct-split on` in the frame benchmark keeps an Area reservoir at every
pixel but restricts its fixed contribution domain to `N0` and `E1`: first-surface
next-event estimation and the emission/environment endpoint reached by its BSDF
continuation. Primary emission `E0` and every other allowed finite-depth slot
belong to the complementary fresh estimator. The split is independent of measured
radiance, selected material, reuse success and history. Empty direct domains have
ordinary null reservoirs; no synthetic black sample or radiance clamp is added.

The opt-in prototype requires Enhanced hero transport, prefix replay, zero
mutations, suffix caching off, motion reprojection off, duplication off and a fixed
history-cap policy. Existing finite authored depth 0 through 65 remains in force.
The default remains full-domain Enhanced. The flag is currently exposed by the
frame benchmark and `FrameConfig`, not the viewer or qualification CLI.

## Estimator and execution

One fresh Enhanced discovery trajectory produces both outputs. `N0/E1` enter
local weighted reservoir selection with their original targets, generation
densities and discovery probabilities. Each observed complementary chart
contribution `F` instead contributes `F/(a*h_gen)`, where `a` is the actual stored
external-roulette survival probability and `h_gen` is the chart's actual generation
density. This is ordinary fresh-path Horvitz–Thompson compensation; it does not
reuse or resample the residual. Existing FLOAT survival-product error bounds
remain applicable. Internal coating roulette and per-lane hero likelihood/MIS
remain in the underlying contribution evaluator.

Imports evaluate only their selected direct slot. Interior chart selection is
disabled, since neither direct atom can own an interior pivot. Terminal-light
charts and short generic replay retain their existing support and PDF rules.
Both NEE and BSDF-hit partners remain in the direct domain with their unchanged
complementary technique MIS. Delta lights/BSDFs retain their existing discrete
measure and MIS handling; primary emission is included once by the residual.

A frame-slot-owned residual buffer receives one value from every completed fresh
trajectory, including exact zero. Final output adds this buffer once after direct
Area readout and before reconstruction. Reservoir/history XYZ contain only direct
contributions. Imported evaluations and exact temporal-cache hits never write or
carry the residual. Retained frame resources own the buffer through command
completion; failed frames do not publish a completed result.

The first prototype retains the existing 292-byte fresh Enhanced sidecar. It is
an estimator integration, not yet a compact ordinary-PT continuation. Less imported
work can improve complete-frame time relative to full Enhanced, but the full fresh
trajectory and direct reuse still cost work. This design does not imply a speedup
over independent PT or attainment of a frame budget. Direct and residual estimates
can be correlated when sharing a trajectory; linearity preserves the mean, while
the covariance and reconstruction behavior require measurement.

## Identity and validation

Split law 1 is explicit in benchmark JSON/EXR. Requested and effective settings
remain distinct. Each completed split frame reports `direct_residual_paths` from
its actual fresh completion counter; it must equal the fresh path count. The
split flag participates in physical evaluator-context identity and qualification
identity validation. Wire contracts are wavefront 24 and Area 22, with explicit
residual bindings and retained old-library rejection.

The portable direct-split oracle enumerates the fixed slot partition at depths
0, 1, 3 and 65, signed contribution means, categorical direct selection, nonunit
chart densities and external-roulette outcomes. A negative control omitting
roulette compensation fails. Physical zero residuals and distinct history
contexts are checked separately. Five focused portable tests pass in Release:
`render.direct_split`, `render.enhanced_path`, `render.stochastic_spatial`,
`frame.area_evaluation_context` and `frame.qualification_identity`.

GPU primary-emission, environment, material/history and independent-seed mean
controls and native 960×540 timings are pending. The test's predeclared mean-smoke
gate uses 16 independent session seeds, one final-frame spatial mean per seed,
and `5*SE + 128*float_epsilon*abs(reference_mean)`. Passing it would supply bounded
bias evidence, not prove unbiasedness or qualify image quality.
