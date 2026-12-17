# Sticky Slime · Step 65

[Roadmap](../Roadmap/PlayableBaseline.md#step-65) · [GDD checked 17 December 2026](../../GameDesign/Mechanics/Expeditions/Traps/StickySlime.md) · [Admission, trials and saves](../../GameDesign/Mechanics/Expeditions/Traps/ExpeditionTraps.md) · [GS-041](../../OpenItems/GS-041-ExpeditionTrapsPlaytest.md) · [Execution](Execution.md)

Give the player a choice between a faster sticky crossing, a reversible dry detour and gaining distance on a pursuer. UE 5.9 Release already generates the [collapsing floor](../BetrayingFloor/Execution.md), with one trap reference and one optional reward. A permanent wet patch needs intact stone, per-character movement and a separate, ordered trial. Keep existing floors, side puzzles, fixed rooms, [physical departures and epoch 1 saves](../SeamlessExpeditions/ImplementationPlan.md). No change to objectives, doors, player settings or later trap types.

## Delivery order

1. Freeze [coordinates and contact](Contact.md). Test the polygon and trial reducer before using their results for presentation and loot. In parallel prepare the catalog and procedural recipe against these contracts.
2. Connect [departure and restoration](Routes.md) to the same fitted room. Require valid outgoing and incoming links, unique family and reward allocation, saved catalog readback and early rejection of incompatible combinations.
3. Attach [generated surfaces and responses](Presentation.md). Require actual instance bindings, stable shape and signals on continuous contact, exit, retry and completion. Verify the gameplay surface is still the original room slab.
4. Run [integrated checks](Verification.md) after the Editor build, then validate the cooked build, review captures and fix regressions. Record each result separately. Player acceptance and longer playtests remain explicit.

## Required skills

Use `stage-orchestrator` for ownership and closeout, `girlsavior-expedition-world-assembly` for placement, `ue-character-movement` for walking, `girlsavior-procedural-objects` for the recipe, `ue-run-tests` and `girlsavior-visual-review` for acceptance.
