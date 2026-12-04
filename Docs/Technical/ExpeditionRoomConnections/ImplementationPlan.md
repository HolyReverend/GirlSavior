# Step 12 · Expedition room connections

**Goal** — Prove one room opening standard in Unreal. The hero and a live Pursuer can cross compatible graybox joins under the expedition camera and base Torch, and an authored check rejects invalid layouts before play.

**Architecture** — One saved Development map holds two reusable rectangular room designs and three placements. A room module owns its geometry and opening metadata. The map explicitly pairs openings and owns the shared gate actor. A native layout validator checks the saved assembly and runs against controlled invalid examples. The playable fixture uses the existing combat pawn, enemy, camera and navigation.

**Engine** — Unreal Engine 5.9 Preview, native C++, authored Blueprint room modules, a shared Data Asset and Editor Automation. [Current architecture](../Architecture.md) · [Implementation rules](../ImplementationRules.md)

**Design inputs** — [Roadmap step 12](../Roadmap/PlayableBaseline.md#expedition-room-assembly) · [Room connection standard](../../GameDesign/Mechanics/Expeditions/ExpeditionRoomConnections.md) · [Combat room design](../../GameDesign/Mechanics/Expeditions/ExpeditionLevelDesign.md#что-нужно-боевой-комнате) · [GS-035](../../OpenItems/GS-035-ExpeditionRoomConnections.md)

## Scope and dependencies

- Start with a single horizontal floor, a shared grid, centered side openings, approved opening sets and authored entry markers. Prove a straight join, a quarter-turn route, an unused opening closed by a wall and one gate shared by two rooms. Tune the first opening using the actual saved pawn, enemy definitions, navigation agent and base Torch. [Geometry and measurement](GeometryAndBlockout.md)
- Use a separate saved fixture under `/Game/Maps/TestMaps/` and keep the shipped Table catalog, campaign saves and authored rescue, weapon and Hunt routes available as regression baselines. Reuse the native gate and combat participants. Verify rescue retreat, a reinforcement approach and the verified forward gate through the current Table route. [Fixture and integration](UnrealAuthoring.md)
- Step 13 owns the fixed two-branch rescue and its branch-aware mission binding. The current mission binder expects an ordered chain. Step 14 owns route selection, retries and dynamic assembly. Step 17 owns durable layout, entry and gate restoration. Keep stable IDs and entry transforms available to those steps. [Roadmap](../Roadmap/PlayableBaseline.md#expedition-room-assembly)

## Delivery order

| Pass | Implement | Check before the next pass |
| --- | --- | --- |
| 12A · Measure and block out | Hand-place the first two rooms. Measure saved collision and navigation dimensions. Fit the opening, landing and insert envelope with the real character and camera. [Geometry and blockout](GeometryAndBlockout.md) | Record initial dimensions in centimeters and the asset or live source of each measurement. The hero and Pursuer pass the first join in both directions. The hero can step aside while dash is cooling down. |
| 12B · Record and validate the join | Add the shared format, room metadata, explicit opening pairs and layout validator. Check a compatible substitution, every declared quarter turn and opening set, and the negative fixture matrix. [Layout and validation](LayoutValidation.md) | The saved map passes the same check as the controlled positive inputs. Incompatible, intersecting and misclosed layouts fail before playback, with actionable IDs and reasons. |
| 12C · Wire the playable map | Add the turned placement, cap unused openings, wire one shared gate and save the navigation, camera bounds and combat participants. [Unreal authoring](UnrealAuthoring.md) | Reopen the saved map and validate it. Both directions work through the actual input and enemy AI. The closed gate stops pawns and projectiles, and navigation converges to the right state after each change. |
| 12D · Accept the standard | Run focused and full Editor Automation, rendered PIE, a Development-only Win64 cook and the manual play check. Exercise the existing rescue route. [Acceptance](Acceptance.md) | Record the tested common dimensions and case results. Capture the user's readability and movement verdict. Update GS-035 with the evidence and any remaining dependency. |

12A passed its two-room fixture checks in rendered PIE on December 2, 2026. Use its measured opening and landing as the input for 12B. Verify the proposed insert reserve with the gate in 12C–12D. [12A execution record](GeometryAndBlockout.md#12a-execution-record--2026-12-02)

12B validated both saved room placements and passed the layout Automation and rendered fixture regression on December 2, 2026. Use the same manifest to add the rotated placement and its shared gate in 12C. [12B execution record](LayoutValidation.md#12b-execution-record--2026-12-02)

12C saved the rotated placement and shared gate. Editor Automation and rendered PIE passed the door states, backtracking and live pursuit on December 2, 2026. Step 12D owns integrated acceptance with the player, archived Win64 build and RescueLiora regression. [12C execution record](UnrealAuthoring.md#12c-execution-record--2026-12-02)

12D passed the Editor and Win64 room connection checks on December 2, 2026. The saved RescueLiora route passed both extraction outcomes through the Camp Table. The player reproduced the manual scenario and confirmed that everything worked without inconvenience. [12D execution record](Acceptance.md#12d-execution-record--2026-12-02) · [Manual acceptance](Acceptance.md#manual-player-check)

## Integrated acceptance

- The saved map uses one measured standard. An open seam has continuous floor, collision and complete enemy navigation in both directions. A capped opening behaves like its neighboring wall. A shared gate uses one actor and switches both approaches together.
- The hero walks forward, diagonally and back through each open join. With dash on cooldown and live pressure, the player can leave the line of attack. The camera follows without losing the hero, and the player reads the gate state, exit lane and a live warning with the 950 cm base Torch.
- The validator accepts approved rotations, opening sets, alternate compatible room geometry and a geometrically valid test loop. It rejects wrong formats, conflicting contours and bad loop thresholds even if the room links form a valid graph. Every allowed entry marker places the hero on clear floor on the intended side.
- On the existing rescue route, the closed forward gate leaves a path to the early exit and one usable reinforcement approach. After verified evacuation, the same native gate opens and the final exit becomes reachable. Keep checkpoint reload in Step 17 with the same stable opening pair and gate state as an explicit follow-up.

## Required skills

Use `stage-orchestrator` for whole-step implementation. Use `girlsavior-expedition-world-assembly` and `level-design` for the room layout and its handoff. Use `girlsavior-expedition-content-validation`, `ue-testing-debugging`, `ue-run-tests`, `ue-pie-python` and `ue5-performance-packaging` for integrated evidence. Follow the [Unreal QA routing](../../../AGENTS.md#unreal-gameplay-verification).
