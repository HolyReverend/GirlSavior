# Story checkpoint and campaign completion

[Step 21 plan](ImplementationPlan.md) · [Story save contract](../SaveSystem/GameplayIntegration.md#story-resume-and-menus) · [Campaign storage](../SaveSystem/Storage.md#commit-once) · [Player-facing exits](../../GameDesign/Mechanics/VisualNovel/VisualNovelSaveAndExit.md)

## Data and ownership

Campaign schema v14 adds `FGirlSaviorCampaignStoryState Story`. The GSAV envelope and expedition checkpoint revision retain their existing formats. [Campaign state](../../../GirlSavior/Source/GirlSavior/Save/GirlSaviorCampaignSaveGame.h) · [Story payload](../../../GirlSavior/Source/GirlSavior/Story/GirlSaviorStorySave.h)

| Value | Owner and meaning |
| --- | --- |
| Optional story checkpoint | `FGirlSaviorStoryCheckpoint` owns `SceneId`, `CurrentLineId`, ordered selected choice row IDs and typed visit facts. For the introduction the snapshot contains the committed rescue fact. Store IDs and facts sufficient to rebuild the current frame and choices. |
| Permanent read marks | Scene ID and line IDs fully presented in a successfully saved or completed visit. Merge by key. The live reader owns new marks until a verified write. |
| Completed scene outcome | The stable once-per-campaign occurrence `C01_M01` records the introduction plus the canonical completion input needed for exact replay. Step 22 can read this fact to offer the personal episode. |

Use the checkpoint as a Camp meeting-point offer when `ResumeDestination = Camp`. An active expedition retains a deferred story checkpoint alongside its own verified checkpoint and uses `Expedition`. Keep the reserved direct `Story` destination for Step 24. A pending result keeps precedence on Camp entry. Expedition launch, updates, rescue, settlement and acknowledgement carry the story block through.

Use the committed `RescuedHeroineIds` roster for the introduction's rescue predicate. Normal evacuation adds Liora to this roster through the verified rescue write. This also admits genuine older campaigns with a saved Liora and no dedicated rescue receipt, and deliberately provisioned roster fixtures or cheat profiles. The separate receipt predicate still governs expedition objectives and their rewards. [Legacy rescue ownership](../HeroineRescue/PersistenceAndLoot.md#campaign-write-contract)

## Transactions

[UGirlSaviorCampaignSaveSubsystem](../../../GirlSavior/Source/GirlSavior/Save/GirlSaviorCampaignSaveSubsystem.h) owns the typed story operations. It checks the campaign ID and validates the requested position and read marks with the saved dialogue tables. A replacement receives the exact previously displayed checkpoint. The save owner retains the whole accepted intent for retry and reuses the ordinary partner-bank verification. Results use the existing commit result enum and localized status.

| Operation | Single verified change |
| --- | --- |
| `TrySaveStoryCheckpoint` | Store the checkpoint and merge fully presented marks, set destination to Camp. Compare the expected prior checkpoint when replacing. If a different scene is already saved, surface its name and request explicit confirmation before building the replacement candidate. Cancel keeps both states as they were. |
| `TryDiscardStoryCheckpoint` | Clear the matching checkpoint and set Camp when persistence is needed. Leave prior read marks and completion outcomes intact. A different checkpoint is preserved. An authored defer can use the same operation when a later scene introduces that exit. |
| `TryCompleteStoryScene` | Check an exact durable replay before current eligibility. A new introduction requires the verified rescue fact and an eligible terminal draft. Record the one-time outcome, merge read marks and clear the matching checkpoint in the same commit with Camp as destination. Reject conflicting reuse of the occurrence. |

Validate a ready campaign, Camp context, the current rescue prerequisite for completion and content-backed request shape at the story boundary. A save request carries the checkpoint and marks from the accepted scene position. A completion request carries the terminal identity, canonical draft and marks. Before publishing, the subsystem checks the candidate and compares the read-back bytes. Keep the scene foregrounded while a write is pending and reject a stale completion from another campaign, world or visit. An exact recovered write can close the scene once. A confirmed unchanged failure offers retry with the same intent. If bank preflight could not start a write, retry preflight. After an uncertain write attempt, retain the exact candidate and keep competing commits and exit pending until the storage owner reconciles it.

On cold resume, pass the saved checkpoint to `FGirlSaviorStoryCheckpoint::RestoreDialogue`. The runner rebuilds the branch from its known facts and ordered choices. It also tracks the lines reached by the draft so a write cannot add marks from the other branch. The save subsystem rechecks current campaign eligibility at completion. In 21C, show a reason when the saved position or completion is unavailable. Offer confirmed discard against the exact saved checkpoint, and offer restart when the entry can be opened.

## Compatibility and failure controls

- Before codec changes, capture genuine v13 Editor and Win64 Development inputs and retain runnable matching v13 readers with their paths and fingerprints. Pin the Editor module with its compatible engine and the complete packaged game with its matching cook. Include a rescued Camp, an active expedition and an unread result. Read the v13 input in its matching execution mode before migration. Reuse retained inputs only after verifying their provenance and starting state.
- In [GirlSaviorCampaignSaveCodec.cpp](../../../GirlSavior/Source/GirlSavior/Save/GirlSaviorCampaignSaveCodec.cpp), dispatch the v14 schema and require an empty story block on earlier supported records. Validate the new block's structure during bank selection. Resolve authored IDs after choosing the highest verified generation so an unavailable scene position remains recoverable from Camp. Keep the existing rules for future schema, damaged or unavailable partners and duplicate generations.
- A cold v13 open leaves both files unchanged. First successful v14 write updates the partner bank and preserves rescue, roster, loadout, construction, region flags, inventory, results and any active expedition data. A pinned v13 reader must report a newer record and preserve both files. Use the current schema constant for the *output* version checks in [ReconnaissanceCompatibilityTests.cpp](../../../GirlSavior/Source/GirlSavior/Tests/ReconnaissanceCompatibilityTests.cpp). Keep its v12 inputs.
- Add `GirlSavior.Save.Campaign.StoryCheckpoint`, `GirlSavior.Save.Campaign.StoryCompletion` and `GirlSavior.Save.Campaign.StoryCompatibility` in `Tests/StoryCampaignTests.cpp`. Cover saves and discard with prior marks, another scene's checkpoint, wrong campaign, missing rescue, a duplicate or conflicting completion, one generation per verified operation, interrupted or uncertain write reconciliation, and cold reopen with active expedition or pending result. Extend the existing bank fault and isolation fixtures used by [CampaignSaveTests.cpp](../../../GirlSavior/Source/GirlSavior/Tests/CampaignSaveTests.cpp).

## Required skills

- `ue-serialization-savegames` and `save-systems` for the additive format, recovery and same-target fixtures.
- `game-quest-narrative-architect` and `dialogue-systems` for frozen visit facts, current completion eligibility and stable authored IDs.
- `ue-testing-debugging` and `ue-run-tests` for isolated transactions and migration coverage.
