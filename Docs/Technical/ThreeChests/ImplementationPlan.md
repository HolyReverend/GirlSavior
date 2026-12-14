# Step 51 · Three Chests

Let a player spot the unbroken seal by comparing silhouettes under the Torch, recover from a joke immediately and choose when to collect the supplies. [Roadmap](../Roadmap/PlayableBaseline.md#step-51) · [Design reviewed 14 December 2026](../../GameDesign/Mechanics/Expeditions/Puzzles/ThreeChests.md) · [Common rules](../../GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md) · [GS-037](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md)

## Starting point and order

UE 5.9.0 already admits the tier I dead end. [Step 47](../PuzzleVisuals/Binding.md) supplies a hinged chest, three clues, flat plate and static feet. Selection, shuffled positions, the unlocked cache and checkpoint mask work independently of the lid. Prompts name the answer. The current case cannot peek, eject a boot or present the reward from a niche. Keep the existing route, economy, controls and saved identifiers. No new map, enemy, blocking objective, Blender dependency or puzzle tier.

1. Trace the [binding and save contract](Runtime.md) from Table to claim. Check the existing six permutations, action IDs, mask and frozen reward before editing. Extract placement without changing the role draw. Check non-overlap and room bounds before anchoring art.
2. Build the [kit and sounds](Presentation.md) against the three concepts. Validate mesh streams, pivots, deterministic variation and saved sound loads before using them. Reuse cooked procedural surfaces and supply hardware.
3. Connect [independent reactions](Presentation.md#timing) to accepted transitions and [silent restore](Runtime.md#projection). Check wrong → wrong → solve during motion, interruption and direct solve. Gate presentation only on valid actors. Keep the fallback playable.
4. Run the [integrated matrix](Verification.md). Inspect the player camera, compare saves and record limitations in [Execution](Execution.md). Keep this step current until player acceptance.

## Required skills

Use `girlsavior-puzzle-design` for inference and retries, `girlsavior-procedural-objects` for recipes, `girlsavior-art-direction-and-readability` and `girlsavior-visual-review` for comparison, `ue-actor-component-architecture` for ownership, `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` for evidence.
