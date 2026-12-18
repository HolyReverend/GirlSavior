# Landmark checkpoints and verified map delivery

> This page describes the earlier playable design and its checks. The current design removes regional unlocks and uses four shared Camp paths. [Current design](../../GameDesign/Mechanics/Expeditions/SeamlessTravel.md).

[Step 20 plan](ImplementationPlan.md) · [Resource Gathering transaction precedent](../ResourceGathering/Persistence.md) · [Checkpoint contract](../ExpeditionCheckpoints/ImplementationPlan.md) · [Settlement contract](../ExpeditionSettlement/CampaignSettlement.md) · [Campaign storage lessons](../Lessons/CampaignStorage.md)

## Run state and map identity

Paths below are relative to [GirlSavior/Source/GirlSavior](../../../GirlSavior/Source/GirlSavior/). The new types, fields and version numbers are proposed.

| State and owner | Contract |
| --- | --- |
| Objective in `Progression/GirlSaviorExpeditionSettlementTypes.h` | Append result run type `Reconnaissance` and objective kind `SurveyLandmarks`. Set `ObjectiveId` to the admitted spec, `TargetCount = 2`, `CurrentCount = 0`, `1` or `2`, and `bCompleted = (CurrentCount == 2)`. Keep existing objective XP rules and award the normal objective XP once at the verified `2/2` transition. |
| Ordered survey and proof in `Save/GirlSaviorExpeditionCheckpoint.h/.cpp` | Add revision-gated Reconnaissance data with the ordered landmark IDs, authorized target region ID and map find instance ID copied from the launch spec. Use the existing objective count as the length of the verified prefix. Validate it against the saved points and the admitted mission on restore. Advance only from `0` to `1` to `2`. Room-arrival checkpoints may carry the current count. |
| Unique find in `Progression/GirlSaviorProgressionItems.h`, `Expeditions/Loot/GirlSaviorExpeditionLootComponent.cpp` and `GirlSaviorExpeditionBagProjection.cpp` | Append `RegionMap` to `EGirlSaviorRunFindKind`. Reuse `FGirlSaviorRunFind` with a deterministic `FindInstanceId` derived from `RunId` and the authored `MapFindInstanceId`, `DefinitionId = TargetRegionId`, and `SourceId = SecondLandmarkId`. One exact typed find exists in the `2/2` bag. Earlier states contain no map. Extend ledger, equality, restore, projection, loot feed and result capture by find kind. Keep weapon validation and material stacking on their existing paths. |
| Durable region and result in `Save/GirlSaviorCampaignSaveGame.h` and `Progression/GirlSaviorExpeditionSettlementTypes.h` | Add `TArray<FName> UnlockedRegionIds` to `FGirlSaviorCampaignState` for unique delivered neighbor IDs in stable lexical order. Add `FName NewlyUnlockedRegionId` to `FGirlSaviorExpeditionResultReport`. An empty value means this receipt opened no region. The starting region is implicit. This is the committed state used by the [Table](CampAndRegions.md#20a--catalog-and-access). |

## Landmark transaction

1. `AGirlSaviorExpeditionRoute` resolves the authored landmark and proximity and checks that this point is the next one in the verified prefix. The encounter queues one request bound to the active hero, point and `RunId`. Recheck those identities, liveness and admitted route at end-of-update arbitration. A lethal hit wins that update and cancels the queued landmark. Repeated E and an out-of-order point issue no new candidate.
2. In `Encounters/GirlSaviorExpeditionCheckpointRuntime.cpp`, follow `QueueCheckpointResourceGatheringClaim` and `TryPublishCheckpoint`. Stage through the existing route capture path in `Expeditions/GirlSaviorExpeditionRouteCheckpoint.cpp`. For landmark one append a `ReconnaissanceLandmarkActivated` trigger to `EGirlSaviorExpeditionCheckpointTrigger`, pin its validated approach marker and stage `1/2` with no map and the final gate closed. For landmark two use `ObjectiveCompleted`. Stage `2/2`, the exact map, the open gate and objective XP together. A trigger must resolve the intended authored marker and a walkable retreat position.
3. Use the existing session checkpoint validation and `UGirlSaviorCampaignSaveSubsystem::TryCommitExpeditionCheckpoint`. Validate progression against the prior verified checkpoint and exact launch bindings. Reject a changed destination, map identity or order, skipped or regressed count, wrong marker, duplicate map, map without completion, and gate or XP mismatch. Room-arrival advances keep the Reconnaissance proof and previously committed find unchanged. Validate the map's kind, recipient region, instance and source separately from the material ledger.
4. Publish progress, gate, bag, XP and the response after verified readback of that candidate. Reuse the current hold and reconciliation for unchanged or uncertain writes with the same operation ID. A definitive rejection uses existing Camp recovery. Keep the candidate frozen across retry and suppress further grants, terminal actions and stale cues while the outcome is uncertain.
5. On Continue, resolve the same mission, map package, fixed layout binding and campaign access before admission. Rebuild the correct actor marks, bag, gate, exits and XP from the verified checkpoint and release gameplay only when the restored view agrees. A new run starts with an empty survey. Defeat and extraction use the shared encounter terminal priority once control has returned.

## Terminal settlement

Capture the ending and original bag once through `AGirlSaviorCombatEncounter::CaptureSettlement` after existing death/extraction arbitration. Use `UGirlSaviorExpeditionSessionSubsystem::TryCommitExpeditionResult` to bind the request to the active admitted mission, world, campaign and run. Before writing a new `Reconnaissance` result, match canonical objective and exact original find rows to the verified checkpoint at `2/2`. A map-free `0/2` or `1/2` result may use early exit or defeat. Only completed state permits final exit. Reject unauthorized region maps on other run types and forged, duplicated or missing map rows on Reconnaissance requests. Resolve the find through the current authorized target and the stable proof from the checkpoint. Ordinary loot can grow after that snapshot through the existing bag validation path.

| Ending | Change written by `UGirlSaviorCampaignSaveSubsystem::TryCommitExpeditionResult` |
| --- | --- |
| Early exit at `0/2` or `1/2` | Incomplete goal, full ordinary materials, no region unlock. |
| Early or final exit at `2/2` | Deliver the unique map and record its region ID in `UnlockedRegionIds` and `NewlyUnlockedRegionId` in the same generation. Credit ordinary materials as usual. |
| Defeat at `0/2`, `1/2` or `2/2` | Keep committed XP and the actual objective progress. Record the map as lost if present. Credit floor-half per ordinary material and keep region ownership as it was. |

The verified bank contains the credits, ownership, receipt, pending Camp result and cleared active checkpoint together. Use existing unchanged retry and uncertain reconciliation. Keep `RunId` plus canonical intent replay ahead of new-settlement access checks. An exact replay is `AlreadyApplied` with the original recorded outcome available under existing receipt rules. A conflicting request or a stale new run for an already open target fails. Test this after acknowledgement and history compaction as well as while the full report is pending. Reconstruct Camp cards and result presentation from the verified state after return or process restart.

## Save compatibility

- Campaign schema v13 and checkpoint revision 6 version-gate appended fields and new run, objective, find and trigger values in `Save/GirlSaviorCampaignSaveCodec.cpp` and the checkpoint archive. Existing run types keep their enum ordinals, field order and canonical intent bytes. The reader rejects Reconnaissance records in older schemas or revisions, initializes prior banks with empty neighbor unlocks and prior checkpoints with empty Reconnaissance proof, and preserves unknown-future schema refusal.
- Validate stored unlock IDs structurally and by uniqueness. Intersect them with the current catalog at access projection so an unavailable definition cannot expose a broken card. Keep committed IDs across content read and reconciliation. Retain region ownership when terminal receipts compact. Validate delivery flags, target and opened region on full receipts and keep the compacted request digest stable.
- Before any campaign-state or codec edit, retain pre-change Editor and Win64 Development readers and genuine v12 fixtures written by their respective targets. Capture a purchased Table II campaign, a revision 5 active run, and an unread report with find and localized labels. The new reader opens each with the exact existing facts and no incidental writes. Exercise upgrade on a copy by a normal transaction. The old reader must refuse a new v13 bank and leave both files byte-identical. Follow the [compatibility and text lessons](../Lessons/CampaignStorage.md#preserving-the-commit-boundary-during-failures).

## Implementation steps

- [x] Verify both checkpoint transitions and reopen in `GirlSavior.Expeditions.Reconnaissance.Persistence.CampaignTransaction`. The bank fixture covers invalid order and identity, unchanged and uncertain writes, and a later entry checkpoint. It checks the completed survey, exact map, gate, XP and run identity. `GirlSavior.Expeditions.Reconnaissance.Route.Binding` exercises the native map binding and rejects bad placement and broken retreat.
- [x] Verify all seven terminal combinations in `CampaignTransaction`. Exercise premature final exit, forged map, uncertain settlement, exact and conflicting retries, pending and acknowledged results, and replay after report compaction. Read back the banks for checkpoint state, region ownership, bag and receipt.
- [x] Run `GirlSavior.Save.Campaign.Reconnaissance.Compatibility` and the Win64 Development probe on their respective pinned v12 fixtures. Verify the supported facts and byte-identical originals, read v13 copies, and exercise v12 refusal of v13 with the pinned readers. The additional weapon-find fixture remains open.
- [ ] Run the [in-game matrix](Verification.md#scenario-matrix) on the saved route, including lethal hits during landmark activation and return, Continue at both landmarks, and a changed campaign generation during admission. See the [20B execution record](Acceptance.md#20b--landmark-checkpoints-and-map-settlement) for the automated evidence.

## Required skills

- `ue-serialization-savegames`, `save-systems` and `ue-gameplay-framework` for schema handling, verified generations, resume and return.
- `ue-cpp-foundations` and `ue-testing-debugging` for objective state, typed finds and fault-injection tests. `ue-run-tests` for focused and compatibility runs.
- `girlsavior-expedition-content-validation` for checkpoint sources resolved against published assets.
