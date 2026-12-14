# Step 50 execution · 14 December 2026

[Plan](ImplementationPlan.md) · [Acceptance matrix](Verification.md) · [Current directed lap](#directed-footprints)

## Player acceptance and cleanup

On 14 December 2026 the player accepted [step 50](../Roadmap/PlayableBaseline.md#step-50) with the vase, directed footprints, timed retry and final gold wave. [Step 51, Three Chests](../Roadmap/PlayableBaseline.md#step-51), followed.

Removed the temporary build payloads for Package1–4, DirectedPackage1, DirectedPackage3 and GoldPackage, their cook and staging copies, isolated caches, Intermediate folders and three local launch shortcuts. No game executable, packed container or Intermediate directory remains under this step. All 204 retained save files matched their [pre-cleanup hashes](../../../GirlSavior/Saved/CapriciousDoor50/RetainedSaveHashes.csv). Kept logs, captures, test results and reusable probe scripts. Rebuild into a fresh output directory before running a packaged probe again. No additional gameplay run was needed for closeout.

## Gold success wave · 14 December

The live solution now plays [one travelling pulse](Presentation.md#successful-lap) before removing the prints permanently. This replaces the persistent green solved pose in earlier captures. The actor takes the start before unlock, drives the existing transient material instances and stops ticking after the fade. No timer, additional geometry or checkpoint field. The initial authoring log records a missing input while the new pin was being connected. The completed graph passed its checks and subsequent Editor and cook runs showed no fallback for this material.

[GoldBuild](../../../GirlSavior/Saved/CapriciousDoor50/GoldBuild.log) and [GoldSuite](../../../GirlSavior/Saved/CapriciousDoor50/GoldSuite/index.json) passed. There were 261 successful tests including 20 with warnings, none failed or unfinished. CapriciousDoor tests checked all starts in both directions, common hold, fade, retirement, silent restore and rewind. [Rendered PIE](../../../GirlSavior/Saved/CapriciousDoor50/PIE/GoldPIE/Verdict.json) used Hunt seed 4. The [trace](../../../GirlSavior/Saved/CapriciousDoor50/PIE/GoldPIE/CelebrationFrames.json) measured ordered peaks from 0.091 to 0.878 seconds, 18 distinct fading samples and full disappearance at 3.016 seconds. The gate was open with the separate chest closed on the first solved frame. [Wave](../../../GirlSavior/Saved/CapriciousDoor50/PIE/GoldPIE/06-GoldWave.png) · [Shared glow](../../../GirlSavior/Saved/CapriciousDoor50/PIE/GoldPIE/07-SharedGold.png) · [Bare floor](../../../GirlSavior/Saved/CapriciousDoor50/PIE/GoldPIE/09-FootprintsGone.png)

The final launchers used [GoldPackage](../../../GirlSavior/Saved/CapriciousDoor50/GoldPackage.log).

The [clockwise Win64 run](../../../GirlSavior/Saved/CapriciousDoor50/GoldClock/Statue/Game.log) on seed 18 captured the [moving gold front](../../../GirlSavior/Saved/CapriciousDoor50/GoldClock/Statue/User/Saved/CapriciousDoorProbe/CapriciousStatue/05-solved.png), crossed before claim and verified single delivery. [Cold Continue](../../../GirlSavior/Saved/CapriciousDoor50/GoldClock/StatueReadSolved/Game.log) restored the solved gate and closed chest. Both processes exited 0.

## Directed footprints

On 14 December the player reported the first implementation worked well and requested mandatory travel direction and diegetic feedback. The following revision supersedes free direction choice, immediate retry, the original material budget and the earlier player launchers described below. Keep the vase and gate flow. [Revised rules](../../GameDesign/Mechanics/Expeditions/Puzzles/CapriciousDoor.md) · [Visual sequence](Presentation.md#footprint-material)

Use the build and Automation commands below with Directed3, DirectedSuite3 and DirectedPackage3 as the output labels. UE 5.9.0 [Editor](../../../GirlSavior/Saved/CapriciousDoor50/Directed3.log) SHA-256 `5912BE99F4583C893CAC4BF0D82B4300018EDB1891AE1CB248FCCF8197698EDF`. [Full Automation](../../../GirlSavior/Saved/CapriciousDoor50/DirectedSuite3/index.json) passed 261, including 20 with warnings and no failed or unfinished tests. The six puzzle and Hunt selection checks passed without warnings. [Log](../../../GirlSavior/Saved/CapriciousDoor50/DirectedSuite3/Tests.log) records 4,076 positive and 4,116 negative signs across 8,192 route seeds. All 12 starts were exercised with both orientations, including wrong first neighbours, later reversals, turns without moving and blocked re-entry. A review found that a gap sample could survive combat with a zero counter. Interrupt now clears the positional history and keeps an ongoing failure delay. A gap-to-gap regression crosses a print under interruption.

The first material commandlet could not compile using NullRHI. Authoring with rendering enabled and [fresh readback](../../../GirlSavior/Saved/CapriciousDoor50/PrintRead3/Author.log) validated the dedicated unlit translucent material. The first directed game check showed the marks under the base Torch. A final refinement included a soft radial halo under each sole. The assembled mesh kit contains 4,983 triangles in 21 sections and 10 mesh components. Registered components retain the per-section instances. Repeated setup and double reset passed. The actor owns the game-time sequence and there are no delayed callbacks.

[Rendered PIE](../../../GirlSavior/Saved/CapriciousDoor50/PIE/DirectedPIE/Result.json) passed with seed 4 and the level 8 route-length override. The hero started on print 9, with print 8 required. Print 10 ended the attempt. The [240-frame trace](../../../GirlSavior/Saved/CapriciousDoor50/PIE/DirectedPIE/FootprintFrames.json) measured full disappearance at 0.858 s, first returning opacity at 3.358 s and readiness at 4.008 s. Walking across 9 and 8 during the 2.500 s invisible interval earned no progress. The retry kept its sign and closed at 9. The quiet test staged the hero on the inside west landing after Table travel. The closed chest remained optional, granted two shards once and left the objective gate shut. [Jade](../../../GirlSavior/Saved/CapriciousDoor50/PIE/DirectedPIE/07-JadeBehindStatuePrint2.png) · [Red](../../../GirlSavior/Saved/CapriciousDoor50/PIE/DirectedPIE/06-PeakRed.png) · [Hidden](../../../GirlSavior/Saved/CapriciousDoor50/PIE/DirectedPIE/06-HiddenFootprints.png) · [Returning](../../../GirlSavior/Saved/CapriciousDoor50/PIE/DirectedPIE/06-ReturningFootprints.png) · [Ready](../../../GirlSavior/Saved/CapriciousDoor50/PIE/DirectedPIE/06-RingReady.png)

[Win64 Development](../../../GirlSavior/Saved/CapriciousDoor50/DirectedPackage3.log) SHA-256 `0E0C456F03F63B0CB910BF0BE256A8D64FE1898F20736281AE8AFFF069FB61F0`. The cook included M_CapriciousFootprint with zero errors and the filesystem DDC deprecation warning. The [runner](../../../GirlSavior/Saved/CapriciousDoor50/VerifyDirected.ps1) uses fresh UserDir copies at WithClock and AgainstClock. Clockwise used seed 18 and counterclockwise used seed 4.

The [clockwise layout](../../../GirlSavior/Saved/CapriciousDoor50/WithClock/Statue/Game.log) tested stepping out, a [later reversal](../../../GirlSavior/Saved/CapriciousDoor50/WithClock/StatueReverse/Game.log) and cold Continue before and after the solve. The [counterclockwise layout](../../../GirlSavior/Saved/CapriciousDoor50/AgainstClock/StatueWrongWay/Game.log) rejected a wrong first neighbour, handled [pursuit](../../../GirlSavior/Saved/CapriciousDoor50/AgainstClock/StatuePressure/Game.log) and restored the [claimed reward](../../../GirlSavior/Saved/CapriciousDoor50/AgainstClock/StatueReadClaimed/Game.log). Both directions reached manual control on isolated profiles. Human comfort with the new timing remains open in [GS-037](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md).

## Initial version

Started on main at 790414d, 15:07 Moscow planning checkpoint. The working tree includes accepted step 49, modified runtime and asset files, design, art and unrelated Blender work. No running Editor at inspection. Preserve these changes and use isolated test profiles. No commit or publication.

The plan preceded implementation. The saved Hunt [row inspection](../../../GirlSavior/Saved/RunawayKey49/Read.log) and the existing materializer establish the two anchors and cache. The 300 cm outer radius leaves 180 cm to the side wall and 120 cm to the centre line. The pass through the room remains open on the opposite side.

## Integration and first checks

The request draw runs only on a fresh Table departure. The saved row admits an 18 m straight room at yaw zero. Level 8 route-length override, Hunt seed 4 selects the statue and seed 0 selects the vase, both in 34 rooms. The actor owns the registered art, a separate simple plinth blocker and the local portrait light. Rebind resets the weak art handles, reuses the blocker and light, and the actor clears the attempt and stops ticking on solve. Visibility and transforms carry reactions. No timers or delayed reward callbacks.

[Focused](../../../GirlSavior/Saved/CapriciousDoor50/Focused/index.json) passed 23 tests. Review found different visual and physical track widths, a stale threat preview during live steps and a probe checking the hint after leaving its reach. Both borders now use HalfWidthCm, active attempts check live enemies every sample, and the probe checks the hint while still in reach. [Full3](../../../GirlSavior/Saved/CapriciousDoor50/Full3/index.json) failed the 5,000-triangle cap after adding chips. Reducing the flat bands to 48 segments brought the kit to 4,907 triangles. [Full4](../../../GirlSavior/Saved/CapriciousDoor50/Full4/index.json) passed 261, including 20 with warnings. Three sampled builds used 10 mesh components, 21 sections and 1.218–1.340 ms including registration. Seed 50 repeated exactly and 599 changed geometry. This is a local CPU sample.

Package1 stopped at C4459 in a Development probe. Renaming its arrival tolerance removed the shadowed radius. Package2 passed the [statue](../../../GirlSavior/Saved/CapriciousDoor50/A/Statue/Game.log), [vase](../../../GirlSavior/Saved/CapriciousDoor50/A/Vase/Game.log), [controlled pursuit](../../../GirlSavior/Saved/CapriciousDoor50/B/StatuePressure/Game.log) and [mapped shot and dash](../../../GirlSavior/Saved/CapriciousDoor50/B/VaseImpact/Game.log). [Backlit bust](../../../GirlSavior/Saved/CapriciousDoor50/A/Statue/User/Saved/CapriciousDoorProbe/CapriciousStatue/03-partial-lap.png) showed severe self-shadowing on the face. Build5 adds a short-range, shadowless warm fill. Game entry is the Camp Table with a copied test bank. After leaving the ward the probes stage the hero just outside the west seam, then walk. No player timing follows from these runs.

## Rendered Editor

[Statue](../../../GirlSavior/Saved/CapriciousDoor50/PIE/Statue-Build5D/Result.json) and [vase](../../../GirlSavior/Saved/CapriciousDoor50/PIE/Vase-Build5A/Result.json) passed on Build5, Editor module SHA-256 `C55B1A6011BE4657A4353B2F27A0648660E5E4207AB52EC4B135B3B3C3BB57EB`. The [launcher](../../../GirlSavior/Saved/CapriciousDoor50/PIE/RunPIE.ps1) takes Label, Request, Seed and ExpectedBinarySHA256. With the base 950 cm Torch and sound muted the fixture used Table widget handlers, then mapped movement and E. Staging just inside the west landing skipped other encounters. The first scripted attempts had an inaccessible property lookup, a [naturally blocked approach](../../../GirlSavior/Saved/CapriciousDoor50/PIE/Statue-Build5B/01-Approach.png) and a stop short of interaction range. The corrected probe observes the actor components and approaches within the volume.

Both closed gates stopped the hero near X 846 at a 900 cm seam. Repeated reading showed the same hint. The lap test tried E at the first print, reversed, retreated to the west landing, returned and walked from print 9 to 9 via every print. The measured 3.726 seconds include captures during the successful lap alone. [Approach](../../../GirlSavior/Saved/CapriciousDoor50/PIE/Statue-Build5D/04-RingApproach.png) · [Backlit face after fill](../../../GirlSavior/Saved/CapriciousDoor50/PIE/Statue-Build5D/06-BehindStatuePrint2.png) · [Closed ring](../../../GirlSavior/Saved/CapriciousDoor50/PIE/Statue-Build5D/07-SolvedProp.png) · [Broken vase](../../../GirlSavior/Saved/CapriciousDoor50/PIE/Vase-Build5A/07-SolvedProp.png)

Both runs crossed the open seam on foot before claim with an empty bag. Returning to the chest awarded two Twilight Alloy Shards once. Repeat E preserved bag and generation and the inlay stayed off. The objective gate remained shut. At very close range the current hero capsule overlaps the vase. [Reversal](../../../GirlSavior/Saved/CapriciousDoor50/PIE/Statue-Build5D/06-Reversal.png) showed the hero covering most of the mark. Build6 extends the arms and adds enamel contrast to the start, next and broken marks.

## Final builds and reproduction

[Build6](../../../GirlSavior/Saved/CapriciousDoor50/Build6.log) produced Editor module SHA-256 `9F5DB6FAF9EB66733CC4216D04E17E081CBFB7B8A6842DD1F580B458318086DB`. [Full6 report](../../../GirlSavior/Saved/CapriciousDoor50/Full6/index.json) and [log](../../../GirlSavior/Saved/CapriciousDoor50/Full6/Tests.log) agree on 261 successful tests, 20 with warnings, zero failed or unfinished and exit 0. No warnings in the five Capricious tests or HuntBlockingPuzzle. The final statue kit used 4,971 triangles, 10 meshes, 21 sections and one shared material. Measured construction and registration took 1.419–1.671 ms across two runs of seed 50 and one of 599. The separate light, common gate, chest and reward path are outside those mesh figures. The rotating surfaces use smooth normals and Hermite sweeps. [Shader source](../../../GirlSavior/Tests/AbyssPuzzleSurface.ush) controls dirt, pits, polished patches, roughness and three groove patterns.

[Package4](../../../GirlSavior/Saved/CapriciousDoor50/Package4.log) produced game SHA-256 `C034224F7938061B7AD7EE9E13D8D973A4DFF83261FDEA98637952A3F5694737`. Cook reported zero errors and one warning for the filesystem DDC. Build from the repository root in PowerShell with UE 5.9.0. Use a fresh output name when rerunning.

```powershell
$engine = 'C:/Program Files/Epic Games/UE_5.9/Engine'
$project = (Resolve-Path GirlSavior/GirlSavior.uproject).Path
$out = (Resolve-Path GirlSavior/Saved/CapriciousDoor50).Path
& "$engine/Build/BatchFiles/Build.bat" GirlSaviorEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE
& "$engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$project" -NullRHI -NoSound -unattended -NoSplash -nop4 -NoLiveCoding -NoCrashDialog -NoZenAutoLaunch '-DDC=(EnginePak=InstalledEnginePak,Local)' "-LocalDataCachePath=$out/AutoDDC" '-ini:Engine:[/Script/PythonScriptPlugin.PythonScriptPluginSettings]:bRunPipInstallOnStartup=False' -GirlSaviorStep39ReadLegacyBanks "-UserDir=$out/Full6/User" '-ExecCmds=Automation RunTests GirlSavior.' '-TestExit=Automation Test Queue Empty' "-ReportExportPath=$out/Full6" "-abslog=$out/Full6/Tests.log"
& ./GirlSavior/Build/PackageGirlSaviorWin64.ps1 -Configuration Development -OutputRoot "$out/Package4" -CookCacheRoot GirlSavior/Saved/RuntimeExpeditionGeneration/38/DDC
& "$out/Run.ps1" -Package Package4 -Run Final -SourceRun Final -Cases 'Statue,Vase,StatueWriteClaimed,VaseWriteClaimed,StatueReadBefore,StatueReadSolved,StatueReadClaimed,VaseReadBefore,VaseReadSolved,VaseReadClaimed,StatuePressure,VaseImpact'
```

[Fixed rescue](../../../GirlSavior/Saved/CapriciousDoor50/Fixed/Game.log) ran on Package3, before the final statue-only contrast change. The quiet branch used controlled enemy clearance. Movement stopped at the closed gate, returned to early extraction and came back to the marked vase. Mapped E solved the request, the player crossed on foot with the reward still closed, and manual claim credited three Echo Threads once. Both result markers passed and the process exited 0.

Build outputs were retired at [acceptance](#player-acceptance-and-cleanup).

## Final rendered verification

[Build6 statue verdict](../../../GirlSavior/Saved/CapriciousDoor50/PIE/Statue-Build6/Verdict.json) and [state samples](../../../GirlSavior/Saved/CapriciousDoor50/PIE/Statue-Build6/Result.json) confirm the repeat run with the final geometry, 13 captured images, stable fixture and binary, exit 0. [Reversal](../../../GirlSavior/Saved/CapriciousDoor50/PIE/Statue-Build6/06-Reversal.png) now shows the arms outside the feet. The old progress cleared and print 10 was already a valid new first contact during the flash. [Next footprint](../../../GirlSavior/Saved/CapriciousDoor50/PIE/Statue-Build6/06-BehindStatuePrint2.png) shows the chevrons even against bright stone.

The packaged [statue](../../../GirlSavior/Saved/CapriciousDoor50/Final/Statue/Game.log) and [vase](../../../GirlSavior/Saved/CapriciousDoor50/Final/Vase/Game.log) runs each reached the next room before taking the reward. [Live lap](../../../GirlSavior/Saved/CapriciousDoor50/Final/Statue/User/Saved/CapriciousDoorProbe/CapriciousStatue/03-partial-lap.png) · [Stepping out](../../../GirlSavior/Saved/CapriciousDoor50/Final/Statue/User/Saved/CapriciousDoorProbe/CapriciousStatue/04-lap-reset.png) · [Vase interaction](../../../GirlSavior/Saved/CapriciousDoor50/Final/Vase/User/Saved/CapriciousDoorProbe/CapriciousVase/03-cracked-vase.png) · [Fragments](../../../GirlSavior/Saved/CapriciousDoor50/Final/Vase/User/Saved/CapriciousDoorProbe/CapriciousVase/05-solved.png)

The writer runs saved the initial west entry, the outbound checkpoint with a closed chest, and in separate runs the outbound checkpoint after claim. The Table resumed each copied bank in a new process. The probe compared the run, marker, binding signature, source pair, variant, awards, gate, chest, bag and mission state. The unsolved ring had zero progress.

| Request | Before | Solved | Claimed |
| --- | --- | --- | --- |
| Statue | [Closed gate](../../../GirlSavior/Saved/CapriciousDoor50/Final/StatueReadBefore/Game.log) | [Closed chest](../../../GirlSavior/Saved/CapriciousDoor50/Final/StatueReadSolved/Game.log) | [Empty chest](../../../GirlSavior/Saved/CapriciousDoor50/Final/StatueReadClaimed/Game.log) |
| Vase | [Intact](../../../GirlSavior/Saved/CapriciousDoor50/Final/VaseReadBefore/Game.log) | [Closed chest](../../../GirlSavior/Saved/CapriciousDoor50/Final/VaseReadSolved/Game.log) | [Empty chest](../../../GirlSavior/Saved/CapriciousDoor50/Final/VaseReadClaimed/Game.log) |

All 12 [Win64 cases](../../../GirlSavior/Saved/CapriciousDoor50/Matrix.csv) have exit 0 and matching pass markers. The [pursuit run](../../../GirlSavior/Saved/CapriciousDoor50/Final/StatuePressure/Game.log) inserted a controlled living pursuer during the lap and removed it after the reset. The [vase impact run](../../../GirlSavior/Saved/CapriciousDoor50/Final/VaseImpact/Game.log) checked a mapped shot and a movement component dash ending in reach before a successful E. Both then checked single delivery.

## Player review deferred

The player initially deferred review. Timed offscreen checks reached player control for the [statue](../../../GirlSavior/Saved/CapriciousDoor50/Handoff/StatueManual/Game.log) and [vase](../../../GirlSavior/Saved/CapriciousDoor50/Handoff/VaseManual/Game.log) with exit 0.

## Remaining checks

No uncoached player verdict, audible cough check, active support pass, forced loot-unlock failure, long-term memory trace or GPU comparison. The movement traces cover 12 starts in both directions. The rendered runs cover specific starts, with controlled staging. Timings do not establish the 5–20 second player target. [GS-037](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md) owns the remaining player checks.

The primary handled integration, builds and Win64. The procedural agents owned the new geometry, the QA agent owned PIE and the reviewer checked code and test coverage. The detailed profiles are specified in AGENTS.md. Actual token cost and execution effort metadata were unavailable. No savings estimate.

## Required skills

Use `stage-orchestrator` for progress, `ue-run-tests` for reported outcomes and `girlsavior-visual-review` for captured evidence.
