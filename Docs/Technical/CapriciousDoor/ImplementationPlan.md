# Step 50 · Capricious Door

[Roadmap](../Roadmap/PlayableBaseline.md#step-50) · [Request rules](../../GameDesign/Mechanics/Expeditions/Puzzles/CapriciousDoor.md#механика) · [Room and reward rules](../../GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md) · [GS-037](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md) · [Execution](Execution.md)

Give the tier I blocker two readable requests that a player with only movement and interaction can complete on the common path. On 14 December 2026 the [accepted kit](../PuzzleVisuals/Binding.md) already supports the cracked vase, request text, cough, moving face, separate reward and restoration. The current GDD also requires a walk around a bust. Keep one request per room, all family weights, the retreat, mission gate, reward and [checkpoint boundaries](../RuntimeExpeditionGeneration/CheckpointAndContinue.md). Target 5–20 seconds after reading, without a timer.

## Delivery order

1. [Admission and blockout](Runtime.md#assignment). Verify the Hunt row and its footprints against the actual straight room. Pin the saved source pair and walkable ring dimensions before producing art. Restrict the added choice to compatible generated rooms. Preserve the fixed vase test map.
2. [Foot sampling and solving](Runtime.md#lap). Implement a deterministic movement trace and integrate with the existing puzzle actor. Test each starting print in both assigned layouts. Reject movement against the toes, including on the second contact. Check the hidden interval and retry only after the marks return. Prove that interaction cannot substitute for a lap and that the ordinary vase still works.
3. [Procedural presentation](Presentation.md). Build the new kit from the agreed layout and project gameplay state into it. Validate buffers and seed variation, then check the rendered approach and feedback. Keep existing input, camera, gate and chest owners.
4. [Integrated checks](Verification.md). Build UE 5.9 Editor, verify the saved catalog, run Automation and exercise the real Table, including cooked Development. Record failures, corrected runs and outstanding player checks in [Execution](Execution.md).

Deliver a repeatable hint for both requests, an unambiguous reset and silent reload of the exact request, passage and bag. Keep other puzzles, traps, Blender assets and global lighting outside this change. The [asset register](../../../Assets/Blender/AssetRegister.md) has no door import for this step. Only player acceptance advances the roadmap.

## Required skills

Use `stage-orchestrator` for ownership and checks, `girlsavior-puzzle-design` for the walk and retry, `girlsavior-expedition-content-validation` and `girlsavior-expedition-world-assembly` for the generated room, `girlsavior-procedural-objects` for runtime art, `girlsavior-visual-review` for gameplay captures, `ue-run-tests` and `ue5-performance-packaging` for verification.
