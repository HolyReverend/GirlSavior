# Heroine support architecture

Step 5 adds two optional heroine slots to the Expedition Table and six rank-0 abilities for Liora, Ida and Saira. The rules come from [Heroine support](../../GameDesign/Mechanics/Heroines/HeroineSupport.md). The implementation order and acceptance gates are in the [plan](ImplementationPlan.md).

## Required skills

Use `ue5-architecture`, `ue-cpp-foundations`, `ue-data-assets-tables` and `ue-gameplay-framework`. Apply additional skills as the work calls for them. Read the [implementation rules](../ImplementationRules.md) and [current architecture](../Architecture.md) before editing Unreal.

## Current seams

Paths in the technical specs are relative to `GirlSavior/Source/GirlSavior/` for C++ and `/Game/` for asset references unless stated otherwise.

| Existing owner | Step 5 responsibility |
| --- | --- |
| `Camp/GirlSaviorCampDefinition.*` and `Support/GirlSaviorHeroineDefinition.*` | Resolve a roster entry by stable heroine ID and validate its active and passive references. |
| `Camp/GirlSaviorCampPreparation.*` and `Camp/GirlSaviorCampPlayerController.*` | Keep the draft for one open Table visit. Build the same support projection for preview and validation. |
| `Expeditions/GirlSaviorExpeditionSessionSubsystem.*` and `GirlSaviorExpeditionLaunch.h` | Validate access again at dispatch, freeze the input for this run and transfer it using the existing world and run claim. |
| `Encounters/GirlSaviorCombatEncounter.*` | Own the support run, supply authoritative encounter facts and close dispatch as soon as combat closes. |
| `Support/GirlSaviorSupportRun.*` and `GirlSaviorSupportEffectDefinition.*` | Instantiate typed effects, own mutable support state and publish read-only snapshots and presentation events. |
| `Combat/GirlSaviorDamageReceiverComponent.*`, enemy movement and fire component | Continue to own damage, movement and weapon cadence. Support uses narrow APIs to apply and remove modifiers. |
| `Encounters/GirlSaviorCombatHUD.*` and `Feedback/GirlSaviorCombatFeedbackPresenter.*` | Project the current state into UMG and translate confirmed events into visuals. |

```mermaid
flowchart LR
    R["Roster assets"] --> C["Camp draft"]
    O["Campaign ownership query"] --> C
    C --> S["Expedition session"]
    S -->|Claim matching run| E["Encounter"]
    E -->|Room, hero, view and enemies| U["Support run"]
    D["Damage receiver / weapon events"] --> U
    U -->|Typed effects| D
    U -->|Read-only state| H["Combat HUD"]
    U -->|Confirmed visual events| V["Feedback presenter"]
```

Keep one runtime module and extend the existing native effect-definition factory. Put complex active runtimes in `Support/GirlSaviorSupportActiveEffects.*`, with public seams and shared payloads in the owning feature headers. Use Blueprint for asset assignment and presentation. Keep Widget, Niagara and audio types out of combat and ability rules. The small roster and its ability data stay hard-referenced through the Table. Put Niagara-specific dependencies on the presentation side of the same module, with private module dependencies and forward declarations where needed.

The typed effects already provide the lifecycle and data authoring seam this feature needs. Keep ability names and IDs out of encounter logic. A later heroine using existing mechanics should require definition assets and validation. A new mechanic adds a definition/runtime pair and uses an existing trigger or an explicitly owned new trigger.

## Definitions and launch data

1. Add explicit `ActiveAbility` and `PassiveAbility` references to `UGirlSaviorHeroineDefinition`. Keep localized strings in `FText` and stable IDs in `FName`. Validate both references, distinct IDs, required icon and text, finite typed tuning and the expected active or passive definition kind. Each Step 5 ability has one authored effect. Keep the existing instanced effect collection and native factory.
2. Author all six definitions at rank 0. Camp descriptions read mechanics parameters via the existing `BuildDetailsText` seam. The launch holds the two ordered heroine slots and validated heroine and ability references, with stable IDs and ranks. The factory copies tuning into run-local values before the session commits the launch. A later rank purchase resolves through the same data seam. Treat the authored values as read-only during play.
3. Validate every roster entry and every legal pair in the editor. Reject duplicate heroine IDs, reused ability IDs, null entries and repeated effect keys among selected abilities. An empty loadout is valid. A non-empty slot with an unresolved entry is a launch error. Data Asset properties, including nested effect fields, receive Russian comments that describe how editing each value changes play.
4. Migrate the saved Camp catalog, three heroine assets, legacy route launch and any Blueprint readers together. Reuse the three passive assets and IDs. Populate the explicit references and validate the saved packages in a fresh editor process before deleting old reflected properties such as `Abilities` and `AvailableAbilityIds`. Update tests and probe callers in the same milestone. Keep the existing route and map package identities available for regression runs. Give gameplay classes and Blueprints names without `Prototype`.

## Runtime lifecycle

| Boundary | Required behavior |
| --- | --- |
| World claim and initialization | Even with empty support, validate the claim and run normal weapon and route setup. Create the support run only for a non-empty loadout. Configure every selected effect before attaching any. Attach after hero vitals and fire are ready and before encounter publication. Undo completed attachments if one fails and use existing Camp recovery. |
| Waiting at entry | Attach passives and build the HUD snapshot. Offensive actives start checking after the encounter enters Active and valid view/room facts exist. |
| Active frame | After the encounter refreshes the camera and route room and resolves pending exit, advance support only if the run is still Active. Give the run the current world game time. Process actives in slot order. Refresh context before using a new target after a synchronous damage callback. |
| Room changes | Use the physical room from `FindRoomAt` rather than the wave coordinator's last recorded room. A null room at a doorway counts as departure and cancels Ida's deployed turret immediately. Preserve active cooldown deadlines, barrier recharge and seal expiry. Liora's existing slows expire on their deadlines or retire with their targets. A legacy fixture with no physical room metadata continues to support passives and the seal, with offensive actives waiting for a valid room. |
| Possession gap and replacement | Suspend dispatch while unbound and release pawn grants and delegates. Preserve active cooldowns for the run. Cancel the turret and target-bound slows on unbind. Restore Saira's bounded barrier amount, recharge deadline and unexpired seal when a living pawn binds, including the same pawn after a gap. Recompute barrier capacity from the new maximum. Reconcile any expired recharge deadline before publishing the pool. A possession change never grants readiness or a refill on its own. |
| Extraction save pending | `TryFinishExpedition` can return to Active on a nonlethal `FailedUnchanged`. Stop offensive updates and new effect dispatch while pending. Preserve deadlines, turret, slow, barrier and seal state while the extraction pause is in effect. Hide presentation before applying the pause if the save modal must open. On retry failure that resumes combat, republish the existing snapshot, with cooldowns and effects preserved. If the same call returns to Active without displaying a modal, no presentation reset is needed. |
| Pause, finish, recovery and EndPlay | Use world game time. On committed finish, lethal defeat (even while its save is pending), or recovery, close dispatch immediately and clear visible support state. Clean up application handles, delegate bindings, timers, VFX and modifiers on deferred cleanup or EndPlay. Close inside damage resolution must preserve that hit's published result and prevent later work. Teardown is idempotent. |

Use owner-scoped delegates and weak actor references from transient UObject effects. Hold live effect UObjects with reflected strong references under the support run. Keep UObject references, event subscriptions and timer handles out of persistence. Step 6 supplies real rescued IDs. Step 13 uses stable IDs and remaining game-time durations when it owns checkpoint capture and restore. Step 19 supplies purchased ranks. [Selection and travel](SelectionAndTravel.md) · [Campaign architecture](../SaveSystem/Architecture.md)
