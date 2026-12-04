# Checkpoint data and campaign transactions

[Step 17 plan](ImplementationPlan.md) · [Campaign storage](../SaveSystem/Storage.md) · [Save integration](../SaveSystem/GameplayIntegration.md#expedition-checkpoint-capture-in-step-17)

## Files and data

Paths in the table are relative to [GirlSavior/Source/GirlSavior](../../../GirlSavior/Source/GirlSavior/). New names in this package are proposed.

| File | Work |
| --- | --- |
| `Save/GirlSaviorExpeditionCheckpoint.h/.cpp` | Add the versioned `FGirlSaviorExpeditionCheckpoint` and validation for its typed owner records. Keep record types free of live object references and world-dependent validation. |
| `Save/GirlSaviorCampaignSaveGame.h`, `Save/GirlSaviorCampaignSaveCodec.cpp` | Add the optional active checkpoint to `FGirlSaviorCampaignState`. Use a reflected presence flag and value or an equivalent serialization path proven by round-trip tests. Advance to schema v10 if v9 is still current at implementation. |
| `Save/GirlSaviorCampaignSaveSubsystem.h/.cpp` | Add `TryCommitExpeditionCheckpoint`, taking expected campaign ID, base generation, operation ID and the frozen checkpoint. Extend `TryCommitRescueObjective` with the staged completed checkpoint and `TryCommitExpeditionResult` with atomic checkpoint removal. Reuse the current verified write and exact-candidate verification paths. |
| `Tests/CampaignSaveTests.cpp` | Extend the existing slot-store fault and migration tests. Add a focused checkpoint suite for owner-record validation and integrated capture/restore. |

The checkpoint carries a record version, original `RunId`, mission ID and mode, destination identity, route/catalog revisions, checkpoint ID, trigger, stable marker identity and display label key. Include launch-resolved configuration, route, room visits and entry-capture facts, gate/objective state, loot and the hero/combat/support/upgrade records. Use stable IDs and finite numeric values. Bind a checkpoint to the bank campaign and check cross-record relationships. Keep the saved label separate from the marker identity. See [route fields](RouteAndObjectives.md) and [runtime fields](CombatAndRunState.md).

Enforce the existing envelope and 16 MiB limit. Bound variable-size sections by admitted content/runtime caps and validate count limits before allocating checkpoint-specific decoded collections. Reject duplicate IDs, broken references, non-finite transforms/durations, invalid enum values, impossible phases and conflicting bag, XP, objective or gate state. Use deterministic comparison of typed values for the same operation. Retain the existing encoding and replay rules for historical intents. Extend shape checks in `HasValidCampaignValues` and do catalog resolution after selecting the newest structurally valid bank. A missing required asset on that bank reports a content error and preserves both banks.

- A v1–v9 campaign starts with no active expedition. Loading, migration preparation and content validation leave its original bytes intact. The next verified mutation writes the new schema. Keep Camp, unread terminal reports, purchase receipts, ownership, sparse weapon slots, XP and mirrored history readable. When Stage 21 adds a story point, preserve it across expedition writes.
- `ResumeDestination = Expedition` requires exactly one valid active checkpoint for an unsettled run and no unread terminal result. A Camp destination has no active expedition checkpoint. Reject conflicts with both recent and archived terminal receipts. Bind any completed rescue checkpoint to the exact campaign rescue receipt and award batch.
- Include all active data in the campaign candidate. The existing history archive remains the owner of terminal retry digests. Checkpoint history is limited to the A/B banks.

## Capture boundaries

Coordinate through `AGirlSaviorCombatEncounter` and its existing terminal and end-of-update paths. Freeze the owners at one simulation cut, after all relevant damage and accepted effects have resolved. Queue input requests and collect staged values before a gated transition. Terminal outcome arbitration retains the existing lethal-damage priority, the extraction check before rescue verification and the same-frame full-charge rule. A normal kill or pickup can satisfy the existing main objective. In that case the objective transition requests the checkpoint and includes all its effects. A terminal result supersedes a room-entry checkpoint.

| Trigger | Capture and publication |
| --- | --- |
| Initial launch | After actual route readiness, admitted sources, initial cache awards, pawn and resolved equipment are ready, with gameplay held. Commit before opening encounter input, AI or waves. The initial room counts as visited and covered by this checkpoint. |
| First accepted room entry | Use the exact incoming opening and safe marker after valid arrival, with that visit in the snapshot. Re-entry to a handled room and visits during `Charging` or `AwaitingCommit` schedule no write. Keep visit facts for cues separately from entry checkpoint eligibility. |
| Before rescue activation | Prepare the inactive portal state with zero charge, current prerequisites and nearby threats. Commit it before starting charge. Capture the portal marker. |
| Main objective complete | Capture the authored completion marker and coherent post-objective state. Bundle rescue ownership, the objective receipt and the completed checkpoint in the same bank. For ordinary objectives keep the staged completion locked against fresh effects or retries until commit resolves. |

A same-update room arrival and higher-priority objective checkpoint coalesce into the objective record, including the accepted visit. When an entry write is definitively unchanged, keep the old marker visible. The same candidate can be retried while held. If gameplay resumes from that failure, keep the entry eligible for capture at a new valid arrival to that room. Room visits suppressed during rescue still update navigation and do not generate a retroactive checkpoint on an ordinary return. Record the eligibility facts when a later checkpoint captures that history.

## Commit and retry

- A fresh launch requires no other active run. An advancement requires the same campaign and active run plus the expected verified generation. An exact retry of the currently committed checkpoint matches its operation ID and canonical contents and returns its verified outcome. Reject conflicting reuse, older requests and callbacks from another world, run or attempt. An exact old rescue receipt can confirm ownership and awards without replacing a newer checkpoint.
- Route writes through the existing single-writer candidate, inactive-bank write, read-back and publication. Hold effects and the previous displayed marker while the result is uncertain. Retry the frozen request through the existing pending-write verification. A known unchanged candidate can be retried according to the existing storage protocol. Never recapture or allow another write while an uncertain candidate remains.
- Launch, rescue activation and objective completion stay gated at a failure. Expose a retry or the existing recovery path. After a successful write, apply its live projection once. If a process stops after the candidate reaches the disk, a fresh process reconstructs from that same complete generation.
- Successful settlement from the matching active run clears the checkpoint, writes the result, credits, unlocks and XP and sets the Camp destination in the same candidate. Retrying exact settlement or retrying travel cannot resurrect the checkpoint or credit the warehouse a second time. Direct fixture and legacy settlement paths keep their admitted behavior. A pause exit waits for any pending write to classify and leaves the committed destination and generation intact.
- Checkpoint advances keep the previous bag and resolved cache awards. Compare each new rescue or cache award against the previous bag plus the actual awarded quantity. Settlement checks the original terminal bag against the saved bag before applying the ending's loss rules. This preserves existing contents when an award shares a material ID with earlier combat loot.

## Implementation checks

- [ ] Before advancing the schema, use the v9 Editor and packaged binaries to create genuine mode-matched bank pairs and history in isolated profiles, or use retained matching evidence. Keep one v9 reader for the compatibility check. Round-trip a complete payload and reject malformed shape, missing links, future schema and a wrong-run/stale checkpoint. Exercise the retained banks through read, first verified v10 write and independent reopen. Check the v9 reader against the new bank and compare both banks' bytes before and after rejection.
- [ ] Inject a failed checkpoint write, a torn bank, failure of read-back after disk success, duplicate retry and restart before live projection. Assert bank generations, marker display and one rescue/settlement credit. Retain an older good checkpoint until a replacement is verified.
- [ ] Measure snapshot size beside a large migrated campaign. Record capture, encode, physical write, read-back/validation, paused span and cold load separately on the real Win64 backend. Use an ordinary save and the densest supported live snapshot. If storage stalls active play, move platform byte I/O behind the existing boundary while keeping UObject work and publication on the game thread. [Storage and latency](../SaveSystem/Storage.md#record-format) · [Previous measurements and failure cases](../ImplementationLessons.md#preserving-the-commit-boundary-during-failures)

## Required skills

- `save-systems` and `ue-serialization-savegames` for schema and failed-write contracts.
- `ue-cpp-foundations` for value records and reflection. `ue-async-threading` if verified storage measurements require byte I/O changes.
- `ue-run-tests` and `ue5-performance-packaging` for regression tests, older builds and physical backend measurements.
