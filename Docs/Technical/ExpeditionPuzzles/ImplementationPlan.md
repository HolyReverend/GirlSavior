# Step 15 · Expedition puzzles implementation plan

**Goal** — Make both return paths readable, then add one playable blocking puzzle and one skippable side puzzle to Liora’s rescue and its room selector.

**Starting point** — The accepted Step 13 route is the default from the Expedition Table. Step 14 also has an opt-in generated Liora route, short and long saved witnesses, authored fallback, and a Development layout record. The player could distinguish the branches in 14D. The arrows at the fork and merge did not convey that they led to early extraction. [Roadmap Step 15](../Roadmap/PlayableBaseline.md#step-15-expedition-puzzle-prototype) · [14D player check](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRoomSelection/Acceptance.md#manual-player-acceptance)

**Architecture and stack** — UE 5.9 Preview, native C++ for route, puzzle and reward rules, with Blueprint and placed assets for feedback. The existing route binds directional cues and the selected puzzle to real room openings, actors and gate state. The puzzle owns its solution, while the existing loot component owns the chest claim and bag. Step 14’s launch record carries the resolved puzzle and awards, including on an authored puzzle run. [Current architecture](../Architecture.md) · [Implementation rules](../ImplementationRules.md)

## Scope and dependencies

- Start from the accepted Liora route and Step 14 launch and assembly. Keep the existing Camp access, confirmed loadout, early and final extraction and rescue settlement rules. The puzzle gate sits before the quiet approach to the rescue, independently of the evacuation gate after the arena. Use the existing base Torch and interaction input.
- The playable pair is the cracked-vase request from Capricious Door I and Musical Plates I, with a tier-III Musical Plates witness. The authored gate and side variants are separate launches. The generated catalog can select either role subject to the route limit. [Navigation](../../GameDesign/Mechanics/Expeditions/ExpeditionNavigation.md) · [Puzzle rules](../../GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md) · [Capricious Door](../../GameDesign/Mechanics/Expeditions/Puzzles/CapriciousDoor.md) · [Musical Plates](../../GameDesign/Mechanics/Expeditions/Puzzles/MusicalPlates.md)
- This step used the Step 14 launch-budget inputs. Step 16 supplies permanent ranks and levels. Step 17 owns durable expedition continuation. Step 15 exposes the layout, stable puzzle state, door, chest and bag data and verifies their in-memory consistency. The remaining puzzle types, traps and broader balance are later work. [Checkpoint contract](../SaveSystem/GameplayIntegration.md#expedition-checkpoint-capture-in-step-17) · [GS-037](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md)

## Delivery order

| Pass | Deliverable | Check before the next pass |
| --- | --- | --- |
| 15A · Return guidance | Label fork, merge and both exits on the accepted rescue, including both reverse approaches. Carry the same meanings into the generated shell. [Return guidance](Navigation.md) | Reopen the saved routes. Trace both marked paths to early extraction while the rescue gate is closed. Check final-exit availability and run the first manual readability check. |
| 15B · Blocking puzzle | Bind the cracked vase, puzzle gate and one reward cache in an authored Liora variant. [Shared runtime and gate](PuzzleRuntime.md#15b--capricious-door-i) · [Reward and state](RewardsAndState.md) · [Fixed witnesses](SelectionAndAuthoring.md#fixed-witnesses) | From each branch approach the same closed gate, retreat on foot, then solve and pass with the chest still closed. Check live threats and one-time collection. |
| 15C · Side puzzle | Add Musical Plates I and one III witness to the separate authored side variant. [Musical Plates](PuzzleRuntime.md#15c--musical-plates-i-and-iii) · [Fixed witnesses](SelectionAndAuthoring.md#fixed-witnesses) | Skip the pocket and complete the mission. On alternate runs solve both tiers with sound muted and verify immediate retry, interruption and chest behavior. |
| 15D · Selector | Admit saved module and layout pairs, materialize their bindings and record the exact assignment for reproduction. [Selector and authoring](SelectionAndAuthoring.md#generated-admission) | Check role, tier, joins, route-wide cap, reachability, record reproduction, ordinary substitution and required fallback or rejection. Reopen the saved catalog and launch both roles through the Table. |
| 15E · Integrated acceptance | Run focused and full Automation, saved-map readback, rendered PIE and Win64 Development. Record player readability, pacing and loot measurements. [Acceptance](Acceptance.md) | Require the behavior matrix to pass and record the actual manual verdict. Record missing or inconclusive balance evidence in the owning cards. |

## Integrated acceptance

- From either branch, the player identifies the route to early extraction before entering a passage. The finale becomes available only after verified rescue. Symbols for closed passages, skipped or claimed rewards and visited places reflect the live route.
- Exactly one compatible puzzle at most can be assigned to an expedition. The blocking puzzle admits a walkable solution and retreat with the gate closed. The side puzzle admits a full objective and extraction run when skipped. A live enemy that can reach or attack the hero at the puzzle interrupts solving. A blocked enemy with no attack path leaves the puzzle usable.
- Solving opens only the assigned gate and reveals the closed cache. The existing interaction awards the launch-resolved contents once and credits the same bag and settlement. Leaving or revisiting preserves the layout, gate and cache state. Replay reconstructs the recorded assignment without rerolling. [Scenario matrix](Acceptance.md#gameplay-matrix)

## Required skills

- `stage-orchestrator` for the whole implementation step. Apply the project’s `unreal-qa` assignment for integrated runtime verification.
- `girlsavior-expedition-world-assembly` and `girlsavior-expedition-content-validation` for the saved layouts, launch and materialized route checks.
- `ue-cpp-foundations` and `ue-data-assets-tables` for native owners and authored variants. `ue-run-tests` and `ue-pie-python` for Automation and rendered acceptance.
