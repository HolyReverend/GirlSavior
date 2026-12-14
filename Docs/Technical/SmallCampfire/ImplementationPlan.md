# Step 48 · Small expedition campfire

The player should see a place to rest before interacting, recognize the protected area immediately and distinguish a dying fire from a spent one at the normal expedition distance. [Roadmap](../Roadmap/PlayableBaseline.md#step-48) · [Four states](../../../Arts/Visions/Abyss/Environment/SmallCampfire-v1.png) · [First hall](../../../Arts/Visions/Abyss/FirstEncounter/AbyssHallFirstEncounter-Chibi-TorchOnly-v1.png) · [Execution](Execution.md)

## Scope and dependencies

Checked 14 December 2026 against [safe rooms](../../GameDesign/Mechanics/Expeditions/SafeRooms.md#правила-для-первого-плейтеста), [light](../../GameDesign/Mechanics/Lighting/CampfireLighting.md#малый-костёр-в-вылазке), [fixed framing](../../GameDesign/Mechanics/Camera/Framing.md) and [interactive integration](../../Pipelines/InteractiveObjects.md). The saved Blueprint supplies a simple bowl, flame marker, warning audio and light. Its C++ parent already owns the complete timed lifecycle. Extend that presentation for both placed and generated instances on [UE 5.9](../Architecture.md) using the existing ProceduralMeshComponent module. Keep the Camp landmark, camera, balance, audio, HUD, placement, combat rules, upgrade choices and checkpoint schema unchanged.

## Delivery order and gates

1. Confirm the anchors, material inputs and footprint in [Recipe](Recipe.md). Compare the reference under the base Torch. Freeze dimensions and state channels before implementing mesh and materials independently.
2. Build the [seeded recipe](Recipe.md#construction) and [material graphs](FireAndSurface.md). Check deterministic geometry, wear variation, surface channels and graph readback. Require valid assets and buffers before hiding any saved presentation.
3. Connect the [actor lifecycle](Integration.md), then exercise ignition, pause, warning, stop and silent restore. Require aligned boundary, correct hot and cold states, no duplicate resources and no gameplay changes before rendered sign-off.
4. Run [verification](Verification.md) from the Table in PIE and packaged Development. Check all four states, repeated views, two checkpoints and passage visibility. Record measurements, evidence and any gaps in Execution. Ask the player to judge the result before moving the roadmap step.

## Required skills

Use `stage-orchestrator` for sequencing, `girlsavior-procedural-objects` for the recipe, `girlsavior-art-direction-and-readability` and `rng-vfx` for shape and motion, `ue-material-graph-effects` for shader work and `ue-actor-component-architecture` for integration. Use `ue-run-tests`, `ue-pie-python`, `girlsavior-visual-review` and `ue5-performance-packaging` for acceptance.
