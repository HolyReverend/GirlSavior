# Camp construction verification

[Implementation plan](ImplementationPlan.md) · [First purchase design](../../GameDesign/Mechanics/Camp/ShelterDevelopment.md#первый-выбор) · [Step 18 route evidence](../ResourceGathering/Acceptance.md#18c-execution-record)

Record automated results, rendered gameplay observations and the user’s verdict separately in the [execution record](Acceptance.md).

## Purchase and economy matrix

Use the saved Camp Table, press **E** and select «Постройки». Start missions through «Вылазки» and acknowledge the verified result before the next Camp action. In the table, stock is written as `BuildingMaterials / MountingAssembly`.

| Case | Starting point and action | Expected result |
| --- | --- | --- |
| Fresh campaign | Inspect both offers and close the Table. Launch Rescue or Gathering with the starter pistol and empty support slots. | Table I and reserved shelter plot. Offers show the rescue condition. Eligible missions and the current preparation flow stay available. |
| Actual rescue baseline | Play Liora’s rescue and return normally. Record the saved warehouse after acknowledging the result. Take separate copies for the two purchase orders and controlled income comparisons. Try early Gathering in one copy and complete Gathering in another under comparable route and loadout conditions. | Record what actually reached the warehouse, including optional rescue caches and the ending. With the first cache and early extraction, expect a construction delta of 4/0. With both marked caches and final extraction while leaving the optional chest closed, expect 10/1. Use the resulting affordability in each copy to explain the next action. |
| Table II first | From the recorded post-rescue balance, buy Table II as soon as the quote is affordable. Use Gathering through the saved Table as needed. Cold restart after buying Table II, then fund and buy Shelter I. | First debit is 6/1, Table reads II and the future prerequisite is true. Second debit is 6/0 and the shelter appears. Site, stock, other offer and next action agree before and after restart. |
| Shelter I first | Use a separate copy of the same starting verified balance. Buy Shelter I as soon as affordable, cold restart, then fund and buy Table II. | First debit is 6/0 and the assembly stays available. Shelter appears and the Table remains I. The second debit is 6/1 and Table II supplies the future prerequisite. Cold restart retains both purchases. |
| Zero stock, full then early | On a copy of a real rescued Camp fixture, seed only construction stock to 0/0 through test infrastructure. Play one full Gathering run and purchase either offer. Play one early run, then buy the other. Run both orders from equivalent zero-stock copies. | At 10/1 both offers are affordable. Table first leaves 4/0, then early return gives 8/0 and Shelter purchase leaves 2/0. Shelter first leaves 4/1, then early return gives 8/1 and Table purchase leaves 2/0. |
| Zero stock, early only | From a separate 0/0 rescued copy, return early after the first cache twice. Inspect the offers after each return. | At 4/0 neither is affordable. The Table reports a shortage of 2 materials and 1 assembly, and the Shelter reports 2 materials. At 8/0 Shelter is affordable and the Table is missing exactly 1 assembly. |
| Cancel and repeated confirmation | Leave a quote without confirming, then confirm an affordable purchase and repeat the action quickly by mouse or keyboard. Restart and try to buy the same level. | Cancel spends nothing. Confirm debits once. Both cards refresh from the verified state and the built level remains visible without a second charge. |
| Failure and restart | Run the injected failure cases from [persistence](CampaignPersistence.md#implementation-steps). Exercise the localized retry presentation in PIE. Once both offers are purchased, fully quit and restart with the same profile. | Prior level and counts stay visible while the outcome is uncertain. After reconciliation, exactly one verified debit accompanies the new level. Cold start reconstructs the saved world state and same next action. |
| Input and nearby systems | At 1280 × 720 and 1920 × 1080 inspect locked, short, available and built states. Switch tabs with a nondefault mission and support draft. Close with Esc, walk to both sites and visit the Campfire, workshop and any rescued heroine. Resume a separate active expedition and reopen a separate pending report. | Visible focus, legible Russian text, mouse and keyboard access, and text feedback with audio muted. Mission selection and draft survive tab switching. Existing support, results, checkpoint Continue and station interactions work through their usual paths. |

For the economy comparison, log each starting balance, ending, credited amount by source, stock before and after purchase, mission count, time from Camp to first cache, time to return, health loss and elapsed time to each purchase. Record where a new player sees the shortage, finds Gathering and recognizes the completed work without coaching. The test-only stock seed is a control taken from a copy, and the main playtest keeps the real stock and report history.

## Execution and evidence

1. Build `GirlSaviorEditor Win64 Development` using the engine and compiler in [project architecture](../Architecture.md). Run each focused filter and the full `GirlSavior.` suite with new report directories. Include `GirlSavior.Camp.Construction`, `GirlSavior.Save.Campaign.Construction`, the genuine v3 rescue migration and the affected Camp, checkpoint and Gathering coverage in the full suite.

   ```powershell
   & $EditorCmd $Project -unattended -nop4 -NullRHI `
       '-ExecCmds=Automation RunTests GirlSavior.Save.Campaign.Construction' `
       '-TestExit=Automation Test Queue Empty' `
       "-ReportExportPath=$Report" "-abslog=$Report/Tests.log"
   ```

   Resolve the editor executable, absolute project path and report directory for the run. Require a completed report, at least one matched test, zero failed or unfinished tests and a successful exit. Record warnings and fixture limits. [Existing runner pattern](../ResourceGathering/Acceptance.md#execution-and-evidence)
2. Read back the saved Camp and material bindings after reopening the Editor. Run rendered PIE through the physical Table interaction using explicit test namespaces. Capture both sites before purchase, immediately after and after cold relaunch. Check focus in both viewports. Test-only probes can assert levels, receipts and generations. Use rendered input to verify the player flow and readability.
3. Package a fresh Win64 Development build with `RunUAT BuildCookRun`. Check the cooked Camp, its existing rescue and Gathering destinations, the Table widget, material table and the purchased site variants. Use separate `-UserDir` and `-GirlSaviorWeaponTestProfile=<DigitsGuid>` values for independent scenarios and reuse the exact same arguments for the corresponding cold reopen. Record executable and Pak/IoStore fingerprints, baseline v11 evidence, command lines, saves, logs and captures. Assign integrated verification to the project’s [`unreal-qa` role](../../../AGENTS.md#unreal-gameplay-verification).
4. Give the user a packaged launcher and a short checklist for the real rescue balance, both purchase orders, visible changes, a shortfall and a cold restart. Ask for pass, fail with details or deferred. Record pacing or balance findings distinctly from technical checks. Use [GS-007](../../OpenItems/GS-007-ShelterEconomy.md) for construction economy, [GS-019](../../OpenItems/GS-019-CampInteractionPlaytest.md) for Camp usability and [GS-022](../../OpenItems/GS-022-SaveProgressPlaytest.md) for save follow-up. Later Reconnaissance and building tiers remain in those cards where applicable.
5. After recorded acceptance, update the roadmap, architecture and applicable open items with verified scope. Keep step-specific build outputs under `GirlSavior/Saved/CampConstruction/` and retained evidence and reusable fixture copies outside the generated trees scheduled for removal. Apply [test build cleanup](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance) and confirm deletion of step-specific packages, cook, staging and generated Intermediate directories. Record any old reader still required for a follow-up check with its removal condition.

## Required skills

- `ue-run-tests`, `ue-testing-debugging` and `verification-before-completion` for focused and full Automation and evidence.
- `ue-pie-python`, `ue5-performance-packaging`, `girlsavior-visual-review` and `gamedev-accessibility-specialist` for saved assets, rendered player input and Win64 Development acceptance.
- `girlsavior-progression-balance` and `girlsavior-expedition-pacing` for interpreting the comparable earning runs and the player’s purchase timing.
