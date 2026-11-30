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
on the same AS with one spectral-refresh mutation per pixel. It checks raw XYZ,
selected history/owned records, actual mutation attempts/accepts and path/cache
accounting for procedural/image leaves, roughness, bump, alpha and both coating
policies, plus empty/composite fallback. Mutation changes replay coordinates and
wavelengths, while the immutable uploaded kind/type proof remains valid. This
extension has no shader arithmetic or replay-law change. Its native execution
and timing receipts must be recorded separately from the historical pilot below.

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
