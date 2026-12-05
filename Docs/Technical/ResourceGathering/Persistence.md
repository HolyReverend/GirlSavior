# 18C · Checkpoint completion, Continue and terminal settlement

[Step 18 plan](ImplementationPlan.md) · [Mission and rewards](MissionAndRewards.md) · [Step 17 route snapshots](../ExpeditionCheckpoints/RouteAndObjectives.md)

## Save identity and owners

Paths in the table are relative to [GirlSavior/Source/GirlSavior](../../../GirlSavior/Source/GirlSavior/).

| Owner | Implementation |
| --- | --- |
| `Progression/GirlSaviorExpeditionSettlementTypes.h`, `Encounters/GirlSaviorCombatEncounter.cpp`, `Expeditions/GirlSaviorExpeditionSessionSubsystem.cpp` | Append result type `ResourceGathering` and objective kind `OpenMarkedCaches` to their enums. Map the admitted mission to this pair for launch, Continue and terminal capture. Use the spec's objective ID and `TargetCount = 2`. Validate `CurrentCount` from `0` to `2` and require `bCompleted == (CurrentCount == 2)`. Keep the old enum values and intent digest unchanged. |
| `Save/GirlSaviorExpeditionCheckpoint.h/.cpp`, `Expeditions/Loot/GirlSaviorExpeditionLootTypes.h` | Use checkpoint record revision 5 for the new loot marker and canonical posted award batch. Append the new bounded values behind the record-version check, keeping the old field order and readers for revisions 1–4. Old records default to empty gathering state. The cache list already records resolved awards and opened flags, and the route snapshot already records gate and marker state. |
| `Save/GirlSaviorCampaignSaveCodec.cpp`, `Save/GirlSaviorCampaignSaveGame.h` | Use campaign schema v11 for banks that can contain the new checkpoint and settlement types. Read v1–v10 by their current rules. Reject gathering records inside pre-v11 banks and use the existing future-schema refusal so a v10 build leaves the new bank untouched. Retain the current receipt hash format for established run types. |
| `Save/GirlSaviorCampaignSaveSubsystem.cpp`, `Expeditions/GirlSaviorExpeditionRouteCheckpoint.cpp` | Validate the gathering checkpoint against the trusted mission, route and bag owners during readmission. Extend the advance check for objective award attribution, then use the existing verified A/B write, Continue and settlement paths. |

## Completion boundary

1. The early cache is an ordinary claim. Show `1/2` immediately and let the next qualifying room arrival snapshot capture it. A resume of an earlier generation may restore that cache to unopened. On early extraction, settle the current bag and `1/2` even when no later room checkpoint has been taken.
2. Queue the valid shared-cache interaction in `AGirlSaviorCombatEncounter`, tied to the active hero, cache and `RunId`. Recheck those identities, the first claim and eligibility at the existing end-of-update checkpoint arbitration. A lethal hit before the queued claim is accepted leaves the second cache unclaimed. The regular defeat settlement handles the current bag and earned XP. Once verified completion is live, a later defeat records the completed goal and uses standard loss rules.
3. Use `TryStageResourceGatheringCompletion` to create the full loot candidate before modifying live state. Stage the shared cache's opened bit and base awards, the posted bonus and applied objective marker, `2/2`, objective XP and the open final door in the same `ObjectiveCompleted` candidate. The saved marker belongs on the shared side with a safe inward retreat. `StageRouteCheckpoint` already stages XP in the candidate. Validate all changes before the door or any live award becomes visible.
4. Commit through `TryPublishCheckpoint` and `TryCommitCheckpoint`. Keep the same candidate and operation ID if the write is unchanged or uncertain. Reuse the existing hold, retry and recovery. Once verified, project the accepted loot, cache lid, goal, gate, navigation and live XP exactly once. Publish the cache and objective feedback once for that live transition. A restart of the already verified snapshot quietly rebuilds the same state.
5. Connect terminal settlement to the new run kind and `DescribeObjective`. Early extraction is legal at `0/2`, `1/2` or `2/2`. Final extraction requires `2/2` and its available point. Both exits credit all current materials. Defeat credits floor-half per material and retains earned XP. The pending report and warehouse change share the existing `RunId` settlement boundary. [Settlement contract](../ExpeditionSettlement/CampaignSettlement.md) · [Return rules](../../GameDesign/Mechanics/Expeditions/ExpeditionReturn.md#что-переносится-в-убежище)

## Restore and validation

- Resolve the same saved mission, world, fixed layout binding and seed-independent room IDs before accepting a snapshot. Admit the recorded checkpoint marker and doorway side, then restore the route, gate, bag, XP and available Interact targets before releasing control. Rebuild the resolved final cache draw even if it is still closed.
- Enforce `0/2` = both targets closed, `1/2` = early opened and shared closed, `2/2` = both opened plus the exact posted bonus marker and final gate open. The final cache can be opened in a saved record only in the completed state. Reject wrong run, mode, objective, actor IDs, mismatched award batch, a result outside the eligible pool, a changed draw when advancing the same run, open-gate/incomplete state and corrupted quantities.
- Reconstruct the bag via `TryRestoreRunLoot` from the saved combat awards, opened caches and the posted bonus. In the campaign checkpoint advance check, account for the difference between the previous and proposed opened sources as well as the objective award. A core from the shared cache and a core from the mission each count once. Preserve Step 17's matching snapshot, stable identity, retry and terminal priority rules. [Commit boundary lessons](../Lessons/CampaignStorage.md#preserving-the-commit-boundary-during-failures)
- The completion landmark uses the shared room's authored entry transform at the final gate. The route checks walkable floor and local retreat before staging the objective checkpoint and again before restoring any checkpoint. Restore resolves the final cache's saved draw against the authored loot definition.

## Implementation checks

- [x] Add gathering persistence cases under `GirlSavior.Expeditions.ResourceGathering` for `0/2`, `1/2` on later room arrival, completed with final chest unopened, and a later generation with the final chest opened. For the last case, return from the chest and enter a previously unvisited room on the other branch. Test resuming a generation before an unsaved claim and repeating the claim in the resumed run. Assert bag, XP, target progress, saved unique, gate and live feedback behavior in the native fixtures.
- [x] Inject unchanged and uncertain writes and verify the same candidate and the already-applied retry. Check repeated Interact, earlier-bank restore and same-update death. Validate old and new mode-kind combinations, counts, sources, gate and bag. [18C evidence](Acceptance.md#18c-execution-record)
- [x] Read genuine Step 17 v10 profiles, including a previous active checkpoint and a pending report. Round-trip a new gathering checkpoint and pending result through the real backend. The pinned pre-change reader displayed the future-version response for a copy of the v11 banks and both file hashes matched. [18C evidence](Acceptance.md#18c-execution-record)
- [x] Run the [Automation command](Acceptance.md#execution-and-evidence) for the new filter and `GirlSavior.Save.Campaign.Checkpoints`, `GirlSavior.Save.Campaign.SettlementRetry`, `GirlSavior.Save.Campaign.SettlementValidation`, `GirlSavior.ExpeditionCheckpoints` and `GirlSavior.Camp.Results`. The final `GirlSavior.` run includes every listed test.

Pass `-GirlSaviorGatheringV10ActiveDir=<Step 17 active bank directory>` and `-GirlSaviorGatheringV10ReportDir=<Step 17 report bank directory>` to exercise the two historical profiles. The 18C runner uses the original 17A physical witness and the unread bank from 17E `FixedCold05`. Use `-GirlSaviorGatheringV11FixtureDir=<output directory>` to keep the new test banks for the older-reader check. The active v11 checkpoint and pending v11 result are in separate banks of that pair.

## Required skills

- `ue-serialization-savegames` and `ue-gameplay-framework` for snapshot ownership, verified writes, Continue and return travel.
- `ue-testing-debugging` and `ue-run-tests` for serialization, bank fault, retry and compatibility verification. `girlsavior-expedition-content-validation` for checkpoint sources resolved through the saved mission.
