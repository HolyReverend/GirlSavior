# Camp construction persistence

[Implementation plan](ImplementationPlan.md) · [Purchase rules](PurchaseRules.md) · [Campaign storage contract](../SaveSystem/Storage.md#commit-once)

## Saved state and mutation

The verified campaign owns building levels. Add reflected `FGirlSaviorCampBuildingLevels CampBuildings` to `FGirlSaviorCampaignState`, with `uint8 ExpeditionTableLevel = 1` and `uint8 LivingShelterLevel = 0`. Add reflected `TArray<FGirlSaviorCampConstructionPurchaseRequest> CampConstructionPurchaseReceipts`. Each receipt stores the applied request. The two available transitions bound this array to two entries.

Define the request in `Camp/GirlSaviorCampConstruction.h` with `FGuid CampaignId`, `FGuid OperationId`, `EGirlSaviorCampBuilding Building`, `uint8 ExpectedCurrentLevel`, `uint8 TargetLevel` and `TArray<FGirlSaviorMaterialAward> ShownCost`. One explicit confirmation creates one operation ID. Canonicalize the positive, distinct cost rows in stable material-ID order. Compare intent by all request fields and cost by material ID and count. Pin the historical schema 12 transitions and cost invariants if future tuning changes live offers.

Add `TryCommitCampConstructionPurchase(const UGirlSaviorCampDefinition& Camp, const FGirlSaviorCampConstructionPurchaseRequest& Request, FText& OutError) -> EGirlSaviorCampaignCommitResult` in `Save/GirlSaviorCampaignSaveSubsystem.h/.cpp`. Reuse the production rank purchase and bank writer as the implementation references.

1. Require the current campaign ID and a structurally valid request. If the operation ID is in a committed construction receipt, return `AlreadyApplied` for the same intent and `Rejected` for conflicting intent. Handle this before checking present affordability or the current level.
2. Resolve a pending write via `ResolvePendingForCommand`. Match `ECampaignWriteKind::CampConstructionPurchase` and the full frozen request for exact retry. Conflicting reuse is rejected. An unresolved storage outcome blocks another write. If reconciliation adopts a different command, refresh from the adopted snapshot and re-confirm from updated data.
3. For a new purchase require a ready campaign, Camp resume destination, no active expedition checkpoint and no pending expedition report. Re-evaluate the authoritative offer against the current verified roster, level and warehouse. Reject altered prices or levels, missing rescue, unknown offer, invalid catalog and insufficient stock. The controller also verifies the active Table page and current Camp world before dispatch.
4. Copy `GetCommitBase()`, apply the debit, remove zero warehouse entries, write the purchased level and append the intent. Use the existing campaign content validation and `BeginCommit` with the construction write kind. The candidate must pass codec validation and the existing exact readback before publishing.
5. On `Applied` or `AlreadyApplied`, project from the current committed snapshot for the same campaign. Publish a live purchase cue once for the operation that advanced the level. An exact replay or a restarted session can confirm the saved state without replaying the cue. On `FailedUnchanged` or `Uncertain`, keep the frozen request for retry and render the old verified state until reconciliation. Show a localized failure for a definitive rejection. [Table lifecycle](TableAndCamp.md#interaction-and-feedback)

## Compatibility

Update `Save/GirlSaviorCampaignSaveGame.h` and `Save/GirlSaviorCampaignSaveCodec.cpp` from campaign schema v11 to v12. Extend the existing reader. The v1–v11 migration initializes Table I, absent Shelter and empty construction receipts in memory. Loading alone leaves both files untouched. The first verified mutation writes v12 to the partner bank. Preserve the GSAV envelope, expedition history and digests, and checkpoint revision 5.

Validate before applying any bank. Accept only the defined building levels. For each v12 purchased level require exactly one matching, well-formed receipt for that campaign and transition. Each receipt must agree with the saved level, have a valid distinct operation ID and a canonical valid cost for that transition. Require pre-v12 inputs to have the default construction state. The migration preserves warehouse balances, loadout, progression, rescues, unread reports and active checkpoints. A genuine v3 rescue remains eligible through its saved roster. It earns no recreated rescue reward or objective receipt.

Before any writer changes, pin a runnable v11 reader built from the starting revision and record its fingerprint. Retain isolated copies of real v11 banks for an acknowledged Camp profile with Liora rescued, a live Gathering checkpoint and an unread terminal report. Inspect the retained step 18D bank pairs for Gathering and capture the rescue case with the old reader if needed. Extend the genuine v3 fixture in `GirlSavior.Save.Campaign.Rescue.V3Migration` to exercise the construction gate. Retain original bytes and record paths in the execution record. [Step 18D bank evidence](../ResourceGathering/Acceptance.md#18d-execution-record)

## Implementation steps

- [x] Extend `Tests/CampaignSaveTests.cpp` under `GirlSavior.Save.Campaign.Construction` using the existing injected storage fixture. Cover purchase and cold reopen, both orders, missing material, stale or changed request, wrong campaign, duplicate ID with changed intent, fresh ID for an already bought level, unread result and active checkpoint. Assert exact debit, level, receipt count, generation delta and untouched unrelated resources.
- [x] Compile the tests against the pre-change baseline, then build the schema and writer changes and run the focused suite. Verify one generation advance per new purchase and zero for repeats or rejected commands.
- [x] Inject a write that leaves the old bytes, a partial write and unreadable write outcomes both with and without a complete candidate. Verify that the old snapshot remains authoritative while uncertain. Exercise exact retry, a competing attempt, explicit recovery and fresh open from both complete outcomes.
- [x] Use genuine v11 fixtures to verify read-only opening and v12 migration on purchase, acknowledgement and a following checkpoint write. Reject invalid levels and inconsistent receipts. Replay the paid operation through local disk slots in a new Editor process. Verify the pinned v11 reader refuses the mixed pair and preserves both SHA-256 hashes.

[19B execution record](Acceptance.md#19b-atomic-purchases-and-compatibility)

## Required skills

- `ue-serialization-savegames` for reflected state, dual-bank validation, migration and compatibility. Read the [campaign storage lessons](../Lessons/CampaignStorage.md#preserving-the-commit-boundary-during-failures).
- `ue-testing-debugging` and `ue-run-tests` for fault injection and genuine fixture checks.
