# Three Chests presentation

[Plan](ImplementationPlan.md) · [Comparison](../../../Arts/Visions/Abyss/Puzzles/ThreeChests-01-v1.png) · [Boot](../../../Arts/Visions/Abyss/Puzzles/ThreeChests-02-v1.png) · [Paws](../../../Arts/Visions/Abyss/Puzzles/ThreeChests-03-v1.png) · [Base Abyss](../../../Arts/Visions/Abyss/FirstEncounter/AbyssHallFirstEncounter-Chibi-TorchOnly-v1.png) · [Pipeline](../../Pipelines/InteractiveObjects.md)

## Kit

Extend the step 47 recipes in Expeditions/Puzzles/Presentation. Local +X faces the viewer, Z up, dimensions in cm. Keep the arched plank shell, brass straps and hinge at (−32.5, 0, 42). Give three identical low plinths a chipped rim and carved geometric frieze. Use a leaning tablet with the same large diamond-in-round-wax impression as the lock. Show a jagged split catch and protruding leather toe, or pale teeth against a dark gap. Separate the boot from the lid and the paws from the moving eyes. Frame the reward with a recessed stone arch and a clear sled path.

Use stable per-run, per-part cosmetic streams independent of layout and loot. Vary relief, nicks and bevel wear. Feed local UVs, linear palette, finish alpha and primitive seed into M_AbyssPuzzleSurface and MI_AbyssChest for dirt, scuffing, pits, grain and punched metal patterns. Protect the recognizable signs. Use shared curved normals, Hermite cross-sections on the boot and swept tubes for laces. The concept chests have bands and clasps, with no external carrying handles. Keep hard chips. Batch static detail by moving part. Validate each buffer before publishing, no collision, navigation or frame-by-frame remeshing.

## Timing

Initial tuning for camera checks. Use eased, interruptible motion with independent clocks. On first approach compress, peek and close in about 0.6 s. Mimic selection takes priority, lift the case on paws, look out, settle with a small gap. A still-hidden mimic straightens once on solve. Junk opens, flips a single boot up and drops it back within about one second. Leave its lid open. Never restart a previous gag on the next choice.

Depress the seal with a click, lift the lid, send a short warm pulse from that seat to the niche, then slide the closed cache out. Keep the actual reward and its reach together. A fast claim ends the reveal. Use M_CapriciousFootprint for the unshadowed amber pulse and a short-range, shadowless light at the niche. Stop updates at rest after the one-time approach check. Author three short original mono waves under /Game/Audio/Expeditions/Puzzles with a reproducible Tests script. Bind DA_ThreeChestsSounds to one squeak on lift (0.17 s), one soft slap on landing (0.82 s) and one latch click on depression (0.105 s). Verify cook references and silent load.

## Required skills

Use `girlsavior-procedural-objects` for shapes, `ue-materials-rendering` for surface data, `girlsavior-game-feel-and-juice` and `rng-vfx` for timing, `ue-audio-system` for playback and `girlsavior-visual-review` for the Torch view.
