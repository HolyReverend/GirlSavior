# Musical Plates I–III · step 52

[Roadmap](../Roadmap/PlayableBaseline.md#step-52) · [Mechanic and three concepts](../../GameDesign/Mechanics/Expeditions/Puzzles/MusicalPlates.md) · [Side puzzle rules](../../GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md) · [GS-037](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md) · [Execution](Execution.md)

## Purpose and baseline

Make a short stone instrument readable by sight alone at the Expedition Table's optional dead end. The player watches one phrase, repeats it on foot and sees a separate chest emerge. On 15 December 2026 the [step 47 kit](../PuzzleVisuals/Execution.md) already plays I and III. A three-slot preview falls back to boxes, validation rejects II and the generated slot lists only I and III. The guide interpolates towards a raised interaction origin and the reward appears instantly. Keep the approved symbols, stone and brass, existing sounds, input, camera, optional route and saved identities.

Use [UE 5.9 Release](../Architecture.md), [implementation rules](../ImplementationRules.md) and [object pipeline](../../Pipelines/InteractiveObjects.md). Extend the existing assembly, puzzle actor and cache. No new map, save format, family weight, global light change, HUD, Blender import or new currency. The GDD timing remains a playtest target.

The [15 December player revision](Execution.md#player-revision--shared-choir-and-plate-response) applies to all tiers. Keep one parametric choir. Playback lifts one slab, accepted entries stay gold, and a solved room keeps all four raised and green. Both actions are at the instrument. The [updated timing and hint](Presentation.md#timing-and-binding) replace the older fixed map's floating hint and instant retry.

The [procedural audit](ProceduralAudit.md) and [keyboard revision](Execution.md#keyboard-interaction-and-held-colours) apply to the current build. Check the real E prompt separately at the centre, at the keyboard and at the right ornament. The generated images in the references establish the appearance. The user's interaction rules govern input and solved state.

## Delivery order and gates

1. [Validate the phrase and room](Admission.md#definition). Trace the four floor contacts and separate actions. Prove valid I, II and III, invalid groupings, misses and replay in focused tests. Reuse the qualified pocket footprint.
2. [Author and admit II](Admission.md#catalogs). Save the middle phrase and append its compact row to each current catalog. Verify exact rows, sound references and anchors in a fresh process. Prove the real Table picker respects the cap and fallback before relying on rendered seeds.
3. [Build the instrument](Presentation.md#instrument). The procedural specialist owns the fixed kit and geometry checks. Bind the moving cues to the gameplay states. Require a real three-slot mesh, a readable first miss and a complete muted show. Work on the kit can proceed once the dimensions and phrase contract are fixed.
4. [Integrate the reward and restoration](Presentation.md#reward). Use the shared reward and guide, then exercise live solve, claim, interruption, rebind, silent projection and cleanup. No action may pay before the chest is ready or pay twice.
5. [Verify the assembled game](Verification.md). Build the Editor, run the suite, inspect rendered PIE, cook Win64 Development, run the Table, return and cold Continue checks. Record image and test evidence, review findings, remaining gaps and the player's verdict separately.

Acceptance requires the entrance tier and reward marker, all four shapes at the resonator, a distinct show and input phase, the correct grouping and sequence per tier, a half-second red pulse followed by 1.5 seconds of rest, visible progress and an instrument-mounted hint, safe bypass and the three coherent reward states across return and loading. [Player acceptance](Execution.md#player-acceptance-and-cleanup) is recorded in the playable baseline. Broader playtest observations belong to GS-037.

## Required skills

- `stage-orchestrator` tracks dependencies, work and evidence.
- `ue-gameplay-cameras` covers the temporary floor framing during Show.
- `girlsavior-puzzle-design`, `girlsavior-procedural-objects` and `girlsavior-visual-review` guide the playable cues, generated kit and camera review.
- `girlsavior-art-direction-and-readability` and `ue-lighting-and-lumen` guide the glyph contrast and niche lighting.
- `ue-cpp-foundations`, `ue-actor-component-architecture` and `ue-data-assets-tables` cover native ownership and authored content.
- `ue-testing-debugging`, `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` cover automation, live capture and cooked verification.
