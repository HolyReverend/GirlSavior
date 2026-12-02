# 12B · Room metadata and layout validation

## Ownership

All new native files below sit under `GirlSavior/Source/GirlSavior/Expeditions/Rooms/`. Values marked for authoring are set in saved Blueprint defaults or map instances. Stable `FName` IDs use explicit authoring fields. Actor labels, object names and array indices can change independently of those IDs.

| File and type | Owns |
| --- | --- |
| `GirlSaviorRoomConnectionStandard.h` · `UGirlSaviorRoomConnectionStandard` | One `UDataAsset`, `/Game/Data/DataAssets/Expeditions/DA_ExpeditionRoomConnectionStandard`. Fields `FormatId`, `GridStepCm`, `ClearWidthCm`, `ClearHeightCm`, `LandingDepthCm`, `InsertDepthPerSideCm`, `InsertJambReserveCm` and `InsertLintelReserveCm`. Use the 12A measurements for the saved values. Document each parameter in Russian on the C++ property. |
| `GirlSaviorExpeditionRoomModule.h` · `AGirlSaviorExpeditionRoomModule` and `FGirlSaviorRoomOpening` | Room root at finished-floor center. Blueprint defaults hold `TemplateId`, `FootprintInGridSteps` (`FIntPoint`), `AllowedYawQuarterTurns` (integers 0–3), `AllowedActiveOpeningSets` and opening records. Each opening has `OpeningId`, `Side`, `FormatId`, `AllowedInserts` (arch, gate, wall), `bAllowsEntry`, `bAllowsExit` and `EntryTransformLocal` when entry is allowed. The side and footprint define threshold midpoint and outward direction. Instance settings carry `RoomInstanceId` and a reference to the existing `AGirlSaviorCombatRoom`. |
| `GirlSaviorRoomConnectionLayout.h/.cpp` · `AGirlSaviorRoomConnectionLayout` and `FGirlSaviorRoomOpeningRef` | One map manifest with the standard, room actors, a pair list and wall cap bindings. An endpoint is (`RoomInstanceId`, `OpeningId`). Each pair has `ConnectionId`, two endpoints, an insert kind (arch or gate) and one placed insert actor. Each cap binding has one endpoint and a placed wall actor. These lists determine the active opening set. |
| `GirlSaviorRoomConnectionValidation.h/.cpp` | Grid fitting and saved-layout validation. Returns diagnostics in deterministic room/pair order. No ticking or mutation of the checked map. |

The saved `BP_ExpeditionRoomStraight` and `BP_ExpeditionRoomTurn` define both prepared sides, the floor-centered pivots and the approved sets. Their map instances own the floor, perimeter and entry actors as attachments. The six pieces of the straight arch attach to its shared insert actor. The 12C manifest adds `A2`, links `B1.North` with `A2.East` through one gate, and binds wall caps at `A1.West` and `A2.West`. [12C map authoring](UnrealAuthoring.md)

## Fit a pair and validate the saved map

- `TryCalculateJoinedRoomTransform` rotates the requested candidate quarter turn and subtracts its threshold from the fixed threshold. It requires compatible formats and opposite outward normals, sets the candidate floor to the fixed room's floor and returns a transform without moving either actor.
- `ValidateRoomConnectionLayout` checks dimensions and reserve, then snaps pivots to the layout grid. Its numeric tolerances are `0.1 cm` for placement, `0.01°` for yaw and `0.0001` for unit scale. Threshold equality and rectangle overlap use exact integer grid coordinates. The insert setback and the landing both start at the threshold. A module whose dimensions exactly fit the required envelope is accepted.
- Every placed module in the manifest's level appears once. Modules and openings have stable IDs, each local side has at most one prepared opening, and each prepared opening is used in one allowed connection or one wall cap. The validator checks the complete active set and the bidirectional roles. Every combat neighbor must match a manifest pair. Both references of a gated connection point to the same native door.
- Entry transforms face inward and lie inside their landings beyond the proposed insert setback. The saved-map Automation test uses the real hero capsule and floor collision to verify markers. It checks floor bounds against the saved metadata, checks the arch's clear width, height and flat approach, and verifies the caps seat in the existing walls. The structural graybox lintels belong to the wall envelope. The proposed gate insert reserve is confirmed with the actual gate in 12C–12D. [Physical matrix](Acceptance.md#playable-fixture-matrix)
- Run `GirlSavior.Expeditions.RoomConnections.SavedMap` as the preflight before playing or cooking a changed fixture. Editor validation and `GetLayoutValidationErrors()` also use the same native validator. The saved-world check opens an isolated copy of the package. Invalid fixtures are exercised in memory, and diagnostics identify the room or pair and rule.

## Automation cases

| Proposed test under `GirlSavior.Expeditions.RoomConnections` | Assertions |
| --- | --- |
| `FitAndOrientation` | Places B's west threshold at A's east threshold and rotates the second A to 270° with its east opening facing south. Fits a substitute with a different dimension along the join normal and preserves the fixed threshold. Iterates each declared quarter turn against an opposing side and exercises all declared active sets. A request using an unsupported side or a non-opposing normal fails. |
| `RejectInvalidMetadata` | Rejects an off-grid pivot, mismatched floor or format, an unapproved opening set/turn, two openings on one side, reused endpoints, duplicate instance IDs, a missing cap, duplicate gates and asymmetric or undeclared neighbors. Check each failure with a valid control and the expected diagnostic. |
| `OverlapAndLoopClosure` | Accepts boundary-only contact and four adjacent `4S × 4S` rooms centered at `(0,0)`, `(4S,0)`, `(4S,4S)` and `(0,4S)` with the matching centered sides linked in order. Change the fourth room to `6S × 4S` and center `(-S,4S)` to keep the first three links aligned. The fourth-to-first thresholds miss by `S` and only closure fails. Move a separate, unlinked room into positive-area overlap and expect an overlap failure. |
| `SavedMap` | Reloads `ExpeditionRoomConnections`, checks three placements, two pairs and two wall caps, then sweeps six entry markers. Verifies both frames and floor seams. Tests the shared gate's pawn and projectile collision from either side in both states. |

Run the focused `GirlSavior.Expeditions.RoomConnections` filter after each pass. The expected report has every named case completed with zero failures, and explicit reasons for the blocked cases. [Build and Automation commands](../../../Codex/UnrealMCP.md#build-and-recover)

## 12B execution record · 2026-12-02

Saved the shared `Connections.Standard` Data Asset, two Blueprint definitions and the manifest in the existing test map on `ca965ac`. The manifest validated in the Editor after saving and reopening. The measured floor, clear opening, wall caps and four entry markers stayed in the two-room fixture. [Saved asset readback](../../../GirlSavior/Saved/ExpeditionRoomConnections/12B/AuthorResult.json)

`GirlSaviorEditor Win64 Development` built successfully. All 108 project Automation tests completed with zero failures. The four `RoomConnections` tests reported zero warnings. They exercised a substitute module, all quarter turns, both templates' opening sets, a geometrically correct loop and invalid metadata, bindings, footprints and thresholds. The saved-map test opens an isolated preview world, checks the authored arch and caps and issues collision queries with the saved combat hero's capsule. [Editor build](../../../GirlSavior/Saved/ExpeditionRoomConnections/12B/EditorBuild05.log) · [Automation results](../../../GirlSavior/Saved/ExpeditionRoomConnections/12B/AutomationVerified/Report/index.json)

A fresh rendered PIE run checked the installed manifest before walking and found no validation errors. The hero and live Pursuer crossed the arch in both directions. The hero stayed on the floor and walked out of a live Pursuer attack in each room while dash was cooling down. The base Torch, tested opening dimensions and all four entry markers resolved. [PIE results](../../../GirlSavior/Saved/ExpeditionRoomConnections/12B/QA/Rendered02/PIEResult.json) · [PIE log](../../../GirlSavior/Saved/ExpeditionRoomConnections/12B/QA/Rendered02/PIE.log)

## Required skills

Use `ue-cpp-foundations` for the reflected metadata and validation interfaces, `ue-data-assets-tables` for the shared standard, `girlsavior-expedition-world-assembly` for fitting and admission, and `girlsavior-expedition-content-validation`, `ue-testing-debugging` and `ue-run-tests` for saved-map and controlled data checks.
