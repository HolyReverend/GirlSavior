# Camp weapon selection and expedition handoff

[Architecture](WeaponArchitecture.md) · [Data and combat](WeaponDataAndCombat.md) · [Expedition Board design](../../GameDesign/Mechanics/Camp/ExpeditionBoard.md)

W3 implements the table editor, weapon-profile persistence and authenticated handoff. [Verified W3 results and playtest entry point](ImplementationPlan.md#w3-execution-record--2026-11-25)

## Profile and persistence

Camp loads through `UGirlSaviorWeaponProfileSubsystem` on the existing `UGameInstance` after resolving its weapon table. The facade exposes the campaign's `GetConfirmedLoadout()` and `GetUnlockedWeaponIds()`. A fresh regular campaign owns `Pistol` and equips it in slot 1. The other two positions start empty.

The campaign subsystem writes the ordered slots on explicit confirmation to its verified A/B store. An unchanged confirmation does not write. On failed verification the editor retains the draft and the Table previews show the last verified set. While a write is uncertain, the player can retry the same draft and launch remains unavailable. The Table presents an explicit recovery offer when storage supplies one. [Campaign storage](../SaveSystem/Storage.md)

Legacy import normalizes invalid choices and preserves valid positions, including empty slots. The campaign validates its confirmed slots against the catalog. A missing required row or an invalid draft returns its reason. The confirmed set is independent of the support pair and of whether the next launch succeeds. [Legacy import](../SaveSystem/Storage.md#import-the-weapon-only-profile)

## Weapon page at the table

Extend `AGirlSaviorCampPlayerController`'s existing page flow and use `UGirlSaviorWeaponLoadoutWidget` in `Camp/GirlSaviorWeaponLoadoutWidget.{h,cpp}` with `/Game/Blueprints/Camp/UI/WBP_WeaponLoadout`. The table uses its existing interaction target. Add «Набор оружия» on both the missions and preparation views in `WBP_CampPreparation`, and three read-only slot previews on preparation. Present the weapon page in the same managed Camp modal, with one input owner and explicit focus. Remember which view opened it, and keep the original mission and support draft while navigating.

```text
E at table → Missions ↔ Preparation
                 ↓           ↓
                  Weapon loadout
          Confirm or Back → opening view
```

1. On entering the page, copy the confirmed three positions into a draft owned by the Camp controller. Display cards ordered by `DisplayOrder` and ordered slots labeled `1`, `2`, `3`. A card shows icon, name, description and lock reason for unavailable weapons. The widget sends intents only and never writes profile state.
2. Select an owned card, then select a slot. If the card is outside the current draft, assigning it fills the empty slot or replaces its occupant. A card already in another slot moves to an empty destination, or swaps positions with the occupied destination. Selecting its own slot changes nothing. Each filled slot has «Убрать». An empty intermediate draft is allowed. The page offers click and keyboard focus navigation with Enter/Space activation.
3. «Подтвердить» is active only when the draft is valid and has at least one weapon. On activation the controller revalidates ownership, uniqueness and rows, then commits via the subsystem. After success, refresh the previews in the parent panel. Both confirmation and Cancel/Esc return to the opening view and focus its weapon action. Cancel/Esc and closing the Table discard ordinary drafts. A draft awaiting uncertain write verification remains available for the same retry. A successful confirmation survives going back, closing the Table, changing mission, and victory or defeat.
4. «Отправиться» uses the committed profile and the existing Camp rule of two distinct offered support cards. While a launch is pending, block ambiguous UI actions and repeated requests using the existing guard. A rejected launch displays a reason and re-enables the appropriate controls. The Camp controller retains UI-only modal behavior and restores the existing gameplay input/focus on exit. Bind button actions once and detach delegates when the screen is destroyed.

## Travel and run lifetime

1. Add `WeaponTable` to `UGirlSaviorCampDefinition`. Extend `UGirlSaviorExpeditionSessionSubsystem::RequestLaunch` to obtain the current confirmed profile from its owning game instance, validate it against the Camp catalog again, and resolve all occupied rows before creating a pending request. Keep the existing support resolution. The launch stores the immutable `FGirlSaviorWeaponLoadout` and three reflected `FGirlSaviorResolvedWeaponSlot` values, with empty slots represented by an empty ID. Ensure this snapshot can survive `OpenLevel` and garbage collection. The URL still contains only `CampRunId`.
2. In `AGirlSaviorCombatEncounter::InitializeRun`, use the validated snapshot for `Claimed`, existing Camp recovery for `Rejected`, and the existing early return for `Duplicate`. A `Standalone` combat map resolves `Pistol / None / None` through `DefaultWeaponTable` on `BP_CombatCharacter`, with standalone Retry intact. Demo's independent firing lane continues to use its existing simple projectile settings. The Camp pawn remains fire-disabled.
3. Before `BindHero` exposes the hero and before `CommitLaunch`, configure all weapons together and select the first occupied index for a new run, then attach support and bind the current input and presentation paths. Support's cadence validation needs the configured rows. Emit `OnHeroChanged` only after the hero has a valid set. Encounter initialization is allowed while the run is waiting. Firing requires `Active`. Clear partial setup and use trusted Camp recovery on bad data or failed initialization. A direct-start map with a bad table logs the content error and leaves firing disabled. Preserve the current return/retry routing and pending-travel recovery. [Existing Camp handoff](../CampPrototype/ExpeditionHandoff.md)
4. On a transient rebind of the same pawn in the same run, keep its instances, active slot and deadline. Cancel the current fire press. On replacement by a different valid pawn, reapply the same snapshot and most recent active slot, preserve any still-unpaid global shot deadline, and start new weapon-local spread state. Keep selection read-only outside `TrySelectWeaponSlot`. An encounter may retain the active index and deadline for rebind as transient values. At terminal state, close new fire and switch input and let existing cleanup remove projectiles. Camp return clears the run, leaving the confirmed profile untouched. The next fresh run starts in its first occupied slot.

## Direct-start and playtest equipment

For the three-weapon loadout playtest, `-GirlSaviorWeaponPlaytest` starts a fresh non-Shipping profile with all three weapons owned and only the pistol equipped. Standalone development uses `CampaignPlaytest_A/B`. PIE uses separate persistent editor banks. An explicit test GUID selects disposable disk slots. Direct-entry combat fixtures continue to start with a pistol. [Storage namespaces](../SaveSystem/Storage.md#namespace-and-fault-isolation)

The current weapon searches grant their carried weapon from the temporary bag on eligible extraction. The campaign commits the weapon and its receipt together and keeps the confirmed slots. The player chooses whether to equip it at the Table. Use the [shared terminal settlement](../ExpeditionSettlement/CampaignSettlement.md) for managed results and retry. [Route and reward](../WeaponExpeditions/RouteAndReward.md#persist-only-on-extraction)
