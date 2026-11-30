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
The default remains full-domain Enhanced. The viewer, frame benchmark and qualifier expose the same split. The qualifier
applies it to the Area arm and uses independent PT for the reference batches.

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

The canonical-continuation prototype retains the existing 292-byte fresh Enhanced sidecar. It is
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
identity validation. Integrated wire contracts are wavefront 27 and Area 23, with explicit
residual bindings and retained old-library rejection.

The portable direct-split oracle enumerates the fixed slot partition at depths
0, 1, 3 and 65, signed contribution means, categorical direct selection, nonunit
chart densities and external-roulette outcomes. A negative control omitting
roulette compensation fails. Physical zero residuals and distinct history
contexts are checked separately. Five focused portable tests pass in Release:
`render.direct_split`, `render.enhanced_path`, `render.stochastic_spatial`,
`frame.area_evaluation_context` and `frame.qualification_identity`.

The frozen canonical prototype based on `ffa3e36` passes strict Metal API
validation on M4 Max: 396 completed 7×5 frames cover primary emission, environment,
unsupported settings, retained frames, diffuse/direct-light, dispersive, coating
and indirect-cavity controls. All selected histories remain in N0/E1/null, and
all 12 predeclared channel mean gates pass against independently generated hero
PT. The mean-smoke gate uses 16 independent session seeds per material fixture,
one final-frame spatial mean per seed, and
`5*SE + 128*float_epsilon*abs(reference_mean)`. These are bounded bias and ownership
checks, not proof of unbiasedness, rare-tail qualification or image-quality
acceptance. Its preserved runtime uses wavefront 24; the later compact extension
below adds the wavefront-25 configuration field.

Local evidence is retained under `.cache/validation/direct-domain-001/` in the
durable main checkout, including frozen runtimes, SHA-256 manifests, commands and
logs. Native 960×540 timing and capture controls remain pending.

## Compact independent continuation experiment

`--area-direct-continuation compact` is a separately switchable experiment;
`canonical` remains the direct split's default and oracle. Both require the direct
split. After processing E1 and N1, a surviving fresh path closes the fixed direct
mask and compensates its beta once by the actual cumulative discovery survival.
The selected direct leaf and early residual are private receipts at this point;
the trajectory is not complete and no history is published.

Subsequent events use ordinary hero PT, including its usual roulette, frozen BSDF
history, represented per-lane PDFs and cumulative spectral/direct-light MIS. A
separate shader contains no reservoir updates or hybrid work. Its completion adds
the remaining spectral radiance to the same frame-local residual buffer, preserves
the direct leaf, and claims the original trajectory's completion exactly once.
An unsafe nonzero handoff lane fails visibly instead of flushing or clipping it.

The residual shader runs before the initial-event shader on each fresh queue round.
Their mutually exclusive predicates prevent a newly handed-off path from advancing
twice in a round. Imported direct requests use only the bounded original evaluator.
No second fresh path is generated. The added dispatch and predicate costs must be
measured; separate shaders alone do not establish a speedup.

Compact mode changes the residual's roulette realization and floating-point
accumulation order. It preserves the physical model, while its residual need not
match canonical output bit for bit. The direct reservoir/history is required to
match the canonical mode exactly on shared-AS controls. Separate signed mean tests
compare the complete output against ordinary hero PT. The portable handoff oracle
also enumerates two compensated survival gates and rejects double compensation.
Strict compact GPU controls and complete-frame timing remain pending.


## Selective integration and survival law

The viewer and qualifier expose the same `--area-direct-continuation
canonical|compact` choice as the benchmark; the default remains canonical.
Compact continuation may combine with deterministic selective reuse. Inactive
pixels run complete ordinary PT, skip the residual shader and restore their own
sum at finalization. Active pixels run D plus their one fresh residual, with no
coverage-probability division. The residual-path receipt counts active pixels.
Executed continuation and selection policies are bound into capture metadata and
sampling identity. The combined selective execution ABI uses an 84-byte wavefront config and
a 136-byte Area config.

Canonical discovery uses unmodified physical beta to choose every depth>1 gate.
The stored arrival probability is the product of the actual 24-bit dyadic gate
probabilities, with the documented floating multiplication approximation. A gate
that would cross the protected probability floor is changed to probability one
before drawing. Residual atoms divide by their actual arrival/direct probability
and chart-generation density. Consequently, repeatedly decreasing physical beta
can produce much smaller survival products than ordinary roulette with compensated
beta, and large surviving residuals. The floor prevents representational failure;
it does not bound estimator variance. Compact mode retains the depth2 discovery
gate, compensates once at handoff, and thereafter uses ordinary compensated-beta
roulette. Canonical and compact captures must be compared separately for tails.
The split is fixed before observing a contribution. Both estimators retain the full signed raw value.

Integration checks cover inactive-pixel agreement with paired complete PT,
exact active residual counts, repeated frames, four masks, camera/epoch resets,
and shared-AS canonical/compact direct-history equality. Portable identity and
entrypoint checks pass; strict integrated GPU execution remains pending until its
serialized hardware receipt completes.

## Ordinary-path fresh collector experiment

`--area-direct-continuation collector` keeps D={N0,E1} and the original bounded
import evaluator, but follows ordinary hero PT for its one fresh trajectory.
N0 and E1 both arrive before any nontrivial outer roulette gate: depth1 does not
roulette, and E1 uses arrival beta frozen before depth2 future roulette. Their
selector therefore uses arrival probability one, the same scaled targets,
terminal-chart generation densities, and deterministic WRS entropy as canonical
D. N0 retains its owned light endpoint; E1 uses the generic record. Primary
emission, delta or nonconnectible N0, and finite-depth omissions remain fixed
parts of the domain rather than selecting a domain from measured radiance.

The ordinary walker collects N0/E1 separately and accumulates all complementary
spectral contributions exactly once. It never subtracts D from a complete sum.
Future roulette and represented spectral/BSDF PDFs follow the existing ordinary
hero model, including that model's floating arithmetic. The residual projection
and D readout merge only at Area finalization before reconstruction. Sharing a
prefix correlates these contributions but does not duplicate either domain.

Fresh suspension stores 48 bytes: scaled score sum and selected target, selected
XYZ and chart density, selected slot, observation count and failure state. It
carries no discovery survival product, 156-byte hybrid state, predecessor,
certificate or suffix tape. The same per-slot arena still allocates 292 bytes for
later imported evaluations; 48 bytes describes fresh traffic/state, not a smaller
allocation. After E1, the fresh shader uses ordinary PT without reading that
sidecar. The D leaf/ready receipt is private until the full walk claims completion
once. There is one shade dispatch per round, replacing the compact variant's
separate initial/residual dispatches. These changes are a performance hypothesis.

The collector is a separate opt-in sampling policy with collector law 1 and
source/history identity. Canonical remains the default; compact remains a
separate oracle. The prototype uses function constant 40 and wavefront contract 31
(84-byte config and 120-byte handshake), together with Area contract 24. It supports
full or deterministic selective pixel coverage in mixed execution and rejects
simultaneous compact continuation, mutations, suffix caching, reprojection,
duplication, pair admission. It does not add
coherent-film support to Area. Existing independently sampled filter/lens rays
retain their primary replay coordinates.

Portable controls preserve every selector field through 48-byte suspension for
nonunit chart/generation densities and multiple entropy streams. Native controls
cover depth 0/1/2/3, zero/primary/sky, delta/nonconnectible N0, ordinary roulette
kill/survive, exact direct histories on shared acceleration structures, retained
frames/session destruction, and nontrivial filters/lenses. The first targeted
Release build and five focused CPU checks pass. Frozen strict GPU controls and
native 540 ABBA screens are pending under
`.cache/validation/direct-collector-001/` in the direct worktree. No quality or
speed acceptance is claimed.

The selective collector traces one fresh ordinary trajectory per pixel. With
compact selective execution the admission lists separate active collector
owners from inactive ordinary PT owners before shading. Active owners collect D and publish their complementary residual once;
inactive owners use ordinary sample/filter/lens initialization and ordinary
continuation RNG, retain their complete sum, and publish no direct residual.
The existing closed reciprocal mask restricts imports to active donors. No
coverage factor is applied. Mask and collector policy remain bound independently
into history/evaluator and sampling identities. The native selective collector
control compares inactive sums exactly against PT, cold active fresh tuples
against full collector, and checks residual counts and camera/epoch invalidation.
