# Camp construction execution record

[Implementation plan](ImplementationPlan.md) · [Integrated verification matrix](Verification.md)

## 19A offer rules and saved catalog

Executed 2026-12-06 on UE 5.9 Preview CL 60738873. The Win64 Development Editor build completed successfully (`GirlSavior/Saved/CampConstruction/19A/Editor02/BuildConsole.log`). The construction rules test passed before the asset edit, while the saved catalog test failed as expected on the missing material table reference (`GirlSavior/Saved/CampConstruction/19A/BeforeAssetBinding/Report/index.json`).

The Editor saved the `DT_UpgradeMaterials` reference on `DA_CampPrototype`. A separate Editor process read both rows from that saved reference. Both focused tests passed with zero warnings. The full `GirlSavior.` suite passed all 204 cases, with warnings in 12 cases and zero failed or unfinished tests. The full run included genuine save regression fixtures and both construction tests. Asset authoring (`GirlSavior/Saved/CampConstruction/19A/MaterialAuthoring/Editor.log`) · Focused Automation (`GirlSavior/Saved/CampConstruction/19A/Focused01/Report/index.json`) · Full Automation (`GirlSavior/Saved/CampConstruction/19A/Full01/Report/index.json`).

| Case | Observed |
| --- | --- |
| Rescue prerequisite | Both offers require rescue even at 100 materials and 100 assemblies. A committed Liora ID satisfies both, including a snapshot without a modern rescue receipt. A different saved Camp heroine satisfies Shelter I only. Unrelated IDs and transient support grants leave the rescue gates in place. |
| Costs and shortfalls | Table II uses 6 building materials and 1 assembly. Shelter I uses 6 building materials. At 5/1 each offer is short 1 material. At 6/0 Shelter I is affordable and Table II is short 1 assembly. At 6/1 both offers are affordable. |
| Catalog failure | A missing table and missing or misgrouped rows make construction unavailable. The same fixtures still resolve the existing Resource Gathering mission. |
| Campaign boundary | Building levels are native defaults in 19A. Campaign schema remains v11. Verified purchase publication, reopen and positive Table II eligibility are 19B checks. |

PIE and packaged player acceptance are planned for the integrated step. Playtest pacing remains open in [GS-007](../../OpenItems/GS-007-ShelterEconomy.md).

## 19B atomic purchases and compatibility

Executed 2026-12-06 on UE 5.9 Preview CL 60738873. The tests-first build failed on the missing purchase API. The final Win64 Development Editor build completed successfully. Six focused tests and a separate cold-process replay passed without warnings. All 210 cases in the full `GirlSavior.` suite passed, with warnings in 11 cases and zero failed or unfinished tests. Build (`GirlSavior/Saved/CampConstruction/19B/Editor02/BuildConsole.log`) · Focused (`GirlSavior/Saved/CampConstruction/19B/Focused02/Report/index.json`) · Full (`GirlSavior/Saved/CampConstruction/19B/Full01/Report/index.json`).

| Case | Observed |
| --- | --- |
| Purchase order and rejection | Both orders produced the exact warehouse debit, correct building level and one saved confirmation per purchase. Stale or conflicting requests, unavailable purchases and unfinished expedition state left saved stock and generation alone. |
| Failed or partial write | The verified bank retained the old balance and levels. A cold read of a damaged partner required explicit recovery. A valid retry wrote one complete purchase with a single generation advance. |
| Complete write with lost readback | Live readers kept the old snapshot while the result was uncertain. Another attempt could not publish over it. The original intent adopted the already written bank with no further write. |
| Cold replay | A new Editor process opened the v11/v12 pair through isolated local Win64 save slots. It selected Table II and the saved receipt. Confirming the same purchase again preserved the generation, warehouse and both banks byte for byte. |
| Legacy banks | Genuine v11 Editor fixtures for acknowledged rescue, active Gathering and unread Gathering results opened without writing. Purchase, advancing the checkpoint and acknowledgement wrote v12 once each. The v3 rescue fixture still qualified for Table II with enough materials. |
| Older reader | The pinned v11 Editor refused the mixed v11/v12 pair. The two bank SHA-256 hashes matched before and after the read. The v12 module was restored before full Automation. |

Cold replay (`GirlSavior/Saved/CampConstruction/19B/ColdReplay01/Report/index.json`) · Isolated genuine fixtures (`GirlSavior/Saved/CampConstruction/19B/Compatibility/Editor/`) · Pinned reader and hashes (`GirlSavior/Saved/CampConstruction/19B/PinnedV11/`, `GirlSavior/Saved/CampConstruction/19B/PinnedRefusal/`). The authored Table confirmation UI and packaged player route belong to 19C and 19D.

The initial compatibility run passed five tests. Its genuine-bank test logged tagged `FText` size errors when Editor read an unread report from a packaged v11 game. The pinned v11 Editor reproduced the same errors with both original banks unchanged. The report still opened. The passing migration run uses genuine Editor banks and checks that all saved Gathering reward labels are present. Cross-target report text remains a separate check. Initial run (`GirlSavior/Saved/CampConstruction/19B/Focused01/Report/index.json`) · Pinned baseline (`GirlSavior/Saved/CampConstruction/19B/PinnedCrossTargetBaseline/Editor.log`). [Save follow-up](../../OpenItems/GS-022-SaveProgressPlaytest.md)

## 19C Buildings tab and Camp presentation

Executed 2026-12-06 on UE 5.9 Preview CL 60738873. The Win64 Development Editor build completed. A separate Editor process read back the saved Table, `BP_LivingShelterSite`, the catalog, and the attached decorative pieces. The saved `WBP_CampPreparation` opened its Buildings page from the normal Table interaction. Build (`GirlSavior/Saved/CampConstruction/19C/Editor03/BuildConsole.log`) · Map readback (`GirlSavior/Saved/CampConstruction/19C/Readback01/Result.json`).

| Rendered PIE case | Checks | Observed |
| --- | ---: | --- |
| Table at 1280 × 720 | 82 | Mouse confirmation after an injected write failure. The failed attempt kept 6 materials, 1 assembly, Table I and no receipt. The help text and retry stayed reachable and launch was disabled while the purchase awaited retry. On success the card showed built, the survey rail appeared and stock reached 0/0 with one receipt. |
| Shelter at 1920 × 1080 | 66 | Tab and Enter confirmed the chosen offer. The card showed Shelter I built, its canopy and posts became visible, Table remained I and stock reached 0/1 with one receipt. |
| Cold Table and Shelter reopen | 29 and 28 | Fresh Editor processes reconstructed each purchased card and world variant from saved levels. Each profile retained the same warehouse and both bank hashes. |
| Fresh campaign | 25 | Both offers were rescue-locked and readable. The Table stayed I, the reserved plot remained, and Esc restored walking. |

All 230 checks passed. The two purchase runs used separate isolated copies of the same rescued 6/1 profile. They exercised WASD and E, mouse hit-testing and keyboard focus, both prices, per-material shortages and remainders, the effect text, mission and support draft retention, and repeat confirmation. The captures use embedded PIE and include Editor chrome. The stated sizes are the verified internal viewport sizes. Evidence and captures (`GirlSavior/Saved/CampConstruction/19C/QAFinal03Table/`, `QAFinal03Shelter/`, `QAFinal03OwnedTable/`, `QAFinal03OwnedShelter/`, `QAFinal03Fresh/`). Purchase order across successive earning runs and packaged player acceptance are scheduled for 19D.

The full `GirlSavior.` Automation run passed all 210 cases, 11 with warnings, with exit 0 and zero failures or unfinished tests (`GirlSavior/Saved/CampConstruction/19C/Full01/Report/index.json`). A separate visual witness used controlled pawn placement on the already-purchased Shelter profile to frame the full roof and posts (`GirlSavior/Saved/CampConstruction/19C/ShelterCloser/ShelterI.png`). The closer capture verifies the visual result. The purchase and input evidence comes from the Table probes.

## 19D Win64 Development and player acceptance

The Win64 Development game built on UE 5.9 Preview CL 60738873. The cook completed with one reported warning for the filesystem DDC. The initial outer AutomationTool call also attempted staging and was denied access to the installed engine's generated `Intermediate/Build/BuildCookRun/StagedBuild_GirlSavior.ini`. A separate authorized archive run reused the completed filesystem cook and exited 0. The archive inventories the game binary, Pak and IoStore containers and nine required assets, including the saved Camp, both expeditions, the Table, Shelter, the material catalog and the two widgets.

Build (`GirlSavior/Saved/CampConstruction/19D/Win6403/BuildConsole.log`) · Cook (`GirlSavior/Saved/CampConstruction/19D/UATCook01/ConsoleRedirect.log`) · Stage and archive (`GirlSavior/Saved/CampConstruction/19D/UATArchive01/ConsoleRedirect.log`) · SHA-256 inventory (`GirlSavior/Saved/CampConstruction/19D/Package01Inventory.json`). Run the recorded wrappers `BuildGame.ps1 -Label Win6403`, `RunUAT.ps1 -Phase Cook -Label 01` and `RunUAT.ps1 -Phase Archive -Label 01` from the repository root. The archived game binary matches the built executable byte for byte.

The build used the working tree at base `2674683`, which already contained pending Camp source and content changes. Source asset fingerprints matched before and after the build and cook. The 19D runtime witnesses are opt-in Development checks. The rescue witness now waits for the verified pre-activation checkpoint before testing the active arena wave and gate. The archived v11 run reached this checkpoint after its old witness had already failed, while the candidate verified the checkpoint and gate on successive frames. [Fixture lesson](../Lessons/FixturesAndEvidence.md#choosing-fixtures-and-reading-test-results)

A fresh Win64 Development Editor build completed. The full `GirlSavior.` Automation run passed all 210 tests with exit 0 and zero failures or unfinished tests. All eight construction cases passed without warnings, including storage recovery, the cold replay and genuine v11 compatibility. Twelve other cases had warnings. The two newly warning-bearing cases picked up asynchronous Epic Online Services hostname-resolution warnings. The saved-map and physical input evidence remains the rendered 19C record above. Editor build (`GirlSavior/Saved/CampConstruction/19D/Editor01/BuildConsole.log`) · Full Automation (`GirlSavior/Saved/CampConstruction/19D/Full01/Report/index.json`).

### Rescue and starting stock

The candidate opened the saved Camp Table with mapped **E**, launched the fixed Quiet route with the starter pistol and empty support slots, took the building cache, evacuated Liora and returned via the final exit. The verified v12 bank at generation 15 contained the pending complete rescue receipt and **8 building materials and 1 mounting assembly**. The optional 16E live-combat telemetry assertion ended the controlled run after settlement because the run had attacks held. The original process and both banks are retained under `Witness/CandidateRescue01/Rescue/01-Play/`.

A fresh candidate process opened a copy of that saved report and acknowledged it through the normal Camp flow. Generation 16 kept the same campaign, final rescue receipt and warehouse, with the report consumed and no active expedition. The acknowledged copy under `Witness/CandidateRescueAcknowledged01/` supplies the two purchase orders and the two manual launchers. The manual profiles contain byte-identical copies of both banks and use unique save namespaces.

### Both purchase orders

Starting stock was **8/1** in both profiles. Values below are building materials and mounting assemblies in that order. Each Gathering run launched through the saved Table, acknowledged its own result, and preserved earlier purchases. Early exit after the first marked cache credited 4/0. Final exit after both marked caches credited 10/1, with the optional chest closed.

| Order | After first Gathering | After first purchase and restart | After second Gathering | After second purchase and restart |
| --- | ---: | --- | ---: | --- |
| Expedition Table II → Living Shelter I | 12/1 after early exit | 6/0, Table II, reserved shelter plot, generation 20 | 16/1 after final exit | 10/1, Table II and Shelter I, generation 29 |
| Living Shelter I → Expedition Table II | 18/2 after final exit | 12/2, Table I and Shelter I, generation 25 | 16/2 after early exit | 10/1, Table II and Shelter I, generation 29 |

The Development checks used controlled pawn placement and the saved Table interaction and widget handlers. Card and world checks covered both offer states, next commands, the Table survey details and sign, and the Shelter canopy and site sign. Each purchase appended one receipt with the exact quoted materials. The independent bank reader now applies Unreal's case-insensitive property-tag identity and rereads the original purchase files. No purchases were repeated to fix the reader.

All 12 matrix processes exited 0 with explicit passing runtime markers. Each of the four cold reads reopened the same profile, reconstructed the corresponding card and world state, rejected repeated confirmation and preserved both bank hashes. A separate fresh candidate showed both rescue-locked offers, Table I and the reserved plot. Automation also reran `HasExpeditionTableLevelTwo` checks for the future eligibility condition. Matrix, bank snapshots, process exits and receipts (`GirlSavior/Saved/CampConstruction/19D/Witness/Matrix01/`) · Fresh profile (`GirlSavior/Saved/CampConstruction/19D/Witness/Fresh01/`).

Controlled dispatch-to-first-cache times were 3.50–3.76 seconds. Dispatch-to-Camp-result times were 3.67–3.93 seconds, with zero measured health loss in all four runs. These measures include travel to the loaded map and controlled positioning. Dispatch to the verified purchase took 36.59–38.37 seconds, including process exit and relaunch. Review ordinary play time and combat risk during the independent playtest. Clocks (`GirlSavior/Saved/CampConstruction/19D/Witness/Matrix01/MeasuredTiming.json` and the four Gathering witness files).

### Zero-stock controls

The Development fixture exported a copy of the acknowledged rescue with only the two construction material entries removed. The source bank hashes matched after export. Both purchase orders went through one full and one early Gathering run. Table first went from 10/1 to 4/0, then to 8/0 and 2/0. Shelter first went from 10/1 to 4/1, then to 8/1 and 2/0. Both final cold reads restored the purchased variants and the same bank hashes. A separate profile completed two early returns. At 4/0 both offers showed a shortage of two materials and Table II also needed an assembly. At 8/0 Shelter I was affordable and Table II was missing only the assembly. All 15 control processes exited 0 with passing markers. Controls (`GirlSavior/Saved/CampConstruction/19D/Witness/ZeroControls01/ZeroControls.json`).

### Packaged save compatibility

The candidate opened a genuine unread Gathering report from the archived step 18D Win64 v11 build. It restored the saved campaign, result and all five Russian reward labels with the exact original and credited amounts. Acknowledgement made one generation advance from v11 generation 11 to v12 generation 12 and left the warehouse and both expedition receipts unchanged. The Gathering mission was available again. No tagged text size issue appeared in this same-target read. Report and bank comparisons (`GirlSavior/Saved/CampConstruction/19D/Witness/LegacyReport01/LegacyReport/Compatibility.json`).

### Player acceptance

Accepted on 2026-12-06. The player independently checked both purchase orders and restart in Win64 Development and reported that all passed. Build-time measurements and the controlled route timings above remain separate from player pacing.

The two manual launchers started from copies of the acknowledged rescue with 8/1. A third launcher started a fresh isolated campaign. The bootstrap smoke check reopened rescue generation 16 and kept both bank hashes. Retained evidence includes the manual checklist, launcher metadata, saved profiles and bootstrap log under `GirlSavior/Saved/CampConstruction/19D/`.

### Build cleanup

Removed the 19D package, cook and staging trees, verified step 19 Win64 Development game and Editor outputs, pinned v11 Editor binaries and module backups, obsolete launchers and generated build directories. Cleanup removed 51 targets, including 20 `Intermediate` directories under `Saved/CampConstruction`, and freed 5,163,999,796 bytes. All 151 evidence files covered by the check, including manual and scripted saves, retained their SHA-256 hashes. The manifest at `GirlSavior/Saved/CampConstruction/19D/Cleanup.json` records every deleted path and zero remaining targets.
