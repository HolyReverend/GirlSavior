# Route, puzzle, loot and objective state

[Step 17 plan](ImplementationPlan.md) · [Layout records and replay](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRoomSelection/LaunchAndReplay.md) · [Puzzle state](../ExpeditionPuzzles/RewardsAndState.md#step-17-state-handoff) · [Rescue persistence](../HeroineRescue/PersistenceAndLoot.md)

## Route identity and entry markers

Paths in the table are relative to [GirlSavior/Source/GirlSavior](../../../GirlSavior/Source/GirlSavior/).

| Existing owner | Capture and restore work |
| --- | --- |
| `Expeditions/Rooms/GirlSaviorExpeditionLaunchLayout.*`, `GirlSaviorExpeditionLaunchAssembly.cpp`, `GirlSaviorExpeditionLayoutMaterializer.*` | Reuse the resolved layout and its validation. Store the exact destination, catalog/revision, shape, room instance/template/variant IDs, transforms, links, source bindings, puzzle resolution and numeric launch settings. Persist the actual authored fallback if it was selected. Add a production typed readmission path for the original `RunId`. The current Development replay has a fresh `RunId`. |
| `Expeditions/GirlSaviorExpeditionRoute.*`, `Encounters/GirlSaviorCombatRoom.*` | Capture the admitted authored room/connection identities and signature, gate state and visit facts. Extend `BindRoute` room binding with stable directional endpoints wherever the linear links only expose a room and door. Associate an incoming directional marker with a specific accepted crossing. |
| `Expeditions/Rooms/GirlSaviorRoomConnectionLayout.*`, `Encounters/GirlSaviorCombatRoom.*` | For manifest routes use the room instance, opening ID and connection ID. Read the bound module's entry transform on that side. Capture one state per shared door and restore the state through `AGirlSaviorCombatDoor::SetOpen` before releasing pawn or AI. |
| `Expeditions/GirlSaviorExpeditionNavigation.cpp` | Build cues from the route, restored visit history, gate/goal state and cache availability. Validate retreat and forward arrows on both sides. |

- Keep the canonical materializer start fields and the checkpoint destination marker separate. For resume, admit the exact record and compare the required sources after materialization. A missing room, source, connection, revision or map stops the restore. A new selector draw would create a different run.
- Add a route arrival latch separate from `RefreshHeroRoom` wave occupancy. Recognize crossing a bound, passable opening into its destination room, establish which side was entered, and accept a single arrival beyond its threshold. Handle gaps and duplicate overlaps. Spawn or teleport on restore projects room ownership quietly. Persist visit and entry eligibility according to the [capture schedule](CampaignTransactions.md#capture-boundaries).
- Set the position and facing from the verified marker. For launch, portal and goal use distinct stable marker IDs. For first entry use the receiving room's opening and connection ID. Check the capsule and floor on the saved side with actual gate collision. Validate required reachable paths and navigation after applying the saved gate state. A closed gate can permit lateral retreat on each side and still block crossing.
- The route adapter owns the bound run and destination, authored seam identities, visit history, gate state and the spawn transform it returns to the encounter. Restoration verifies the marker and a walkable capsule retreat inside its room before adopting gameplay values. The session readiness pass is responsible for waiting on live NavMesh updates before handing control to the player. A first arrival coalesced with an objective boundary is marked handled in its verified record.

## Map and Blueprint work

1. Reopen the Camp definition and mission catalog, `/Game/Maps/TestMaps/CampPrototype`, `SupplyVault`, `AbandonedGuardroom`, `HuntStonebreaker`, `RescueLiora`, `RescueLioraGenerated` and the Development puzzle witnesses `RescueLioraPuzzleGate` and `RescueLioraPuzzleSide`. Read actual placed route, door, source and presenter bindings.
2. Reuse manifest room/opening data where complete. For linear routes give each admitted seam two stable endpoint IDs and safe inward-facing entry transforms, using saved route or room fields. Add missing stable start and objective markers to authored routes. Author in the map or template that owns the endpoint. Keep native validation responsible for rejecting duplicates, stale bindings and invalid marker geometry. Check both source maps and the generated instances.
3. Reread saved maps and cook admission in `Config/DefaultGame.ini`. Cover the generated shell, actual fallback, both puzzle witnesses and their dependent assets. Use a gated Development fixture for the far side of the same closed gate if normal mission rules only open it permanently. Use real collision and navigation in that case and retain the normal mission gate rules.

The linear map authoring script preserves each reciprocal link and adds a stable per-side opening and entry transform. It gives the placed enemy actors persistent `CheckpointEnemy.` tags scoped to their room. These IDs let the route rebuild a progression gate's defender set when loading an earlier generation. [Author and read back linear maps](../../../GirlSavior/Tests/AuthorLinearCheckpoint17B.py)

## Puzzle and loot contract

Use the owners under `Expeditions/Puzzles/` and `Expeditions/Loot/`. Use `UGirlSaviorExpeditionLootComponent::CaptureRunLoot` for the bag snapshot. Populate route sources before invoking its `TryRestoreRunLoot` for the same `RunId`. Carry the admitted `FGirlSaviorResolvedPuzzle` assignment and ordered inputs, its role, tier and IDs, the resolved material batch and the room, connection and cache links. Retain the bag's resource counts and individual finds, room drop counters, consumed sources, receipt-backed rescue/Hunt markers and each cache's opened bit and resolved awards, including the final cache's preselected unique reward.

Record the stable puzzle state alongside loot. Preserve Musical Plates error/hint progress and the chosen sequence. Follow the existing incomplete-attempt reset to `AwaitShow`. Capture the Capricious Door's read-request bit when present, then rebuild the request and stable props through the puzzle owner. Solve and chest state must agree with the shared puzzle gate and bag snapshot. Bind the exact saved awards before rebuilding lids, props and cache availability. Use steady projection, which emits no solve cue, opening animation, pickup feed credit or award.

Checkpoint record version 2 adds the revealed-hint state separately from hint availability and the exact generated-fallback reason. Version 1 remains readable with empty fallback reason and hidden hint defaults. The campaign envelope stays at v10.

| Saved state | Restored result |
| --- | --- |
| Unsolved | The gate puzzle still blocks its passage and the chest is unrevealed. Its layout and award remain available at a real solve. |
| Solved, chest unclaimed | The linked puzzle gate is open. The chest is present and closed with its original contents. |
| Solved, chest claimed | The empty chest is open and the snapshot's bag contains the granted amounts according to the existing loot rules. Reusing the chest yields zero. |

Test a later checkpoint from the first of two new rooms after solving and a second after opening the chest. Reopen the first generation after an unsaved claim and see both the closed chest and the old bag. Cover any existing normal leave or threat reset behavior separately from the durable hint. [GS-037](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md#условие-закрытия)

## Main objectives

| Mission | Boundary and state |
| --- | --- |
| Liora rescue, fixed and generated | In `AGirlSaviorExpeditionRoute::TryInteract`, stage the currently inactive portal and zero charge before entering `Charging`. At verified completion use the existing `TryVerifyActiveRescue` path to stage `Evacuated`, the exact bag award, objective XP, final gate and pressure phase, with the original receipt and rescued heroine in the same commit. Apply the projection once and publish the evacuation and reward cues only for the live transition. A resume of that generation validates the exact durable receipt and can proceed to the hero's own exit. |
| First Weapon Search | The current `IsObjectiveComplete` turns true when the mission weapon is claimed. Checkpoint this transition with the pending find and objective XP. The permanent unlock still occurs at verified extraction. |
| Resource replay and admitted Combat Clear | Capture the false-to-true transition when the final required opposition is cleared. Include the consumed mandatory source, opened progression gate, drop and XP. Preserve the resource-only reward policy. |
| Stonebreaker Hunt | Capture the marked kill after applying its existing ordered kill/loot/XP effects. Preserve target identity, objective status, awards, final availability and the queued or exact pending elite choice. A terminal defeat takes precedence over a checkpoint, with the existing result depending on whether the elite or hero died first. [Hunt event ordering](../EliteHunt/Acceptance.md) |

Use a single accepted completion transition per run. An ordinary kill, cache claim or puzzle interaction creates no checkpoint. Current route helpers admit opening, pickup and objective state independently. Capture all consequences at the coordinated boundary after feedback listeners are separated from state publication. In Stage 17 rescue, use the actual portal prerequisites present in the admitted route. Steps 69–71 add the freed-heroine and cleared-guard facts where applicable.

## Required skills

- `girlsavior-expedition-world-assembly` and `girlsavior-expedition-content-validation` for layouts, directional markers, navigation and saved/cooked admission.
- `girlsavior-puzzle-design` and `ue-serialization-savegames` for durable puzzle, chest and loot relationships.
- `ue-physics-collision` for marker, gate and seam checks. `ue-run-tests` and `ue-pie-python` for authored and live route verification.
