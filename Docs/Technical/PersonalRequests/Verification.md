# Step 23 — Verification and acceptance

[Implementation plan](ImplementationPlan.md) · [Support playtest](../../OpenItems/GS-018-HeroineSupportPlaytest.md) · [Relationship playtest](../../OpenItems/GS-020-RelationshipsPlaytest.md) · [Save playtest](../../OpenItems/GS-022-SaveProgressPlaytest.md)

## Planned verification matrix

| Mode | Checks | Result |
| --- | --- | --- |
| Win64 Development Editor | Build with installed UE 5.9 and MSVC 14.50. Run focused `GirlSavior.` tests for scenes, campaign, Gathering, ranks and budget, then the full suite. Require exit status and fresh Automation report. | Planned |
| Save compatibility | Cold open a v15 Camp bank and a v15 active expedition. Verify their existing story and checkpoint, then verify the next confirmed write produces v16. Exercise unchanged and uncertain writes with isolated fixtures. | Planned |
| PIE | Start in Camp after introduction. Accept, select on Gathering, compare defeat with the ring and verified extraction. Interrupt handover, reopen and confirm. Purchase both tracks and launch with Liora selected. Compare a manual hit and miss during Lightning. Inspect the existing page focus and labels. | Planned |
| Win64 Development | Use an isolated profile. Verify cooked dialogue bindings, the authored map, return and result flow. Cold reopen after confirmed handover and after each purchase. Compare the extra scene in both prerequisite orders and the friendship control. | Planned |
| Player check | Run the normal Camp interactions, request route, interrupted handover, two purchases and one subsequent expedition. | [Accepted follow-up and scope](#player-verdict) |

Keep logs, Automation reports, profile fixtures and the package manifest under `GirlSavior/Saved/PersonalRequests/`. Use the existing test-run and packaging commands with that stage's paths. Retain the package until player acceptance. After recording acceptance, apply the [cleanup rule](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance) and update the roadmap and open items.

## Execution results

| Check | Result and evidence |
| --- | --- |
| Editor and assets | Pass. UE 5.9 Preview built the Development Editor target. Three CSVs were imported and bound in the story catalog. Six authored rank offers and the two final chest material bonuses were saved. [Editor build](../../../GirlSavior/Saved/PersonalRequests/BuildEditor04.log) · [Dialogue import](../../../GirlSavior/Saved/PersonalRequests/DialogueImport02.log) · [Rank offers](../../../GirlSavior/Saved/PersonalRequests/SupportOffers.log) · [Support loot](../../../GirlSavior/Saved/PersonalRequests/SupportLoot.log) |
| Automation | Pass. All 234 completed, including 10 with warnings. The request suite covers loss on defeat, early exit without the main objective, interrupted handover, a failed write, exact replay, two independent spends, and cold reload. Runtime checks cover ranked Lightning and Trace, and the budget check counts ranks even without Liora selected. [Report](../../../GirlSavior/Saved/PersonalRequests/Automation02/index.html) · [Log](../../../GirlSavior/Saved/PersonalRequests/Automation02.log) |
| Win64 cook and package | Pass. The manifest contains the Gathering maps, three scene tables, visual novel catalog, progression offers and optional chest assets. Package02 reused the verified cook after the code-only compatibility probe change. [Cook](../../../GirlSavior/Saved/PersonalRequests/Win64/BuildCookRun01.log) · [Final package](../../../GirlSavior/Saved/PersonalRequests/Win64/BuildCookRun02.log) · [Manifest](../../../GirlSavior/Saved/PersonalRequests/Win64/Package02-Manifest_UFSFiles_Win64.txt) |
| Win64 save compatibility | Pass. Four same-target v15 pairs and four v14 pairs reopened and verified v16 copies, including an active revision 6 expedition and unread reports. Both source files per pair stayed byte-identical. [v15 log](../../../GirlSavior/Saved/PersonalRequests/Win64/V15Compatibility.log) · [v14 log](../../../GirlSavior/Saved/PersonalRequests/Win64/V14Compatibility.log) |
| Rendered PIE | Passed request acceptance, Table selection, pickup, the held bag, early and final extraction, a cold reopen, defer and one confirmed handover. Cold Continue kept the ring in the bag and the source depleted. A real defeat lost the ring and made the search available again. The Campfire showed both rank previews and their exact prices. The harness staged the pawn near actors and used mapped keys for the actions. [Pickup](../../../GirlSavior/Saved/PersonalRequests/QA/Trial07/Pickup/Result.json) · [Continue, defeat and retry](../../../GirlSavior/Saved/PersonalRequests/QA/Trial07/Retry/Result.json) · [Early report and handover](../../../GirlSavior/Saved/PersonalRequests/QA/Trial06/Handover/Result.json) · [Final extraction](../../../GirlSavior/Saved/PersonalRequests/QA/Trial08/Full/Result.json) |
| Win64 Gathering control | Pass. Package02 opened the genuine Camp fixture and ran the unselected Gathering route through early exit and report acknowledgement. The selected request's input and presentation were exercised in rendered PIE. [Cooked route log](../../../GirlSavior/Saved/PersonalRequests/QA/Package02CampEarly/Game.log) |
| Player verdict | Accepted after the request feedback follow-up. [Player verdict](#player-verdict) |

The first full Automation run exposed a fixture that funded every authored progression offer by adding a bag row per cost. The six new offers repeated material IDs. The fixture now funds and buys the two upgrades its launch snapshot actually checks. The final suite passed without changing duplicate-row validation.

The first rendered extraction harness skipped the authored start trigger. The repeat entered the route normally before staging. Its shallow widget inspection missed the nested report row, which appeared in the rendered capture. The next process verified the row from the retained report and completed the handover.

The original Package02 executable SHA-256 is `DD0B44A3D3C1C9425582FB641EE47AE447E534E65095F70CD6F6CAE8F6484F21`. The project container TOC SHA-256 is `F14B01F14B2BFED39501D447B63AA634E609858576966CEFD628FDCE521DF9F4`.

## Player checklist

- At the Expedition Table, speak to Liora and accept the copper ring request. Open the starting region's Resource Gathering preparation and select the search.
- Pick up the ring where the branches rejoin. Extract, open the report and confirm the ring was delivered. Optionally compare with a defeat carrying the ring.
- Open handover and postpone at the choice. Open it again after restarting, confirm delivery and check that both Campfire ability tracks now show their own price and material requirements.
- After buying a rank, select Liora for a new expedition and compare a manual hit on a surviving target and a miss while Lightning can trigger. Confirm that romance and the first purchase together offer the final scene. Purchases, the combat comparison and scene availability have Automation coverage. Player input and the complete funded route remain to be accepted.

## Request feedback follow-up

The player reported seeing romance without a clear ring pickup or transfer. The two verified v16 banks at generations 60 and 61 show completed request acceptance `C02_R01`, the romance choice `C02_S02` and the main romance scene `C02_S04`. The two Gathering receipts record successful final extraction, and the log has no ring pickup checkpoint. Both banks lack the ring, the handover `C02_R02` and the rank-linked scene `C02_S05`. The second completed main objective qualified the romance choice after trust. The old launch log did not record the optional selection.

The first Step 23 checks started with test instructions to toggle the search and inspect the bag. The follow-up starts from the same ordinary mission both with the request selected and with it left off. Confirm the choice at preparation, the dedicated in-run search and carried states, the report's next action, the warehouse count during the handover, and the confirmation after the write. Use copied banks for any replay of the manual profile. [Reported run log](../../../GirlSavior/Saved/PersonalRequests/ManualUser/Saved/Logs/GirlSavior.log) · [Baseline reproduction](../../../GirlSavior/Saved/PersonalRequests/QA/FeedbackBefore/Pickup/Result.json)

The Development Editor build and all 234 Automation tests passed, including 10 tests with warnings. Two rendered PIE runs started from separate byte-matched copies of the player's generations 60 and 61. The selected case verified the persistent ring status, loot feed, bag, delivery instructions, warehouse quantity, defer and one confirmed handover. The unselected case verified ordinary Gathering and the report's instructions for the outstanding request. Both rendered runs exited 0. [Automation](../../../GirlSavior/Saved/PersonalRequests/Feedback/Automation01/index.html) · [Selected search](../../../GirlSavior/Saved/PersonalRequests/QA/FeedbackAfterSelected/FeedbackSelected/Result.json) · [Unselected control](../../../GirlSavior/Saved/PersonalRequests/QA/FeedbackAfterUnselected/FeedbackUnselected/Result.json)

The refreshed Win64 archive used a fresh cook and passed the v15 compatibility probe. A cooked control completed ordinary Gathering on a copy of the player's v16 profile, returned to Camp and acknowledged the report. Its launch log recorded the search as off. The selected request's UI was exercised in rendered PIE. The manual banks matched their original hashes after the scripted checks. [Win64 archive log](../../../GirlSavior/Saved/PersonalRequests/Feedback/Win64/BuildCookRun.log) · [Compatibility log](../../../GirlSavior/Saved/PersonalRequests/Feedback/Win64/Compatibility.log) · [Cooked control](../../../GirlSavior/Saved/PersonalRequests/Feedback/Win64/ManualCopy/Game.log)

## Player verdict

Accepted on 2026-12-08 after the follow-up build. The player confirmed that the request was clearer, everything worked correctly, and the step could be closed. The final manual profile contains a handover completion in the v16 bank at generation 74. The earlier partner at generation 73 precedes the handover.

The player gave a single verdict for the stage. Individual purchase and combat observations remain covered by the technical evidence and the broader [support](../../OpenItems/GS-018-HeroineSupportPlaytest.md) and [relationship](../../OpenItems/GS-020-RelationshipsPlaytest.md) checks.

## Cleanup after acceptance

Removed all three Step 23 Win64 archives and their staging copies, both scoped cook outputs, isolated profile intermediates, QA process temp directories and the local QA derived-data cache. Removed the launcher for the deleted archive. The cleanup removed 3,016 files totaling 9,753,472,791 bytes. It verified that the candidate paths and the step's `Intermediate` folders were gone and that 158 retained save, log, capture and document files kept their SHA-256 hashes. The campaign banks at generations 73 and 74 remain in the manual profile. [Cleanup inventory and build fingerprints](../../../GirlSavior/Saved/PersonalRequests/CleanupInventory.json) · [Initial manifest](../../../GirlSavior/Saved/PersonalRequests/Win64/Package01-Manifest_UFSFiles_Win64.txt) · [Follow-up manifest](../../../GirlSavior/Saved/PersonalRequests/Feedback/Win64/Manifest_UFSFiles_Win64.txt)

## Required skills

- `ue-run-tests` and `ue-testing-debugging` for Editor and Automation evidence.
- `ue-pie-python` and `ue5-performance-packaging` for gameplay and cooked checks.
- `verification-before-completion` for reading fresh results before recording the verdict.
