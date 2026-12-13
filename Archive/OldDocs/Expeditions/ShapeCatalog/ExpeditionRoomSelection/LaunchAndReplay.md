# 14C · Table launch, destination readiness and reproduction

> Historical step record. [Current Table generator](../../../../../Docs/GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md)

Historical reference for the Step 28 launch and recorded saves. The old development switches no longer select a picker in the game. [Table revision 4](../../../../../Docs/Technical/RuntimeExpeditionGeneration/Execution.md#table-generation-revision) owns fresh departures. The mission definition still owns authored lessons and the session retains travel and campaign ownership.

## Ownership and call sites

| Owner | Change for Step 14 |
| --- | --- |
| `UGirlSaviorExpeditionSessionSubsystem::RequestLaunch` and `FGirlSaviorExpeditionLaunch` | Admit the assembly profile, capture the committed campaign input, run the planner and store one trusted resolved layout. Use the existing `ClaimLaunch`, `CommitLaunch` and recovery state transitions. [Session](../../../../../GirlSavior/Source/GirlSavior/Expeditions/GirlSaviorExpeditionSessionSubsystem.cpp) |
| `AGirlSaviorCampPlayerController::RequestLaunch` / `HandleLaunchFailure` | Use the existing draft and specific launch error return. Verify widgets keep the mission, selections and focus on failure. [Controller](../../../../../GirlSavior/Source/GirlSavior/Camp/GirlSaviorCampPlayerController.cpp) |
| `AGirlSaviorPlayerController::OnPossess` and the session | Apply the launch input hold at possession in the generated shell using its exact package identity and the session's commit state for that world. [Player controller](../../../../../GirlSavior/Source/GirlSavior/Core/GirlSaviorPlayerController.cpp) |
| `FGirlSaviorExpeditionLayoutMaterializer` | Build and validate one destination layout. Own partial actors and readiness until admission. The encounter owns one materializer for its active run and tears it down with the world. [Materializer](../../../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GirlSaviorExpeditionLayoutMaterializer.cpp) |
| `AGirlSaviorCombatEncounter::InitializeRun` and `AGirlSaviorExpeditionRoute::BindRoute` | Claim once. After assembling the generated route, bind its resolved identities into the existing route/encounter logic. Keep the existing authored linear, fixed rescue and direct-start behaviors. [Encounter](../../../../../GirlSavior/Source/GirlSavior/Encounters/GirlSaviorCombatEncounter.cpp) · [Route](../../../../../GirlSavior/Source/GirlSavior/Expeditions/GirlSaviorExpeditionRoute.cpp) |

## Table preflight

1. Use the regular Table mission, departure action, campaign checks and confirmed Table loadout. `-GirlSaviorGeneratedRescue` selects the original saved generation profile as an Editor or Win64 Development fixture. The [standard Liora card](../../../../../Docs/Technical/StandardExpeditionLaunch/LaunchPolicy.md) uses its own authored lesson and puzzle-capable catalog. A new unpinned launch chooses a fresh seed. `-GirlSaviorExpeditionSeed=<int32>` pins the Development fixture in an isolated campaign. [Table-to-session handoff](../../../../../Docs/Technical/SaveSystem/GameplayIntegration.md#camp-and-weapon-search-integration)
2. Resolve and validate the generated plan after mission access, confirmed support and weapon checks, before publishing `LaunchPending` or calling `Dispatch`. Check mission/profile IDs, expected packages, catalog revision and cooked availability of the selected dependencies. Current package existence checks alone cannot prove the live route. `RequestLaunch` returns a specific `FText` through the controller's existing failure handler. Give the player a short localized message and put the seed, slot and exact failure in QA diagnostics.
3. If all legal generated attempts fail, admit only the declared validated `Rescue.Liora` fallback. Its catalog entry supplies the authored layout readback and revision for the record. Check that the fixed mission's heroine, objective, exits, unlock access, reward rules and package match the selected mission. Reject stale or mismatched fallback metadata and test readback against the accepted saved map. Carry the original seed and failure reason plus the fallback's actual values, use the authored destination and its existing binding, and mark the outcome as fallback in the record. If the fallback cannot pass, return to the same Table preparation view without dispatch, an active run or a campaign write. A subsequent launch on the same draft can retry. [Fixed rescue acceptance](../../../../../Docs/Technical/FixedTwoBranchRescue/Acceptance.md)
4. On success, pass the trusted in-memory launch through the existing `CampRunId` travel option. Hold asset references needed by the destination. The URL keeps its current token contract. Runtime mode, mission identity and settings come from the trusted launch. Keep `Linear` and `FixedTwoBranchRescue` semantics for existing definitions. Add an explicit native generated-rescue binding branch driven by the admitted record; the alternative room rules and expected counts are built per run. Reuse shared rescue validation and lifecycle, keeping the fixed binder's stricter authored checks in place. [13A binding](../../../../../Docs/Technical/FixedTwoBranchRescue/RouteBinding.md)

## Destination readiness

- Hold pawn movement, gameplay input, AI, waves and objective interactions from the first possession in the generated shell. The controller asks the session whether this world has committed its run. Keep the pawn and `PlayerStart` at the safe holding spawn until entry, collision and route checks succeed. The encounter claims `CampRunId` exactly once using GameMode's existing URL options and polls the same materializer if the pawn is replaced while setup is pending.
- Start the materializer with the claimed `RunId`, expected world and immutable layout. Spawn resident same-level module actors, room triggers and approaches, wall caps, shared inserts and eligible content. Assign IDs and local payload definitions before registration of dependent actors. Populate encounter rooms, reciprocal neighbors, the live manifest, gate, entry/camera markers and interaction bindings. Run live manifest, objective, collision, nav and camera admission before binding the encounter. Keep ownership of all partial actors until setup succeeds. [Physical admission](LayoutAndValidation.md#fitting-and-validation)
- Use a bounded readiness state keyed to the owning world and RunId, with one completion and one terminal cleanup. Generated admission has 10 seconds from claim and respects the time left on the existing 15-second world acknowledgement. Check the deadlines again after readiness queries and before commit. Readiness failures close setup and call `EnterCampRecovery`.
- After readiness, place and face the hero at the admitted entry and snap camera follow. Use the existing loot, support, upgrades, combat setup and `CommitLaunch` ordering. Gate release of input and encounter activation on successful commit. On any failure after travel, clear partial registrations and actors, keep input frozen and allow the existing safe return to Camp with a diagnostic. Report this recovery separately from a preflight failure that remains on the original Table. Neither failed path settles a run or credits progress. The fixed path and standalone fixtures continue to use their existing admission. [Recovery and return](../../../../../Docs/Technical/ExpeditionSettlement/ReturnFlow.md#recover-failures)

## Resolved layout record

`FGirlSaviorExpeditionLayoutRecord` carries the versioned, portable layout with the trusted session through active play and return. After commit, Editor or Win64 Development exports `Saved/ExpeditionRoomSelection/14C/<RunId>.json`. `-UserDir` moves this directory with the rest of the instance's `Saved` tree. Export failures are logged separately from admission and settlement. [Record format](../../../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GirlSaviorExpeditionLayoutRecord.h)

| Section | Required fields |
| --- | --- |
| Identity and decision | Record schema version, mission/profile and objective IDs, catalog/shape/algorithm revisions, seed, raw progress, full-precision budget and relevant eligibility IDs, desired and actual path and placement counts, `B`, pocket draw/outcome, generated/fallback source, and corresponding package identities. Associate the record with the existing launch `RunId`. |
| Placements and sources | Stable room instance/template/variant IDs, stage/risk/role, integer-grid transform and cardinal yaw, chosen active opening set, template-local entry marker IDs, source IDs for objectives, encounters, spawns, caches and rewards. Preserve IDs independent of spawn and array order. |
| Links and settings | Stable connection ID with two `(RoomInstanceId, OpeningId)` endpoints and insert kind; wall caps; initial gate semantics and entry connection/marker; selected profile/recipe and typed numeric values for content, pressure, tier, cap consumption and applicable intervals. |

In an isolated test campaign, pass `-GirlSaviorExpeditionReplay=<RunId>` and place the exported file in that instance's `Saved/ExpeditionRoomSelection/14C/`. Start Liora from the same Table flow. The replay validates the record and current catalog, rebuilds from the recorded layout, and exports under a fresh RunId. An unresolved template, variant or incompatible revision returns a diagnostic. A fallback replay validates its record against the saved authored world before travel. The planner runs for seeded launches. Replay uses the resolved record directly.

For a replay test with a realized puzzle, use the admitted run's export. Preflight prepares the puzzle choice, and destination admission records the actual actor, action and cache sources. After a later purchase, replay still uses the recorded budget and those source IDs. The new pawn receives the current campaign's committed build. [16D verification](../../../../../Docs/Technical/HeroWeaponProgression/Acceptance.md#16d-execution-record)

Step 17 uses this record as the layout part of its snapshot, then adds the actual checkpoint entry opening, current gate/claim state, live encounter, objective, loot, equipment and cooldown state. Step 14 used campaign schema v7 and left terminal writes unchanged. A Step 17 restore must rebuild the record first, apply the checkpoint state under the same RunId, and release play only when both are ready. [Checkpoint capture](../../../../../Docs/Technical/SaveSystem/GameplayIntegration.md#expedition-checkpoint-capture-in-step-17) · [Current campaign codec](../../../../../GirlSavior/Source/GirlSavior/Save/GirlSaviorCampaignSaveCodec.cpp)

## Running the 14C checks

- `GirlSavior.ExpeditionRoomSelection.Launch` checks the trusted world and RunId, rejection, retry, duplicate request and claim, fallback identity, and late acknowledgement after recovery. `GirlSavior.Camp.ExpeditionSession` covers the shared travel deadline and campaign access rules.
- `GirlSavior.ExpeditionRoomSelection.Record` checks canonical round trips, source IDs, entry and connection fields, malformed values and preservation of the resolved numeric settings. Replay with `-WeaponPlaytest` gives the fresh fixture a larger weapon roster and compares every exported field except RunId. The preflight replay branch never calls the layout planner.
- From the repository root, run the isolated editor driver. It starts the saved Camp, uses the placed Table and the same mission, preparation and departure calls as the widgets, then checks the session and destination. Each label has its own Editor log, JSON summary and campaign. [PIE driver](../../../../../GirlSavior/Tests/InvokeGeneratedRescue14CPIE.ps1)

  ```powershell
  $probe = 'GirlSavior/Tests/InvokeGeneratedRescue14CPIE.ps1'
  & $probe -Label Short -Seed 2 -PathLength 11
  & $probe -Label Long -Seed 1 -PathLength 12
  & $probe -Label Fallback -Scenario Fallback -PathLength 12
  & $probe -Label Rejected -Scenario Reject
  & $probe -Label Recovery -Scenario Recovery
  & $probe -Label Timeout -Scenario Timeout
  & $probe -Label DefaultAuthored -Scenario Authored
  $shortRecord = 'GirlSavior/Saved/ExpeditionRoomSelection/14C/QA/Short/Layout.json'
  & $probe -Label ReplayShort -ReplayFrom $shortRecord -PathLength 11 -WeaponPlaytest
  ```

## 14C execution record

Verified on 3 December 2026 using UE 5.9.0 (`60738873`) and the working tree based on `7ca1ba0`. The generated shell was saved and reopened with its assembly catalog assigned. The canonical Camp and authored Liora maps were read as controls. The `GirlSaviorEditor` and `GirlSavior` Win64 Development targets built successfully.

| Scripted PIE case | Observed result |
| --- | --- |
| Short and long, same starter campaign progress | Seed `2` admitted 11 rooms on one complete path and 13 total placements. Seed `1` admitted 12 and 14. Both reached the generated shell with input held before commit and enabled afterward. |
| Optional pocket | Seed `0` admitted an 11-room path and 14 total placements, including the optional pocket. Evidence is in `QA/OptionalPocket/`. |
| Development fallback and default authored launch | Forced fallback selected the verified authored map when generation requested 11 rooms. The actual path had 12 rooms and 13 placements. The default card used the same authored map with the generation flag absent. |
| Preflight rejects | Forced failure kept the Liora preparation draft in the same Camp world. A replay with a changed catalog revision was rejected on the same screen with an incompatibility diagnostic. |
| Destination recovery | Forced failure removed the partial rooms and returned to Camp with no settlement. A forced pending result held input for approximately 10 seconds, reached the local readiness deadline and took the same recovery route. |
| Replay with changed progress | Short, long and fallback each ran in a new isolated campaign with three weapons available instead of one. Each exported record retained its original progress and matched every field from the source record except the fresh RunId. |

Editor Automation completed 128 GirlSavior cases, including all 16 room-selection cases, with 10 warning-bearing passes, zero failures and zero unfinished cases. Evidence is under `GirlSavior/Saved/ExpeditionRoomSelection/14C/`. `Green07/Full/index.json` contains the final Automation results, and `Bind01/Editor.log` contains the shell readback marker. `QA/Final*/Result.json`, `QA/ReadbackFallback*/Result.json` and their exported `Layout.json` files contain the isolated PIE samples and replay comparisons. The rendered Editor attempt stopped at `TurnkeySupport` during initialization. Camera, player traversal, combat pacing, full settlement and a fresh cooked package are covered by 14D. [14D acceptance](Acceptance.md)

## Required skills

- `ue-cpp-foundations` and `ue-gameplay-framework` for the session, pawn and encounter lifecycle. `girlsavior-expedition-world-assembly` for readiness and teardown. `ue-data-assets-tables` and `girlsavior-expedition-content-validation` for preflight and saved lookup.
- `ue-serialization-savegames` for shaping the portable handoff to Step 17. `ue-pie-python` and `ue-run-tests` for failure injection, real Table launch and regression checks.
