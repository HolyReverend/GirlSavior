# Relationship milestones and campaign writes

[Step 22 plan](ImplementationPlan.md) · [Story save integration](../SaveSystem/GameplayIntegration.md#story-resume-and-menus) · [Verified write rules](../SaveSystem/Storage.md#commit-once) · [Scene IDs and draft outcomes](DialogueContent.md#scene-contract)

## Proposed campaign state

Keep the rescue flag in the committed roster and introduction, trust and follow-up completion in the existing story completions. Add two fields to `FGirlSaviorCampaignStoryState` in `Story/GirlSaviorStorySave.h/.cpp`.

| Field | Default and update |
| --- | --- |
| `FGuid LioraClosenessQualifyingRunId` | Invalid initially. Store the first eligible settlement's run ID after trust. Keep it through subsequent runs and scene exits. [Settlement rules](ExpeditionQualification.md) |
| `EGirlSaviorLioraRelationship LioraRelationship` | Proposed `uint8` enum with `Undecided`, `Friendship` and `Romance`. Commit one of the last two values with the closeness scene completion. Later scenes can read the typed value independently of dialogue assets. |

Use the following ordered rules in proposed `Story/GirlSaviorRelationshipProgression.h/.cpp`. Build a projection via `FGirlSaviorLioraStoryProgress ResolveLioraStoryProgress(const FGirlSaviorCampaignState& State)`. Return the milestone, next action, meeting ID, primary scene ID and last completed personal scene ID. Expose `bool CanStartLioraStoryScene(const FGirlSaviorCampaignState& State, FName SceneId)` for starting and write-time eligibility. Both functions use the same scene rules and stable IDs. The Camp controller layers the saved checkpoint, content availability and Camp interaction context onto the projection.

| Committed facts | Stage and next action |
| --- | --- |
| Liora absent from saved roster | Omit her Stories card and personal topics. |
| Rescued | Offer introduction at Campfire. |
| Introduction complete | Offer trust at Liora by the Table. Also offer her repeatable talk. |
| Trust complete, no qualifying run | Show trust and the objective instruction. Ordinary talk remains available. |
| Qualifying run present, relationship undecided | Offer closeness at Liora. A deferred exit leaves this state in place. |
| Friendship or romance confirmed | Offer only the corresponding follow-up at Liora. Once completed, show the selected stage and completed episode. Keep ordinary talk available. |

Apply the current Camp readiness rule to entry and writes. The ready campaign must match, `ResumeDestination` must be `Camp`, and the active expedition checkpoint and pending result must be clear. A saved point can still offer recovery for its original meeting even if content lookup fails. Derive journal history from ordered committed personal completions and resolve labels from presentation metadata.

## Transactions

Expand `CommitStoryWrite` and `FGirlSaviorStoryWriteIntent` in `Save/GirlSaviorCampaignSaveSubsystem.cpp`. The active reader supplies terminal position and ordered choices, with fully shown line IDs on completion. Preserve the public `TryCompleteStoryScene` call path and exact replay behavior for one-time scenes. The new terminal repeat and defer operations also carry the previously observed point. Add `TryDeferStoryScene` beside `TryCompleteStoryScene` in the subsystem header, with typed Camp, campaign, terminal position and expected checkpoint arguments.

- Rebuild the graph from the terminal position and selected choices. Verify the reached exit, legal cascade of choices and visited read marks. Check the current campaign state with the shared rules for new effects. For a one-time completion, compare the existing canonical terminal and marks before eligibility, so an exact saved retry returns `AlreadyApplied` and a different ending is rejected.
- Trust and branch follow-up append their one-time completion. For closeness accept precisely one of the two typed drafts from the published graph. Set the enum, append the completion, merge read marks and clear the matching checkpoint in the same candidate. Reject a missing, foreign, or conflicting draft. The same check applies after resuming a saved draft.
- For the registered repeatable talk, completing merges marks and clears its matching saved point. For closeness deferral, accept the verified authored `Defer` exit and clear its matching point. Preserve previously saved read marks without adding new ones on deferral, as specified by the [reading save rules](../../GameDesign/Mechanics/VisualNovel/VisualNovelSaveAndExit.md#что-сохраняется). Both operations preserve one-time history, relationship milestones and another scene's checkpoint. When clearing the same scene point, compare the expected point captured by that visit. Return `NoChange` when the operation has no persisted effect.
- Save-and-return remains a checkpoint write. Confirm replacement before overwriting a different scene's point. Confirmed discard clears only the expected point. Preserve the Step 21 semantics for preflight failure, retained exact candidate on uncertain writes, stale visits and retry. Close the reader and publish revised offers after an accepted write or established no-op.

## Compatibility, validation and checks

- Bump `UGirlSaviorCampaignSaveGame::CurrentSchemaVersion` to 15 and extend both reads and structural checks in `Save/GirlSaviorCampaignSaveCodec.cpp`. Require the two new fields to have their defaults in v14 and earlier. Preserve v14 checkpoints, read marks, introduction completion and the bank format. Add the defaults to `IsEmpty`. Check legal enum values and milestone ordering. Trust requires introduction, a populated qualifying run requires trust, a committed branch requires that run and the closeness completion, and each completed follow-up requires its matching branch. Keep authored line resolution out of bank selection. A stored run ID remains valid as evidence after its receipt moves to history.
- Pin a genuine pre-change v14 Editor and Win64 Development reader and matching content. Capture bank pairs for intro in progress, intro completed, deferred intro with an active expedition, and unread result. Confirm the baseline can open them. Verify byte-identical open in v15, a partner-bank write on the first successful mutating operation, and rejection of the newer bank with both files preserved by the v14 reader. Existing supported older fixtures and their source versions still apply.
- Add `GirlSavior.Save.Campaign.Relationships.Progression`, `GirlSavior.Save.Campaign.Relationships.Writes` and `GirlSavior.Save.Campaign.Relationships.Compatibility` in `Tests/StoryCampaignTests.cpp` or its focused companion. Assert old intro → trust, bad ordering rejected, save after a choice does not set the enum, explicit outcome lands once, later conflicting replay is rejected, deferral preserves availability, and a foreign saved point survives repeat or defer. Inject failed and uncertain storage and compare the bank generation, journal facts and draft before and after reconciliation. Exercise an exact end-of-scene retry and a stale action from a different campaign.

## Required skills

- `game-quest-narrative-architect` and `dialogue-systems` for transitions, stable scene identities and validated drafts.
- `ue-serialization-savegames` and `save-systems` for v15, fixtures and verified retries.
- `test-driven-development`, `ue-testing-debugging` and `ue-run-tests` for focused save and state regression checks.
