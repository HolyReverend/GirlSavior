# Save integration with gameplay

Gameplay writes enter through the campaign owner. Use the linked feature contracts for settlement, checkpoints, and menu travel. [Step 2 foundation](ImplementationPlan.md)

## Camp and weapon search integration

- The Camp controller and Expedition Table already resolve the Camp definition and shared weapon table. Load through `UGirlSaviorWeaponProfileSubsystem::EnsureLoaded` before showing ownership-dependent cards or slot actions. Keep `ValidateLoadout` and the existing resolved row type for the launch snapshot. `TryConfirmLoadout` validates ownership, distinct entries and at least one equipped weapon, then commits the exact slot positions. Opening or cancelling a panel leaves the confirmed profile unchanged. [Weapon selection](../Weapons/WeaponLoadout.md)
- The Table copies a specific recovery offer into its confirmation modal. An unusable campaign blocks loadout editing and launch. A loadout with an uncertain write keeps the exact draft for retry. If the controller loses the draft, the Table can verify the pending bytes without issuing a fresh write.
- `UGirlSaviorExpeditionSessionSubsystem::RequestLaunch` validates the selected mission, support and weapon set, creates a `RunId` and resolves a trusted `FGirlSaviorExpeditionLaunch`. The URL carries only `CampRunId`. `ClaimLaunch` checks that the handoff belongs to the destination world. The encounter configures the route, pawn and equipment and then calls `CommitLaunch`. Keep the copied definitions and asset references in this transient handoff. [Expedition architecture](../WeaponExpeditions/ExpeditionArchitecture.md)
- The weapon-search encounter submits a settlement for extraction with or without a weapon and for defeat. The session checks the world, run and launch reward eligibility and binds the receipt to the campaign that launched the run. Credits use the admitted loot catalogue. A verified failure on a live exit keeps the bag for the next attempt. An uncertain outcome holds damage, waves, input and travel while the result panel retries the same outcome and resource map. The verified receipt publishes the warehouse credits and first-time unlock before clearing run loot and allowing Camp travel. Camp reads ownership when it rebuilds the cards. [Repeat-run contract](../ExpeditionLoot/RepeatRuns.md#run-and-save-contract)

## Terminal settlement and durable objective completion

| Operation | Integration owner |
| --- | --- |
| Exit, defeat and result dismissal | [Terminal arbitration](../ExpeditionSettlement/ReturnFlow.md) · [Atomic warehouse, unlock, receipt and dismissal updates](../ExpeditionSettlement/CampaignSettlement.md) · [Checkpoint clearing](../ExpeditionCheckpoints/CampaignTransactions.md#commit-and-retry) |
| Verified heroine evacuation | [Atomic objective receipt and bag award](../HeroineRescue/PersistenceAndLoot.md) · [Objective-complete checkpoint](../ExpeditionCheckpoints/CampaignTransactions.md#capture-boundaries) |
| Expedition XP and Camp purchases | [Receipt projection and verified purchase transactions](../HeroWeaponProgression/CampaignTransactions.md) |

Use the same verified terminal receipt for warehouse credit, unlocks, results and return to Camp. Existing receipt encodings remain readable for exact retry. Use [return and loss rules](../../GameDesign/Mechanics/Expeditions/ExpeditionReturn.md) for the player-visible policy.

## Expedition checkpoint capture in step 17

The encounter captures one consistent simulation boundary under the same bank generation. Use [triggers and arbitration](../ExpeditionCheckpoints/CampaignTransactions.md#capture-boundaries) for when to write, [route and objective data](../ExpeditionCheckpoints/RouteAndObjectives.md) for markers, doors, puzzles and loot, and [combat data](../ExpeditionCheckpoints/CombatAndRunState.md#capture-owners-and-fields) for the pawn, combatants, timers, support and upgrades. [Player save rules](../../GameDesign/Mechanics/Progression/SaveProgress.md#что-сохраняется-в-вылазке)

## Expedition restore in step 17

[Trusted resume and readiness](../ExpeditionCheckpoints/ResumeAndAcceptance.md#travel-and-readiness-handshake) owns current catalog resolution, the transient handoff, the held world and single release. [Restore dependencies](../ExpeditionCheckpoints/CombatAndRunState.md#restore-by-dependency) owns reconstruction order. A restore or failed travel may discard the transient handoff. Only a verified commit can replace a durable checkpoint, settlement or scene destination.

## Story resume and menus

The [Main Menu](../GameMenus/ImplementationPlan.md) dispatches from the verified campaign and shares user settings with the pause and scene menus.

- The visual novel system owns a stable `SceneId`, per-scene `LineId`, draft choices keyed by choice IDs and the fully presented line IDs. On save and exit, keep the position, draft and visit facts needed to restore the branch and choices. Merge read marks into permanent story progress on saved exit or completion. Rebuild the settled frame through the scene presenter. Validate lasting consequences against current campaign state in the completion transaction. [Visual novel save rules](../../GameDesign/Mechanics/VisualNovel/VisualNovelSaveAndExit.md)
- Save and return to Camp writes the scene checkpoint with `ResumeDestination = Camp`. Save and exit directly from the scene sets `Story`. Confirm replacement if the slot holds a different scene. Discarding after confirmation or choosing an authored deferral clears the matching checkpoint and sets `Camp` in one operation. Discard the live draft after the operation succeeds. Finishing commits any choices, relationships, requests, inventory debits or rewards together with the matching checkpoint clear and `Camp` destination. Preserve previous completed outcomes and any other scene's checkpoint.
- Starting or resuming an expedition keeps any deferred story point and uses `Expedition` as the saved destination. A return or defeat writes Camp and its pending report. Camp spawns by the Expedition Table with standard controls and closed drafts. Show the report first when pending and offer deferred scenes at their meeting points. Continue uses the validated destination, with the destination label and explicit recovery status supplied by the save subsystem. [Continue and pause](../../GameDesign/Mechanics/Interface/GameMenus.md)
- Leaving Camp or a direct story save waits for a required commit, keeps the current screen on failure, and offers retry. With no changes, an already confirmed Camp snapshot satisfies the exit. During expedition quit, read the last committed checkpoint and exit without capturing live combat. New Game uses the replacement contract in [Storage](Storage.md#starting-a-new-campaign). Settings follow the independent [user settings path](Architecture.md#user-settings).
