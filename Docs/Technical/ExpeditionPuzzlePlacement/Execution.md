# Step 69 · Shared puzzle placement

18 December 2026 · [Design](../../GameDesign/Mechanics/Expeditions/Puzzles/ExpeditionPuzzles.md#как-сборка-выбирает-головоломку) · [Roadmap](../Roadmap/FurtherMechanics.md#step-69) · [Verification plan](Verification.md). Implemented on local base `87c9a6c0`. The player confirmed that the revised build worked and accepted Step 69 and the entire [Further mechanics](../Roadmap/FurtherMechanics.md) section on 2026-12-18. This includes the guaranteed pit chest alongside elite detours. The next step is [Camp platform](../Roadmap/CampObjects.md).

## Acceptance cleanup

On 2026-12-18 removed Packages A–E including cooks and staging, the Play folder with 14 shortcuts and manual profiles, isolated QA saves and caches, three temporary legacy copies and the three Pit69 profiles under Seamless64. The cleanup removed 16.87 GiB of files. No executables, packaged containers, shortcuts, save banks or Intermediate directories remained in the step folders. [Build fingerprints](../../../GirlSavior/Saved/Step69Evidence/BuildHashes.json), [manual logs](../../../GirlSavior/Saved/Step69Evidence/PlayerLogs/), captures and test reports remain available. The preview manifests record the former launches. Recreating them requires fresh test banks. The original historical fixtures and player campaign were untouched.

## Pit chest revision · Package E

After manual feedback the [Betraying Floor](../../GameDesign/Mechanics/Expeditions/Traps/BetrayingFloor.md) always has a chest on new routes. Earlier the first eligible trial could take the only trap reward and a sealed elite excluded it entirely. The generator assigns that reward after all trap families are known, with priority for the pit. Only this trap may coexist with the elite reward. Existing variants remain available for saved journeys. All seven catalogs gained the tier III trial with its original pursuit group. [Fresh readback](../../../GirlSavior/Saved/Step69/FloorReopen.log) saved zero packages.

[Automation](../../../GirlSavior/Saved/AutomationRuns/run-sj1euvbu/Summary.json) passed 329 tests. [Updated sweep](../../../GirlSavior/Saved/Step69Evidence/FloorE/Routes.csv) found 255 rewarded pits in 5,760 routes, including 102 with an elite detour. The tier counts were 169, 76 and 10. [Hunt 29](../../../GirlSavior/Saved/Step64Evidence/Pit69EliteE/Walk.log) verified the chest on the original seed 0 route with an elite, a claim on the bottom and an ascent. [Cold Continue](../../../GirlSavior/Saved/Step64Evidence/Pit69ColdE/Walk.log) retained the opened chest and exact bag. [Liora III](../../../GirlSavior/Saved/Step64Evidence/Pit69MixedE/Walk.log) verified the claim and live pursuit.

[Package E](../../../GirlSavior/Saved/Step69/PackageE.log) uses the same build command as D with output root `GirlSavior/Saved/Step69/PackageE`. Executable SHA-256 `CAEF694A75C8C803DACE7EA1D5F33509AB28E092A814F97C0EFA1D8BBD9445DF`. The [updated manifest](../../../GirlSavior/Saved/Step69Evidence/PreviewE.json) replaces 01 and 11 with freshly generated runs. [14](../../../GirlSavior/Saved/Step69Evidence/QA/PitPreviewE/Walk.log) starts at the intact plate. The earlier package results below describe the initial placement change.

## What changed

Revision 5 plans require a separate terminal side puzzle and exactly one tier I blocker from 30 physical rooms. The count covers both legs and the detours. The gate sits after early extraction, after any merge and before the protected milestone. Weapon replays finish by clearing the required encounter, so the gate precedes that battle. The objective lock remains separate. Closing the puzzle edge must leave the action and early exit connected and the required milestone inaccessible without detours. Reopening it must admit the milestone while keeping the final lock intact.

The fitter draws from compatible catalog rows, retries at constant size and refuses a departure if mandatory roles cannot fit. A 31-room rescue needs three detours and room for both the gate and a quiet approach. The compact one-room legs used by earlier tight layouts cover 31 and 32. Small forks retry the terminal families with combat approaches when the larger side modules prevent a combat majority. The paired battle draw, tier selection and trap spacing remain in force.

The [authoring script](../../../GirlSavior/Tests/AuthorSharedPuzzleCatalogs.py) copied the two medium straight assignments into six embedded recipes. It uses separate runtime IDs to avoid the older authored Liora junction. Hunt IDs stayed intact. [Write](../../../GirlSavior/Saved/Step69/Author2.log), [repeat](../../../GirlSavior/Saved/Step69/Author3.log) and [fresh readback](../../../GirlSavior/Saved/Step69/Reopen.log) reported 6, 0 and 0 changed packages. No art assets or levels were changed.

Both synchronous and staged preparation pass the projected gate and Plates by value. Standard challenges retain their handlers. The materializer owns the spawned actors and the route looks up each captured state by room and puzzle ID. Independent cache IDs use the existing runtime loot set. A standard-only plan derives its reward bracket without a required Plates actor. Release clears both actor references. Each bind replaces the local award values. Worker tasks carry plan snapshots and the game thread resolves actor classes and definitions. Door return, repeat binding, suspended re-entry and cold restore were exercised. No long-duration memory soak was performed.

## Generation evidence

[Baseline](../../../GirlSavior/Saved/AutomationRuns/run-7eqkhs3i/Summary.json) and [integrated run](../../../GirlSavior/Saved/AutomationRuns/run-90cl4a93/Summary.json) used the same nine profiles, levels 1–10 and seeds 0–63. [Comparison](../../../GirlSavior/Saved/Step69Evidence/Comparison.json) · [Per-route CSV](../../../GirlSavior/Saved/Step69Evidence/Routes.csv) · [Reader](../../../GirlSavior/Tests/ComparePuzzle69.py).

| Measure | Before | Step 69 |
| --- | ---: | ---: |
| Accepted requests | 5,760 | 5,760 |
| Maps with 30 or more rooms | 1,216 | 1,216 |
| Gates | 128 | 1,216 |
| Key / Door | 66 / 62 | 627 / 589 |
| Gate with Plates | 0 | 621 |
| Four detours | 320 | 320 |
| Terminal Plates / Chests / Mirrors / Gallery | 5,632 / 709 / 706 / 745 | 2,513 / 1,637 / 1,742 / 1,842 |
| Combat halls / traps | 53,330 / 1,684 | 52,832 / 1,381 |

No size or spur-count mismatch. 345 selected routes used a placement or combat reserve. Each profile produced all four sole-terminal families and both blockers alongside Plates. The uniform initial family draw is subject to geometry and combat-density checks. Short Gathering plans disproportionately admit the compact Plates room. The extra mandatory gates and challenge spacing also reduce trap counts. Keep both effects under [pacing review](../../OpenItems/GS-036-ExpeditionRoomSelection.md). Hunt level 1 seeds 0, 1, 2 and 6 show sole Chests, Mirrors, Gallery and Plates. Level 8 seeds 0 and 4 show vase and statue. Thirty is a synthetic size because no stock level lands on it. The isolated test fixes both size limits and a neutral length weight.

Editor Automation passed all 329 cases, 25 with warnings. The two pre-discovery condition messages and the Fab dependency warning persist. The new warning against the preceding run was an empty UnrealCanvasBridge tool list. Negative generation tests deliberately reject missing gates, missing terminal content and impossible placement. Coverage includes closed and open reachability, malformed graphs, the alternate blocker after an invalid anchor, deterministic assignments, the visit ledger and settlement retry. The baseline unity build also needed explicit qualification of the wall enum in the Boulder test. A partial Editor rebuild saw inconsistent mission metadata. Rebuilding the affected header and verifying through Camp resolution restored all seven cards.

## Saved journeys

The checkpoint byte format is unchanged. Before Step 68, the visit signature omitted the reflected Boulder contact array. Its addition changed even an empty array's contribution to the hash. Package C rejected the old suspended Hunt and rescue in Main Menu. Revision 4 now accepts an exact historical signature only for eligible pre-Boulder side records and reuses the verified signature for later events. A changed geometry binding still fails. [Prevention](../Lessons/CampaignStorage.md#frozen-route-signatures).

Package D reopened isolated pre-change [Hunt 15](../../../GirlSavior/Saved/Step69Evidence/QA/OldHuntD/Results.json), [rescue 50](../../../GirlSavior/Saved/Step69Evidence/QA/OldLioraD/Results.json) and [Gathering 14](../../../GirlSavior/Saved/Step69Evidence/QA/OldGatherD/Results.json) through Main Menu and the original door. All three kept the old run and route signature, returned physically and suspended again. The Win64 banks did not reproduce their signatures when decoded directly by the Editor. Compatibility was verified in the target that wrote the banks. Cross-target transfer remains unverified.

## Playable evidence and handoff

The [runner](../../../GirlSavior/Tests/RunPuzzle69Roster.ps1) used isolated profiles, D3D11 and 120 FPS. Rendered [PIE Hunt](../../../GirlSavior/Saved/Step69Evidence/QA/PIEHuntB/Results.json) and [eight other PIE cases](../../../GirlSavior/Saved/Step69Evidence/QA/PIE69Doors/Results.json), then [Win64 Hunt](../../../GirlSavior/Saved/Step69Evidence/QA/GateA/Results.json) and [eight other Win64 cases](../../../GirlSavior/Saved/Step69Evidence/QA/DoorsA/Results.json) verified the Camp door, route registration and initial save. These early probes staged a marker before combat activation. Package B instead entered the expedition normally, staged the approach, crossed the real threshold and waited for the live checkpoint. The first pair probe stepped straight between pads. Package C sampled the grounded bypass between notes, then checked acceptance before advancing. Package D added historical signature compatibility.

Package D verified [vase then Plates](../../../GirlSavior/Saved/Step69Evidence/QA/GateFirstD/Results.json) and [Plates then vase](../../../GirlSavior/Saved/Step69Evidence/QA/PlatesFirstD/Results.json) on the same layout. After each solve the probe compared both unlock flags and the two different gates. It crossed into QuietApproach, waited for the live checkpoint and restarted the process with [two unclaimed rewards](../../../GirlSavior/Saved/Step69Evidence/QA/CloseD/Results.json) or [two claimed rewards](../../../GirlSavior/Saved/Step69Evidence/QA/ClaimD/Results.json). The latter also rejected duplicate claims. [Hunt seed 4](../../../GirlSavior/Saved/Step69Evidence/QA/HuntReturnD/Results.json) and [Shotgun replay](../../../GirlSavior/Saved/Step69Evidence/QA/ReplayReturnD/Results.json) confirmed fresh entry and return to Camp. Existing navigation bounds warnings still occur when releasing a streamed level.

Run `GirlSavior/Build/PackageGirlSaviorWin64.ps1 -OutputRoot GirlSavior/Saved/Step69/PackageD` with a fresh output root to reproduce the Development archive. [Package D log](../../../GirlSavior/Saved/Step69/PackageD.log) · Win64 Development · SHA-256 `551D737DD9A0086BDFC436CCA20FF7640D9292DBA91566A24BD5B5FE374599C2`.

All 13 entries in the [preview manifest](../../../GirlSavior/Saved/Step69Evidence/Preview.json) have a separate cold Continue check on D. The [shortcut builder](../../../GirlSavior/Tests/PreparePuzzle69Preview.ps1) verifies the target hash and original banks. It creates a new copy per launch in `GirlSavior/Saved/Step69/Play`. All link destinations were checked. [Manual input handoff](../../../GirlSavior/Saved/Step69Evidence/ManualCheckD/Walk.log) used the launch options from 03 offscreen.

- 01–02 compare a sole Three Chests detour on 29 with a Key on 30.
- 03–04 start on the same 34-room layout at opposite puzzles. 09–10 resume after both solves, before or after collecting both rewards.
- 05–08 cover a four-spur rescue, the two 33-room weapon replays and Gathering.
- 11–13 start at the entrance for 29, 30 and 50 rooms. Use these for complete playthroughs.

The acceptance is an overall verdict. Uncoached timing, collision under pursuit and matched loot comparisons remain separate playtest topics.
