# Step 49 · Runaway Key

Give a first-time player a short, recoverable chase that ends with two deliberate interactions and an unmistakably open route. [Roadmap](../Roadmap/PlayableBaseline.md#step-49) · [Runaway Key](../../GameDesign/Mechanics/Expeditions/Puzzles/RunawayKey.md#механика) · [Shared rules](../../GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md#общие-правила) · [GS-037](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md)

Design reviewed 14 December 2026 against UE 5.9 Release and main 790414d. The existing blocker reads a request and tips a vase. Fresh revision 4 Table recipes require a Musical Plates endpoint even though the Hunt catalog and the route still support a gate. Keep the single primary puzzle binding and the existing separate side challenges. Keep the older vase, fixed rescue fixtures, unrelated cards, objective and early exit. No new inventory resource, combat target, manual map placement or Blender integration.

## Delivery order

1. [Room and selection](Assembly.md). Prove the two walking lines in room coordinates. Establish one validated blocking slot on Hunt with the existing side challenge and an ordinary fallback. Check both choices, path length, separation and the closed cut before release.
2. [Interaction and save](Runtime.md). Bind the accepted room, advance the chase, then use the existing E action, gate and cache transaction. Exercise both interception paths, interruptions and four checkpoint states before enabling the assembled room for players.
3. [Procedural presentation](Presentation.md). Build the individual parts from the room diagram, mount them at bind and project the verified states. Parts may be prepared independently once local dimensions are fixed. Require valid geometry, variation and stable motion before visual review.
4. [Integrated checks](Verification.md). Build Editor and Development, reopen the saved data, launch from the Table, verify rendered states and Continue. A readable first encounter on foot in roughly 5–20 seconds and the player verdict complete acceptance.

[Execution record](Execution.md) tracks evidence separately. The first rollout uses the existing generated Hunt shell. Later families and additional cards remain outside this increment.

## Required skills

- `stage-orchestrator` for dependencies, verification and acceptance. `girlsavior-puzzle-design` for recovery and playability.
- `girlsavior-expedition-world-assembly`, `girlsavior-expedition-content-validation` and `ue-serialization-savegames` for routes and replay.
- `girlsavior-procedural-objects`, `girlsavior-art-direction-and-readability` and `girlsavior-visual-review` for concept matching in play. `ue-run-tests` and `ue5-performance-packaging` for technical acceptance.
