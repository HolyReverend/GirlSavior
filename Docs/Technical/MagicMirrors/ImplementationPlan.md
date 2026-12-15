# Magic Mirrors · step 53

[Roadmap](../Roadmap/PlayableBaseline.md#step-53) · [Mechanic and diagrams](../../GameDesign/Mechanics/Expeditions/Puzzles/MagicMirrors.md) · [Shared rules and awards](../../GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md) · [GS-037](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md) · [Execution](Execution.md)

The player should be able to trace a beam back from a wrong destination, turn the responsible frame and recognize a completed circuit in the room. Keep every exit walkable. The December 15, 2026 working design and the request for a focusing beam, reflective glass and in-world feedback govern this step.

At 010d1f9 plus the local step 52 work, the Table already generates side and transit mirrors. Two binary switches hide or show five fixed paths, rotate whole stands and unlock a single reward on mask 3. There is one receiver, no reset, no signed light, no actual decoy at a miss and only a tier I save. Keep the route, cache ledger, generated ownership, existing puzzle mesh tooling and checkpoint boundaries. No new map, HUD, Blender dependency or real-time reflection capture.

## Delivery order

1. [State and layouts](RulesAndIntegration.md#optics). Define a pure C++ projection before mounting art. Check all 18 poses against the design including two wrong arrivals. Use the same projection in tests, actions and restoration.
2. [Admission and lifecycle](RulesAndIntegration.md#launch-and-persistence). Bind both placements to the selected tier, validate saved rows, preserve old games, and use the exact reward. Check generated variants against launch budget, both side locations and the saved binding. Presentation and fixture authoring can use the stable projection in parallel.
3. [Build the room](Presentation.md). Generate fixtures, surfaces, symbols and soft light in UE 5.9. Bind real action points to the stands. Check recipes, material readback, repeat input, silent projection and cue timing before packaging.
4. [Integrated checks](Verification.md). Exercise the actual Table path, rendered play and cold Continue. Fix regressions and repeat affected checks. Record human readability and acceptance separately. Move the roadmap entry only on player acceptance.

## Required skills

- `stage-orchestrator` for ownership and checkpoints. `girlsavior-puzzle-design` and `girlsavior-game-feel-and-juice` for rules, feedback and player checks.
- `girlsavior-procedural-objects` for the assembly, `girlsavior-visual-review` for camera review, `girlsavior-expedition-content-validation` and `ue-run-tests` for integration evidence.
