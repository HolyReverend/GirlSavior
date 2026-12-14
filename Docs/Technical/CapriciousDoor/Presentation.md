# Procedural bust, ring and door cues

[Plan](ImplementationPlan.md) · [Runtime](Runtime.md) · [Interactive object pipeline](../../Pipelines/InteractiveObjects.md) · [Visual and sound design](../../GameDesign/Mechanics/Expeditions/Puzzles/CapriciousDoor.md#визуал-и-звук)

## Art and components

Use [the bust](../../../Arts/Visions/Abyss/Puzzles/CapriciousDoor-01-v1.png), [pottery](../../../Arts/Visions/Abyss/Puzzles/CapriciousDoor-02-v1.png) and [open passage](../../../Arts/Visions/Abyss/Puzzles/CapriciousDoor-03-v1.png) in the [Deep Masonry](../../../Arts/Visions/Abyss/Walls/01-DeepMasonry-v1.png) palette with the [base Torch](../../../Arts/Visions/Abyss/FirstEncounter/AbyssHallFirstEncounter-Chibi-TorchOnly-v1.png). Preserve the accepted sliding leaves and separate chest. From the isometric view prioritize the curled hair, brows and moustache of a pompous bronze bust, a broad bevelled plinth and clearly separated shoe soles. Keep recesses cool and dark, metal edges warm. Avoid an overall light increase.

Add CapriciousDoorArt under Expeditions/Puzzles/Presentation. Use FMesh and M_AbyssPuzzleSurface, local centimetres, +Z up. Generate once at bind. Combine static surfaces and keep independent poses for changing signals. Use smooth normals and Hermite profiles for rounded parts, swept tubes for curls and the existing vase handles, hard splits at chips. Vary relief, sole tread, border motifs, worn rims, dirt, pits and chips with a stable run, anchor and part seed via geometry, vertex colour, finish and material pattern. Keep the clue silhouette, count, position and single crack unchanged. Check actual shader inputs and [normal and camera lessons](../Lessons/PresentationAndSelection.md).

## Projection

Repeat the plaque symbol over the target. Guide the eye from the plaque to the object and on success towards the gate and reward. Lift a brow on reading. Identify the start with a border, visited prints by fill, the next print by a distinct shape from first contact and a mistake at its broken step. Show a blocked cue during pursuit. Completion closes the entire ring or tips the vase into its existing fragments. Keep the final pose after restore. Suppress the reward guide on claim. Drive motion by transforms or visibility with no new collision on visual parts. Hide gate additions with camera obstruction and park them with their leaf. Destroy only owned pieces. If the essential statue art fails, report binding failure.

## Footprint material

For the directed revision, run [AuthorCapriciousFootprint.py](../../../GirlSavior/Tests/AuthorCapriciousFootprint.py) via the UE 5.9 Python commandlet with -AllowCommandletRendering -RenderOffscreen -d3d11 -WriteFootprint. Omit the write flag for a fresh readback. The dedicated [translucent material](../../../GirlSavior/Content/Art/Materials/Expeditions/Puzzles/M_CapriciousFootprint.uasset) uses [this shader](../../../GirlSavior/Tests/CapriciousFootprint.ush). It keeps the dark keyline and separates the amber heel bars and toe arrows from jade progress and the ember pulse. Two triangles per sole carry a soft radial glow. Their vertex red and green channels encode tangent-local coordinates. The opaque stone band contains no prints. All twelve print sections and their cue meshes use dynamic material instances. The components own their instances. Update scalar values without rebuilding geometry.

The gameplay clock in FLap drives the blend and acceptance. A correct landing takes 0.16 s to fill. On a mistake the entire track reaches red at 0.20 s, with extra brightness and a cross on the failing print. Fade from 0.34 to 0.85 s, leave all marks invisible for 2.50 s, then reveal neutral soles over 0.65 s. Resume sampling at 4.00 s. Gameplay time pauses with the game. Keep the statue visible. Unsolved Continue starts ready. Solved Continue shows the bare stone track.

## Successful lap

Capture the starting index before the cache unlock can clear the attempt. Only the successful live transaction starts the effect. The gate and cache remain immediately available. Each sole's Success scalar goes from 0 (jade) through 2 (bright crest) to 1 (warm yellow). In travel order, stagger twelve 80 ms rises and 120 ms settles over one second. The last peak occurs at 0.88 s. A matching band closes under the prints. Hold the shared glow for two seconds including a final 350 ms smooth fade. At 3 s hide the soles and band and stop ticking. The existing reward guide is independent. A checkpoint carries no animation clock.

## Required skills

Use `girlsavior-game-feel-and-juice` for the event sequence and `ue-material-graph-effects` for the translucent inlay.

Use `girlsavior-procedural-objects`, `ue-procedural-generation` and `ue-materials-rendering` for mesh and finish, `girlsavior-art-direction-and-readability` and `girlsavior-visual-review` for hierarchy, `ue-audio-system` for existing solve playback and `ue-testing-debugging` for geometry tests.
