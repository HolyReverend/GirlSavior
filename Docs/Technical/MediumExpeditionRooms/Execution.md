# Step 35 execution

## Required skills

Use stage-orchestrator for progress and ue-run-tests for evidence.

## 2026-12-12

Planned against e9e853d. Pre-existing untracked Archive/AgentInstructions and Blender work and reference files excluded. User authorized the plan and implementation. Primary owns integration and evidence. Passes and gates follow the [plan](ImplementationPlan.md). No commit, player acceptance or cleanup yet. Usage unavailable.

## Catalog and native checks

The primary integrated the runtime and UE authoring. Bounded workers supplied the loop fit, Hunt admission and planner fit. Independent review identified a missing large Hunt control and grid-dependent route history. Both were corrected. The two comparison widths are disabled for normal departure. The earlier catalogs and classes remain unchanged. The new shell references are reflected properties, planner scratch arrays are local, and the existing materializer owns the spawned actors and gate teardown. No additional persistent task or run cache.

- UE 5.9 Editor saved nine metric Blueprints and the 100 cm standard, then cold-loaded their footprints, collision and entry markers. Center and both near-jamb capsule sweeps in both directions and floor traces passed across 24 → 18 → 12 m. [Module checks](../../../GirlSavior/Saved/MediumExpeditionRooms/35/CatalogsModules.json)
- Three short Liora forms have a medium pocket. EastArc also replaces the fork and merge. Five long layouts retain the 24 m blocker. The other short forms have no pocket. Four linear Hunt EastRun lengths admit an optional blocker. [Saved departures](../../../GirlSavior/Saved/MediumExpeditionRooms/35/CatalogsLayouts.json)
- Editor builds 1 and 2 passed using Build.bat GirlSaviorEditor Win64 Development -Project=<uproject> -WaitMutex -NoUBA. The authoring script ran through UnrealEditor-Cmd -ExecutePythonScript with GS35_MODE set to Modules, Catalogs and Activate. Catalogs ran again to include both Hunt comparison sizes. [Build 2](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Build2.log) · [Activation](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Activate.log)
- The focused run passed 5 tests. The full GirlSavior. run on Build 2 passed 261, including 14 with warnings. The development-only Hunt package probe was extended afterwards. Across 512 Liora layouts the test observed all ten normal forms, both plate tiers and the large blocker. It rejected displaced plate, action and cache envelopes on replay. The Hunt test logged eight blockers in 128 samples. The unchanged long courses and openings have the same signature in both grids. [Automation](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Automation2/index.json) · [Seed log](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Automation2.log)

## Reproduction

Use isolated profiles only. In Editor or Development use -GirlSaviorMediumRooms -GirlSaviorGeneratedRescuePuzzles -GirlSaviorExpeditionSeed=0 for the compact fork at baseline progress. Use -GirlSaviorSmallRoomComparison=LargeJunctions in place of -GirlSaviorGeneratedRescuePuzzles for the paired control. Planner samples at level 1 and 7 selected plates at seeds 106 and 30. A campaign snapshot and previous route can change the draw. For Hunt use -GirlSaviorHuntComparison=18 or 24 after Liora rescue. The same outgoing door controls access to the quiet approach in both. These comparisons do not substitute for ordinary launches.

Package using GirlSavior/Build/PackageGirlSaviorWin64.ps1 -Configuration Development -OutputRoot <step>/Package4 -CookCacheRoot <step>/Package1Cache, where <step> is GirlSavior/Saved/MediumExpeditionRooms/35. Retain the package until player acceptance. The Development binary SHA-256 is 80F4746DC267E80666E11EE8F740BA8F4738FC6789EFCF50E4B143ECD171D772.

## Initial integration and Package2 checks

Build 3 moved puzzle placement ahead of the linear route return. The old order skipped the Hunt actors even when planning admitted them. Package1 is superseded. [Build](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Build3.log) · [Automation](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Automation3/index.json) · [Package2](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Package2.txt). All 262 tests passed, including 13 with warnings. No failures or skipped tests. The graph checks passed for both pilots. The Liora diagram omits the optional pocket reward, so the checker warns about that leaf. The beat sheets are illustrative.

## Win64 Development on Package2

Rendered offscreen at 1280 × 720 with isolated campaign copies. The Table probes start in Camp. Cold menu checks start at the Main Menu. See [cooked evidence](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Cooked/) for arguments, logs, layouts, bank identities and images. Each rerun has its own directory.

| Evidence | Result |
| --- | --- |
| Liora01 | The authored lesson, two ordinary departures (728567754 and 251672969), double menu Continue and genuine Step 34 SouthDetour passed. Neither normal launch needed fallback. The two initial plate runs stopped at Show with uncleared threats. |
| Plates02 and Resume35 | Seeds 106 and 30 exercised tiers I and III. A fixture removed reachable enemies before Show. Mapped Show, wrong input, retry, physical steps, leaving and returning, and one cache award passed. Both pocket checkpoints and a fresh post-retreat route restored twice with the same layout, destination, run and unchanged banks. |
| Junction02 | Fresh isolated campaigns passed the paired EastArc early return and new run check, then compact rescue, final cache and support assignment. The initial Junction01 checks assumed an empty warehouse on a stocked campaign and failed at settlement. |
| Fault02 | Impossible geometry used the authored short route. Removing fallback retained preparation and byte-identical banks. Fault01 incorrectly expected the separate puzzle fallback map. |
| HuntOrdinary and HuntFull | Ordinary Table departure and cold Table restore passed. Seven additional scenarios passed covering retreat, missed objective, before/after defeat, completed target write/read and historical menu Continue. |
| HuntClosed, HuntOpened, HuntSolve01 and HuntLarge | Exact cold Table restore before solution, open without claim and open with claim. Matched 18 and 24 m controls used seed 29. HuntSolve01 also verified a single grant on a longer form. The probe positions the hero near actions, checks the retreat path, uses mapped input and crosses the gate. This does not measure natural discovery. |

The old eligible profile emits two tagged DisplayName size errors during legacy report reading. The same fixture is used for controls. New bank generations and cold reloads passed the checks above. Historical text fidelity remains unverified.

## Approach measurement

On seed 0, the paired fresh runs clocked Transition.04 to Fork at 34.740 → 37.757 s and 34.513 → 38.115 s in Package4. The center spacing is 15 versus 18 m. Walking saved 3 m and about 0.59 s. These timestamps measure waypoint arrival. They do not measure when a player first understands the choice. [Compact fork](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Cooked/Final35/Compact-0-Quiet-BranchAbort/FixedRescueFork.png) · [Large fork](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Cooked/Final35/Large-0-Quiet-BranchAbort/FixedRescueFork.png)

## Rendered Editor on Build 3

[PIE evidence](../../../GirlSavior/Saved/MediumExpeditionRooms/35/QA/) includes arguments, screenshots, bank hashes, actor locations and gate states. Launch with RunRendered.ps1 using -UseStandardShaderCache, a unique -Label, -Card, -Control and -Mode. The harness checks the DLL, map and definition hashes across each session.

- PIE-Lesson01, PIE-LioraOrdinary03 and PIE-HuntOrdinary01 passed via Main Menu, Camp, mapped E and Table handlers. Liora seed −944363506 used FirstFightTurn on the long revision 4 course. Hunt seed 1086844037 used ten rooms. Neither ordinary generated draw fell back.
- PIE-Junction18-02 and PIE-Junction24-01 passed from Camp with the base Torch. Both arms were walked out and back to the fork before early extraction. The compact fork center was (2400, 2100) cm. Its two seams were (1500, 2100) and (3300, 2100). The chest preview was on the risk side. [Outbound](../../../GirlSavior/Saved/MediumExpeditionRooms/35/QA/PIE-ForkFinal/ForkOutbound.png) · [Reverse](../../../GirlSavior/Saved/MediumExpeditionRooms/35/QA/PIE-ForkFinal/ForkReverseRisk.png)
- PIE-PlatesI-01 and PIE-PlatesIII-01 confirmed the live plates and unopened cache. PIE-Hunt18-02 confirmed the request, vase, cache and two closed gates. PIE-MenuPlates01 and PIE-TableHunt01 continued the original runs paused with matching rooms, links, gate states and cache lids. The first Hunt reader only enumerated musical puzzles. The corrected reader checks both actor classes. Initial Editor startup, world lookup and foreground failures are excluded.
- PIE-NativeI-01 and PIE-NativeIII-01 ran the actual plate interactions, retries, revisit and one-time reward in the saved shell using the cleared-threat fixture. Tier III exercised the hint after two errors.
- PIE-HuntSolve02 and PIE-HuntLarge01 staged the player at the request, vase and reward in the compact room and the large control, then used mapped E. Only the puzzle gate opened. The chest opened and the HUD kept two shards on repeat. PIE-HuntSolve01 had indexed the HUD text list as a dictionary after opening the chest.

- PIE-Rollback01 changed the departure catalog in Editor memory to the Step 34 catalog. Table Continue reopened the existing Tier III run with its exact recorded rooms, connections, gates and caches. The test did not save the modified definition.

## Final quiet junction correction

The pursuit trace in PIE-Mixed01 exposed a group reservation at the compact fork. Quiet was a low-intensity wave profile. It could still create two pursuers before the next room. Both the compact pilot and its large control now require dedicated wave-free variants for the fork and merge. Other shapes retain their existing settings. No changes to the earlier catalogs. [Prevention](../../../Archive/OldDocs/Expeditions/ShapeCatalog/ExpeditionRoomSelection/LayoutAndValidation.md#implementation-checks)

Build 4 caught a copied soft reference that still contained the old profile path after clearing it. Only nine shapes remained reachable. Package3 is excluded. The author now constructs clean variants, verifies the empty path and keeps the original module bindings separate. The planner allows a profile-free authored quiet merge with three active openings. [Build 5](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Build5.log) · [Final authoring](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Catalogs5.log) · [Automation](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Automation5/index.json) · [Package4](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Package4.txt). All ten forms returned. 262 passed including 14 with warnings, zero failed or skipped. The new assertion rejects a local wave on either medium junction.

[PIE-MixedFinal](../../../GirlSavior/Saved/MediumExpeditionRooms/35/QA/PIE-MixedFinal/Result.json) recorded six complete navigation queries and followed the same pursuer from RiskShooter through Fork into Transition.04 and back. The local group now originated in RiskShooter. [ForkReplayFinal](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Cooked/ForkReplayFinal/Cold/Result.json) verified the pinned compact course in process and twice from a cold menu. [HuntFinal](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Cooked/HuntFinal/Summary.json) confirmed the claimed chest, no duplicate grant and cold restore.

[Final35](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Cooked/Final35/Summary.json) repeated paired early exit and fresh identity, an ordinary departure, cold menu and Step 34 restore. [RescueFinal](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Cooked/RescueFinal/Summary.json) completed the risk route, rescue and support assignment with suppressed attacks. [PlatesFinal](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Cooked/PlatesFinal/Summary.json) repeated Tier I. The compact fork and merge both logged profile=None during passage and return. PIE-ForkFinal and PIE-LargeFinal repeated both branch visits, returns and early extraction. Both passed with no local group reservations or commits at either junction. The earlier tests above retain their original build labels.

## Limits and player checks

The live Tier I pressure run in Plates02 recorded an interrupted display, retreat, retry, claim and rescue, then failed the stocked warehouse comparison. Plates03 and Plates04 compared against prior stock. Plates05 used a fresh campaign. All three solved and claimed before defeat later in the mission. No successful live end-to-end pressure run is claimed. [Pacing](../../OpenItems/GS-006-ExpeditionPacing.md) tracks the later fight. The scripted compact rescue in Junction02 used suppressed attacks.

The mixed seam sweeps cover the capsule and floor. The same live pursuer crossed the 24 → 18 → 12 chain and returned in PIE-MixedFinal. The cooked game verified player traversal. A separately tracked cooked pursuer remains unverified. The test matrix samples different gate states and entry points. It does not cover every state through every menu. The automated witnesses do not measure uncoached player comprehension.

The archived test instructions used the [local launchers](../../../GirlSavior/Saved/MediumExpeditionRooms/35/) with Package4 present. PlayFork18.cmd and PlayFork24.cmd compare the same choice. PlayPlatesI.cmd and PlayPlatesIII.cmd select the musical pocket. PlayHunt18.cmd and PlayHunt24.cmd select the door. Each starts in Camp on a separate copy. Pick the matching card at the Table and keep the base Torch. The launchers described here were provided for player acceptance. See the cleanup record for their current status.

1. At the fork and on return identify both routes, risk and reward without walking to each door. Compare when the choice becomes clear.
2. In the pocket check the display, plate marks and exit during interruption and return. At 1280 × 720 the left plate is partly outside the [Show frame](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Cooked/Plates02/TierI-106-Quiet-MusicalPlates/15D-MusicalPlatesShow.png).
3. In the Hunt locate the request, vase, way back and chest. Confirm the final objective remains clear after opening the nearer gate.

## Player acceptance

On 2026-12-12 the player confirmed that Step 35 passed acceptance and requested temporary-file cleanup. The verdict covers the pilot as delivered. Further pacing and readability checks across the catalog remain in [GS-006](../../OpenItems/GS-006-ExpeditionPacing.md), [GS-036](../../OpenItems/GS-036-ExpeditionRoomSelection.md) and [GS-037](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md). The next roadmap item is [Step 36](../Roadmap/ExpeditionGeneration.md#step-36).

## Accepted build cleanup

Removed Package1 through Package4, the shared cook cache for those builds, isolated intermediate outputs, and the six manual launchers. The 60 cleanup targets accounted for 15.95 GiB. Retained 145 build and crash evidence files, and verified all 154 save files by SHA-256. The final scan found no packaged game executable or Intermediate directory in the Step 35 workspace. To rerun the Win64 controls, rebuild using the command in Reproduction. [Cleanup record](../../../GirlSavior/Saved/MediumExpeditionRooms/35/Cleanup.json) · [Preserved build evidence](../../../GirlSavior/Saved/MediumExpeditionRooms/35/BuildEvidence/)
