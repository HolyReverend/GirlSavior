# Regions and Reconnaissance implementation plan

> This page describes the earlier playable design and its checks. The current design removes regional unlocks and uses four shared Camp paths. [Current design](../../GameDesign/Mechanics/Expeditions/SeamlessTravel.md).

**Goal** — Implement [roadmap step 20](../Roadmap/PlayableBaseline.md#c-progress-between-expeditions). After buying Expedition Table II, the player can survey two landmarks, carry a map out of the expedition, and start a mission from the newly opened region after restarting the game.

**Architecture** — The Table and travel session read region access and construction level from the verified campaign. The encounter stages landmark progress, gate state, and the map in the active expedition checkpoint. The existing terminal settlement commits delivery, region ownership, and the pending Camp result together.

**Tech stack** — Unreal Engine 5.9 Preview, native GirlSavior C++, Data Assets, saved maps, UMG, and the existing dual-bank campaign save. [Architecture](../Architecture.md) · [Implementation rules](../ImplementationRules.md)

**Design** — [Current expedition rules](../../GameDesign/Mechanics/Expeditions/SeamlessTravel.md) · [Return and loss rules](../../GameDesign/Mechanics/Expeditions/ExpeditionReturn.md#что-переносится-в-убежище) · [Expedition Table](../../GameDesign/Mechanics/Camp/ExpeditionBoard.md) · [First session](../../GameDesign/FirstSession.md)

[Execution record](Acceptance.md)

## Scope and dependencies

- Start from the accepted [Table II purchase](../CampConstruction/Acceptance.md#player-acceptance), [Resource Gathering route](../ResourceGathering/Acceptance.md#manual-player-acceptance) and [expedition Continue](../ExpeditionCheckpoints/ImplementationPlan.md). Verify the starting revision and capture pre-change v12 fixtures and readers before changing save formats.
- Ship one Reconnaissance card in the starting region and one neighboring region with a launchable card. Table I shows the Reconnaissance requirement. Table II opens the attempt. The two landmarks complete the run objective. Returning alive with the map through either available exit opens the region. Defeat after `2/2` retains the completed objective in the result and loses the map. A new attempt starts at `0/2`.
- The assembly selector already has a [Reconnaissance profile and graph contract](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRoomSelection/LayoutAndValidation.md). Step 20 ships a fixed route using the existing room, checkpoint and expedition systems. Step 32 adds generation and its own admission and playtest coverage. [Generation rollout](../Roadmap/ExpeditionGeneration.md) · [Final interface production, steps 101–102](../Roadmap/FinalInterface.md)
- Proposed implementation choices are a compact linear graybox, E interaction at both landmarks, a checkpoint after each verified activation, and one Gathering card built from the existing route kit to prove region launch. Identifiers, labels and content bindings are specified in the companion documents. Region naming and route presentation remain subject to player review.

## Delivery order

| Pass | Deliverable | Gate for dependent work |
| --- | --- | --- |
| 20A | [Mission, region catalog and shared access rules](CampAndRegions.md#20a--catalog-and-access) | Pin genuine v12 fixtures and reader binaries before editing the campaign state. Focused tests establish Table I and II, campaign isolation, open and closed regions, the legacy starting-region default, and stale launch rejection. |
| 20B | [Landmark progression, checkpoint and verified delivery](Persistence.md#implementation-steps) | Native fixtures prove each progress state, one map, final gate, Continue, both returns, defeat, failure and retry. Compatibility checks exercise old and new banks. |
| 20C | [Saved Reconnaissance route and player feedback](RouteAndPresentation.md#implementation-steps) and [Table and results](CampAndRegions.md#20c--table-and-results) | Reopen both saved maps and their Data Assets, validate bindings and geometry, then complete the normal Camp flow in rendered PIE. |
| 20D | [Integrated verification and player acceptance](Verification.md#execution-and-evidence) | Complete full Automation, saved-map PIE and fresh Win64 Development checks. Record separate player acceptance and the first-session observations. |

## Integrated acceptance

- From the saved Camp Table, inspect the locked mission with Table I and buy Table II through Buildings. The missions tab offers Reconnaissance, states the two-landmark task, names the destination region and shows that the map must be carried out. Shelter I alone leaves the mission locked.
- At the first landmark, see a local response and `1/2`. Walk back to the early exit while the second landmark is pending. Return early with an incomplete goal and then start a fresh run at `0/2`.
- After the second landmark, see `2/2`, one separate map in the bag, the opened final route, and the instruction to extract. Lose the map on defeat and confirm the unopened region and available repeat. Extract with the map on the next attempt and confirm one unlock in the results. After a cold restart, open the new region at the Table and start its card.
- Continue from verified `1/2` and `2/2` in fresh processes. The landmark visuals, bag, gate, XP and available exits agree with the restored snapshot. In the [verification matrix](Verification.md#scenario-matrix), cover the early exit after `2/2`, an extraction interrupted by a lethal hit, and unchanged or uncertain save writes.
- Keep the existing rescue, weapon, Hunt and Gathering cards and their access rules available in the starting region. Preserve the normal equipment and support draft, Continue and pending results flow. Track ordinary first-run timing and player choices in [GS-006](../../OpenItems/GS-006-ExpeditionPacing.md) and region discovery in [GS-007](../../OpenItems/GS-007-ShelterEconomy.md).

## Review focus

| Case | Owning check |
| --- | --- |
| The player walks past landmark one and presses E at landmark two | [Ordered activation and return path](RouteAndPresentation.md#objective-presentation) |
| A visually open seam bypasses the closed final gate or breaks retreat | [Saved route admission](RouteAndPresentation.md#saved-route-admission) |
| A cached Table view or resumed run comes from another campaign | [Campaign access checks](CampAndRegions.md#20a--catalog-and-access) |
| Both landmarks are complete, but delivery fails or the player dies | [Settlement and retry](Persistence.md#terminal-settlement) |
| A legacy bank contains an active run or unread result as well as a saved purchase | [Compatibility](Persistence.md#save-compatibility) |

## Required skills

- `stage-orchestrator` for whole-step execution under the [project instructions](../../../AGENTS.md). Assign the stable integrated check to `unreal-qa`.
- `ue-cpp-foundations`, `ue-data-assets-tables`, `ue-gameplay-framework` and `ue-serialization-savegames` for mission access, run state, travel and verified writes.
- `girlsavior-expedition-world-assembly`, `girlsavior-expedition-content-validation` and `level-design` for the two saved routes and their admission checks.
- `gamedev-ux-designer`, `gamedev-hud-engineer`, `ue-ui-umg-slate` and `girlsavior-visual-review` for the Table, goal and results. Assign direct Unreal UI work to `unreal-ui-ux`.
- `ue-testing-debugging`, `ue-run-tests`, `ue-pie-python`, `ue5-performance-packaging` and `verification-before-completion` for technical evidence. Use `girlsavior-expedition-pacing` and `girlsavior-onboarding` for the first-session playtest.
