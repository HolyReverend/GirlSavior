# Teaching completion and Continue

## Player rule

Liora's first Table departure uses the shared runtime generator. Its mandatory opening teaches Pursuer, Shooter and Charger on a protected route with open forward passages. The campaign earns lesson completion when it verifies a checkpoint from that run after all three introductory waves have spawned. Reaching the hub or having a wave reserved is insufficient evidence. Existing retreat and bypass paths stay available. Retreat, defeat, or closing the game before this checkpoint does not advance the lesson. The three rooms precede the hearth and a separate 12 m early exit. A future departure generates again even if this run ends without a rescue. A player who rescues Liora on the first attempt can finish the campaign objective in that attempt. Existing access still closes her rescue card once she is rescued.

## 28B · Verified checkpoint transaction

1. `UGirlSaviorExpeditionSessionSubsystem::TryCommitCheckpoint` is the trusted boundary. From the admitted teaching launch, require the ordinary campaign, a Table revision 4 runtime route or an existing authored lesson, a non-initial checkpoint and every authored lesson room ID in `Checkpoint.Combat.Wave.ServedIntroductionRoomIds`. This set comes from waves that committed through the existing scheduler. Scope it to the admitted RunId and mission. The Development clone, older generated fixtures, puzzle witnesses and fallback routes do not complete the lesson.
2. Add `CompletedExpeditionTeachingMissionIds` to `FGirlSaviorCampaignState` as a bounded set of mission IDs. Use campaign schema 18. Older envelopes load with an empty set. Validate the stored collection and leave checkpoint format and identities intact. Pass `bCompletesExpeditionTeaching` from the expression at the session boundary into `TryCommitExpeditionCheckpoint`, defaulting to false for other callers. Apply the mission ID inside the same candidate bank as the verified checkpoint. An uncertain write and its exact retry retain the current bank and retry behavior. An old campaign without recorded evidence gets the generated teaching sequence on its next new eligible attempt.
3. Add focused Automation within the existing save and launch suites for blank state, incomplete intro sets, the initial checkpoint, a successful verified capture, restart, exact retry, and a rejected write. Confirm the marker remains after terminal settlement and does not migrate from older unstamped saves. Validate that Step 27 leaves ordinary campaign storage untouched.

## Continue

`RequestResume` keeps resolving the mission identity and access, then uses the stored destination, assembly catalog and checkpoint state. Resume uses that record even when the current card would choose another route. Retain the baseline and puzzle assembly assets and catalog revisions accepted by the existing checkpoint reader. To roll back a card, change only its departure policy to `Authored` and retain its lesson rooms and catalog reference. A current authored lesson can still earn campaign credit during that rollback. Active authored and generated checkpoints continue from their recorded run and entry.

## Required skills

- `girlsavior-onboarding` for the evidence and interruption rule.
- `ue-serialization-savegames`, `test-driven-development`, `ue-testing-debugging` for checkpoint commit, migration and restart evidence.
