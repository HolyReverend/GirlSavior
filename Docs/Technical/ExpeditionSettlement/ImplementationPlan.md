# Expedition settlement and results implementation plan

This plan records the current terminal settlement and Camp return. For the planned distinction between early suspension with a one-time material deposit and terminal settlement, see [Seamless expedition transitions](../SeamlessExpeditions/ImplementationPlan.md).

This is the implementation handoff for [roadmap step 4](../Roadmap/PlayableBaseline.md#a-expedition-rewards-and-the-first-rescue). Read it with [Return flow](ReturnFlow.md), [Campaign settlement](CampaignSettlement.md) and [Results UI](ResultsUI.md). The three documents own gameplay, persistence and presentation respectively.

## Deliverable

From the Expedition Table, the player can launch a mission, choose an early exit, use a final exit after completing the objective, or die. All three endings produce a committed campaign receipt and open the same report in Camp. The report shows the ending, objective, resources kept and lost, individual finds and new unlocks. Reopening the report or retrying a failed map transfer credits the warehouse once. Opening Camp in a new process picks up an unread report from the campaign store.

Use Supply Vault and Abandoned Guardroom as regressions. Use one authorable non-weapon combat-clear mission to prove that the shared path can run without a weapon reward. In step 4 the live progression data is weapon ownership. Exercise the report's future progression sections with test data. Rescue, experience, reconnaissance, personal requests, active-run checkpoints and the main menu have their own roadmap steps. [Return rules](../../GameDesign/Mechanics/Expeditions/ExpeditionReturn.md) · [Results design](../../GameDesign/Mechanics/Interface/ExpeditionResults.md) · [Campaign rules](../../GameDesign/Mechanics/Progression/SaveProgress.md)

Use the existing `GirlSavior` runtime module and its Engine, EnhancedInput, UMG and Slate dependencies. Put new files beside their owners under `Source/GirlSavior/Expeditions/`, `Save/`, `Camp/` and `Tests/`. Use the project's UE 5.9 Preview installation, native C++ for gameplay and persistence, and Widget Blueprints for presentation. Use feature names for new gameplay classes and Blueprints. Existing map paths used by launch cards and tests remain valid. [Current architecture](../Architecture.md) · [Implementation rules](../ImplementationRules.md)

## System interaction

```mermaid
flowchart LR
    Route["Route objective and exit request"] --> Encounter["Encounter chooses the outcome"]
    Death["Resolved lethal damage"] --> Encounter
    Bag["Current expedition bag"] --> Encounter
    Encounter -->|Frozen result request| Session["Expedition session"]
    Session -->|Validated request| Campaign["Campaign save"]
    Campaign -->|Verified receipt| Session
    Session -->|Travel to Camp| Camp["Camp controller"]
    Campaign -->|Committed pending receipt| Camp
    Camp -->|Display data| Report["Results widget"]
    Report -->|Dismiss action| Camp
    Camp -->|Acknowledge result| Campaign
```

## Required skills

Use `ue5-architecture`, `ue-gameplay-framework` and `ue-serialization-savegames` to confirm the integration boundaries. Use `ue-testing-debugging`, `ue-run-tests`, `ue-pie-python` and `verification-before-completion` for implementation acceptance. Use each linked document's required skills while working in that area. Whole-stage execution uses `stage-orchestrator` under the project workflow. Add other skills as the work requires. [Skill routing](../../../Codex/UnrealSkills.md)

## Build order

1. **Secure the baseline.** Recheck the current project, cook list, authoring tools and Win64 target. Read the current encounter, route, campaign codec and save subsystem. Select the existing `GirlSavior.Expeditions`, `GirlSavior.Expedition.Loot`, `GirlSavior.Camp` and `GirlSavior.Save.Campaign` suites. Preserve a genuine v1 test payload or write one with the v1 writer before changing the codec. Use isolated profiles for automated and packaged checks.
2. **Build and test the receipt contract.** Add the full-result value types and pure settlement policy. Extend the campaign codec, migration, save transaction and acknowledgement. First verify policy, validation, exact retry, conflict, migration and write-failure behavior with the storage fixture. Keep existing credit-only fixtures usable. [Campaign settlement](CampaignSettlement.md)
3. **Connect the native gameplay path.** Generalize route admission and objectives. Route all admitted settlement-managed exits and deaths through one encounter path. Freeze the terminal snapshot once an outcome is selected, reuse it through uncertain writes and preserve the death cue. Set up Camp travel after a verified commit. The direct combat fixture still uses its local outcome and retry. [Return flow](ReturnFlow.md)
4. **Build the Camp report.** Load the pending result at Camp possession before enabling gameplay. Add the report modal, its authored Blueprint widgets, focus behavior and durable acknowledgement. The combat overlay remains the death notice and recovery view. Implement the small Camp pause overlay used by Esc in the results flow. [Results UI](ResultsUI.md)
5. **Author the proof mission and run regressions.** Add the non-weapon test mission to an isolated playtest catalog and verify the same normal Table launch and Camp return used by live missions. Test both weapon maps with first-time and resource-replay variants. Run Win64 Editor build, filtered Unreal Automation, rendered PIE and a cooked Win64 Development write/read restart. Record evidence and open items. Update [Current architecture](../Architecture.md) from the code and assets that actually shipped.

Put loss-policy and snapshot cases in `Tests/ExpeditionSettlementTests.cpp` and extend `Tests/CampaignSaveTests.cpp` for schema and bank behavior. Extend `Tests/WeaponExpeditionTests.cpp` and `Tests/CampExpeditionSessionTests.cpp` for shared admission, arbitration and Camp handoff. Exercise the new modal through the native Camp controller and its authored widget in PIE. Reuse the existing Development playthrough probe for real map travel and save reload.

## Acceptance matrix

| Check | Setup and expected result | Evidence |
| --- | --- | --- |
| Early exit before the objective | Walk into the early point's overlap without pressing E. Keep moving. Return, press E, and verify the incomplete objective and full transfer of the existing bag. Run once with an empty bag. | PIE, general mission |
| Early exit after the objective | Complete the objective, backtrack and use E at the early point. Show «Досрочный выход» with «Цель выполнена». The same bag yields the same resource credits as the final point. | PIE, general mission |
| Final exit | The final point cannot queue a return before the objective. Complete the objective and explicitly use the point. Show «Успешное возвращение». All captured resource quantities match the warehouse delta. | Automation and PIE |
| Objective-gated cache | An objective-gated cache in Combat Clear rejects interaction before the mandatory fight is complete, then grants once with no weapon find. Verify both first-time and replay weapon cache conditions as regressions. | Automation and PIE |
| Death and full loss | Use counts 0, 1, 7 and 21 across material types, one of them a chest material, and a weapon find. Expected positive resource credits are 3 and 10. Rows for positive original counts remain visible, including 1 / 0 / 1. In PIE, cover weapon loss on a first-time weapon route and death before and after the objective on Combat Clear. Preserve existing warehouse stock and weapon ownership. | Policy test and PIE |
| Lethal priority | Same-frame cases cover E then lethal damage, lethal damage then E, and a projectile or timer applying lethal damage after interaction. Check exactly one defeat receipt, no extracted weapon, and the cause from the lethal damage event. Also cover alive resolution, invalidated overlap, held or repeated E, and a request from another world, pawn or RunId. | Automation plus one live same-frame probe |
| Write and travel recovery | Inject a retryable failed write and an uncertain bank write. Observe the controls promised by Return flow. Retry the frozen request where applicable. Fail Camp travel after commit and retry travel. Assert one receipt, one warehouse change and the same captured report. | Storage tests and PIE travel probe |
| Permanent settlement rejection | Inject a capacity rejection on defeat. The recovery screen provides a quit action. The committed bank, warehouse and pending report remain at their last verified generation. | Automation or isolated PIE fault probe |
| Restart before and after acknowledgement | End a route in Win64 Development. Restart directly into Camp before dismissing and compare the full report and warehouse. Dismiss and restart again. Report stays dismissed and the player has control near the Table. A failed acknowledgement keeps the modal recoverable. Simulate quitting with Camp pause over the unread report. | Separate launches with the same isolated campaign |
| Camp-entry recovery | Start in Camp with a recoverable bank and an unread report. Cancel or fail confirmation once and verify that the Table stays blocked. Approve recovery and verify that the modal reflects the chosen committed bank. | Storage tests and rendered PIE |
| Existing routes | Both weapon first finds unlock only when extracted. Both resource-replay routes give fresh chest loot and no repeated unlock or pickup. Recovery, ordered loadout slots, remembered support, direct combat-map retry and regular Camp prompts still work. | Automation and Win64 Development regressions |
| Readability and focus | Compare results with the approved success and death mockups, including early exit, long names, full losses, empty bag, all supported viewport sizes, focus traversal and Esc from nested controls. Verify that a key carried over from gameplay cannot dismiss the report. | Rendered PIE and manual playtest |

Before accepting the stage, record the case, result, profile mode and evidence path. Keep the broader rescue, XP, map and personal-request cases in [GS-025](../../OpenItems/GS-025-ExpeditionResultsPlaytest.md) until their gameplay systems can produce real data. Keep [GS-015](../../OpenItems/GS-015-ExpeditionReturnPlaytest.md), [GS-022](../../OpenItems/GS-022-SaveProgressPlaytest.md) and [GS-029](../../OpenItems/GS-029-DeathFeedbackPlaytest.md) open for cases still waiting on play or development.

## Execution record · 2026-11-29

Implemented the native route, schema v2 transaction, automatic return and Camp results flow. The authored report, row and pause Blueprints use the native widget layouts. The normal Expedition Table lists the weapon contracts. Add `-GirlSaviorSettlementTrial` to an Editor or Development launch to include the Combat Clear proof card. Start in `/Game/Maps/TestMaps/CampPrototype`. The acceptance cook includes the trial map and passes `-PACKAGE=/Game/Data/DataAssets/Expeditions/DA_Expedition_SettlementTrial` to the cook commandlet.

| Check | Result and evidence |
| --- | --- |
| GirlSavior automation | 62 tests passed, including five with warnings. Includes v1 migration from original bank bytes, v2 settlement and acknowledgement, write recovery, payload capacity, Combat Clear admission and results projection. Report (`GirlSavior/Saved/SettlementAutomationAccepted/index.json`) |
| Combat Clear through the Table | Rendered Editor and Win64 Development game sessions each passed 45 checks and returned three times, through early exit before and after the objective and through the final point. The cache grant and objective used the shared loot and settlement path without a weapon. Editor game (`GirlSavior/Saved/SettlementTrialRendered.log`) · Win64 cook (`GirlSavior/Saved/SettlementPackagingWithTrial.log`) · Win64 game (`GirlSavior/Saved/SettlementPackagedTrialFinal/Run.log`) |
| Weapon routes and repeat runs | A rendered Editor game session passed 105 checks and returned four times. Both first finds and both resource-replay variants worked. Run log (`GirlSavior/Saved/SettlementRendered.log`) |
| PIE edge cases | The weapon-edge probe passed 54 checks across an early empty return, death after gathering loot, and early extraction with the rifle. Same-frame arbitration also ran in native route automation. PIE log (`GirlSavior/Saved/SettlementPIEFinal/Run.log`) |
| Win64 persistence | The cooked Write probe passed 97 checks across both first finds and both replays. It left the fourth report unread. A separate process opened and acknowledged it, and a third process returned to normal Camp with no pending report. Write (`GirlSavior/Saved/SettlementPackageReopen/Write.log`) · Unread restart (`GirlSavior/Saved/SettlementPackageReopen/ReadUnread.log`) · Acknowledged restart (`GirlSavior/Saved/SettlementPackageReopen/ReadDismissed.log`) |
| Report layout | Inspected captured Win64 frames with both resource names and all three quantity columns visible. 1280 × 720 (`GirlSavior/Saved/SettlementLayoutFinal/1280x720/ExpeditionResults_0.png`) · 1920 × 1080 (`GirlSavior/Saved/SettlementLayoutFinal/1920x1080/ExpeditionResults_0.png`) · 2560 × 1080 (`GirlSavior/Saved/SettlementLayoutFinal/2560x1080/ExpeditionResults_0.png`) |

On 2026-11-29, the user reported that all step 4 mechanics worked correctly in manual play. Step 4 is accepted. The confirmation covers the stage as a whole. Separate observations for focus, Esc and first-visit readability were not recorded. GS-025 also tracks results that rely on future gameplay systems.

The trial card is injected into the Development Table catalog. Its results use persisted material names when the Camp report cannot resolve the trial's catalog entry, and those rows can lack material icons.
