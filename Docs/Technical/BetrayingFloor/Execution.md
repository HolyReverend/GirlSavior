# Step 64 execution · 2026-12-17

[Plan](ImplementationPlan.md). User requested planning then implementation. Baseline f1b5d922 with unrelated untracked Archive/AgentInstructions, Blender drafts and Tests/__pycache__. No active editor observed. No campaign reset, publication or player acceptance authorized by this record.

Plan and implementation complete. Scripted integration verified within the scope below. Player acceptance recorded below. Primary owns integration, builds and records. The procedural specialist owns mesh, material and feedback. Two bounded workers supplied layout and reward wiring. Independent review caught the missing staged-loot branch, incompatible compact turn and mixed encounter classification. QA owns isolated rendered PIE. Usage and combined cost unknown.

## Route generation

AuthorBetrayingFloor.py appended five variants per mission using the embedded catalog. [Save](../../../GirlSavior/Saved/Author64b.log) and [fresh readback](../../../GirlSavior/Saved/Verify64.log) covered all seven. Initial direct assignment to a read-only Python property failed before saving. The author uses set_editor_property. Legacy Runtime.BetrayingFloor stays in place. New I and II rolls can reserve a trial where no sealed elite competes. III is a finite ordinary encounter with the trap flag and three or four known Pursuers.

The [initial run](../../../GirlSavior/Saved/Floor64Tests/Tests.log) failed seven tests. A forced straight could lose its only fit to II and the ordinary combat spacing check excluded mixed III. [B](../../../GirlSavior/Saved/Floor64TestsB/Tests.log) admitted all five variants but exhausted Hunt seed 5 and missed one Musical Plates orientation. Two last guided attempts can use the existing combat reserve when no candidate fits. [C](../../../GirlSavior/Saved/Floor64TestsC/Tests.log) passed route generation except Musical Plates orientation coverage. [D](../../../GirlSavior/Saved/Floor64TestsD/index.json) passed all 313 entries, 24 with warnings. The fourth tier III rotation occurred at seed 145 in the expanded sample. The four-yaw requirement is unchanged. Earlier startup diagnostics include two generic Condition failed messages before tests begin.

## Rendered iterations

Run Tests/RunPassage61.ps1 -Floor64 -Case Gathering -FloorLevel 5 -Seed 41 -Muted -PIE with a unique Label. The probe walks the real passage, stages the pawn at the start inside the admitted room and injects movement for the fall, ascent and finish. The normal interaction and checkpoint paths handle both actions. This is a scripted route, not a first-time player result.

- [C PIE](../../../GirlSavior/Saved/Step64Evidence/Floor64PIE1/Walk.log) and [C packaged from MainMenu](../../../GirlSavior/Saved/Step64Evidence/WinTrialC/Walk.log) passed the trial and claim. Base Torch washed out the [slab](../../../GirlSavior/Saved/Step64Evidence/Floor64PIE1/Captures/64Warning.png).
- [D same view](../../../GirlSavior/Saved/Step64Evidence/Floor64PIED/Captures/64Warning.png) improved paving contrast but the center remained too pale. [D straight](../../../GirlSavior/Saved/Step64Evidence/Floor64PIED/Walk.log) and [D turn](../../../GirlSavior/Saved/Step64Evidence/Floor64PIED2/Walk.log) both reached a verified claim. Vault level 4 uses seed 9 for Search. A [mismatched run](../../../GirlSavior/Saved/Step64Evidence/WinTurnC/Walk.log) used replay seed 49 in Search and had no floor.
- [III initial PIE](../../../GirlSavior/Saved/Step64Evidence/Floor64PIE3/Walk.log) spawned four Pursuers at t=28.600. All retired at t=29.602 while the warning excluded the target polygon. The original hero-only assertion passed despite lost pursuit. Require a live group both during warning and after ascent.

## Reproduction

From the repository root in PowerShell, use fresh output directories and labels for each new run.

```powershell
$project = (Resolve-Path GirlSavior/GirlSavior.uproject).Path
$engine = 'C:/Program Files/Epic Games/UE_5.9/Engine'
& "$engine/Build/BatchFiles/Build.bat" GirlSaviorEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE
& "$engine/Binaries/Win64/UnrealEditor-Cmd.exe" $project -unattended -NullRHI "-ExecCmds=Automation RunTests GirlSavior." "-TestExit=Automation Test Queue Empty" "-ReportExportPath=$pwd/GirlSavior/Saved/Floor64TestsE" "-abslog=$pwd/GirlSavior/Saved/Floor64TestsE/Tests.log"
& ./GirlSavior/Build/PackageGirlSaviorWin64.ps1 -Configuration Development -Phase Full -OutputRoot "$pwd/GirlSavior/Saved/Floor64/PackageE"
$exe = "$pwd/GirlSavior/Saved/Floor64/PackageE/Win64Development/Archive/GirlSavior/Binaries/Win64/GirlSavior.exe"
& ./GirlSavior/Tests/RunPassage61.ps1 -Floor64 -Case Gathering -FloorLevel 5 -Seed 41 -Label WinTrialE -Step62 -FromMenu -PackagedExe $exe
```

[Editor build](../../../GirlSavior/Saved/Build64E.log) · [Material authoring](../../../GirlSavior/Saved/Material64E2.log) · [Package](../../../GirlSavior/Saved/Package64E.log). The first material author command used NullRHI, which cannot compile a material. Use -run=pythonscript -script=<absolute path to Tests/AuthorFloor64Material.py> -WriteFloor64Material -AllowCommandletRendering -RenderOffscreen -d3d11. Omit the write switch for readback.

Actor-owned proxies and procedural components use reflected references. Visual updates stop after motion. The trial start volume wakes proximity checks on overlap, with weak hero references. The route removes its completion callback at teardown. The layout owner releases the floor, interaction and cache alongside other spawned actors. The restore test checks a stable component count. No separate heap or GPU profile was run.

## Candidate E

The actor now uses M_BetrayingFloor and MI_BetrayingFloor under /Game/Art/Materials/Expeditions/Puzzles. Geometry supplies local centimetre UV0, palette RGB and alpha for paving, slab, recess, leather, metal and signal. Primitive data 0 carries the seed. The dedicated graph varies wear independently of the route, separates stone response from the inlay and suppresses direct specular glare. The cook manifest includes both packages. The nearby start seal rises when the player can interact. No text prompt is added to the trial or its chest.

[Automation](../../../GirlSavior/Saved/Floor64TestsE/index.json) completed with exit 0. All 313 entries succeeded, including 24 with warnings. No failures or unfinished tests. The two generic startup diagnostics also appear in the earlier [step 62 PIE log](../../../GirlSavior/Saved/Step62Evidence/QA62EdgeHunt/Walk.log). Four procedural samples recorded 15–18 sections and 12,428–15,142 triangles including room paving. These are geometry counts, not frame timings.

[Gathering PIE](../../../GirlSavior/Saved/Step64Evidence/Floor64PIEE/Walk.log) and [Win64 from MainMenu](../../../GirlSavior/Saved/Step64Evidence/WinTrialE/Walk.log) passed with seed 41, level 5, yaw 90°. The muted PIE run and the 120 FPS packaged run show the [intact plate](../../../GirlSavior/Saved/Step64Evidence/WinTrialE/Captures/64Intact.png), [growing edge](../../../GirlSavior/Saved/Step64Evidence/WinTrialE/Captures/64Warning.png), [pit](../../../GirlSavior/Saved/Step64Evidence/WinTrialE/Captures/64Pit.png) and [claim](../../../GirlSavior/Saved/Step64Evidence/WinTrialE/Captures/64Claim.png). The specialist reviewed the two Torch positions against the art. Bright surrounding masonry and chest glare remain. The hero is a proxy cylinder.

[Mixed PIE](../../../GirlSavior/Saved/Step64Evidence/Floor64PIEE3/Walk.log) used Liora after teaching, level 8, seed 9, yaw 0°. Four Pursuers spawned. Three members of that same group entered view across landing and ascent. The total live count of six includes other enemies. No group retirement during traversal. A path check targeting a deliberately excluded polygon caused the previous retirement. Defer that check only for connected nearby rooms while the target is over the warning, pit or ramp. Check individual arrival logs as well as total population.

## Continue and acceptance

[First Continue](../../../GirlSavior/Saved/Step64Evidence/WinColdE/Walk.log) rebuilt the same run and paused as designed. The probe waited for active play without acknowledging that pause. The follow-up changes the isolated probe to call ContinueCheckpointPause. The F editor build succeeded. The F cook and test run were interrupted before a complete report.

The pre-acceptance policy was to keep all step builds under GirlSavior/Saved/Floor64 and isolated profiles under GirlSavior/Saved/Seamless64 until player acceptance. Preserve Step64Evidence separately. The later player verdict is recorded below. Open checks include uncoached traversal from the door, group descent and repathing, dash boundary cases under pressure, timed late enemy activation, cold restoration before claim, failed write retry, listening and GPU cost. [GS-041](../../OpenItems/GS-041-ExpeditionTrapsPlaytest.md)

[Final editor](../../../GirlSavior/Saved/Build64F.log) and [Win64 G](../../../GirlSavior/Saved/Package64G.log) used the corrected probe. [Final automation](../../../GirlSavior/Saved/Floor64TestsG/index.json) exited 0 with 313 successes, 24 with warnings and none unfinished. The [fresh process](../../../GirlSavior/Saved/Step64Evidence/WinColdG/Walk.log) used -SourceLabel WinTrialE on an isolated copy. It restored the original route through MainMenu and released the checkpoint pause. The [open chest](../../../GirlSavior/Saved/Step64Evidence/WinColdG/Captures/64Restored.png), exact live loot comparison and duplicate claim rejection passed.

The G package also passed [Vault II](../../../GirlSavior/Saved/Step64Evidence/WinTurnG/Walk.log) and [Liora III](../../../GirlSavior/Saved/Step64Evidence/WinMixedG/Walk.log) from MainMenu at 120 FPS. Use PackageG in the command above with -Case Vault -FloorLevel 4 -Seed 9 or -Case Liora -Taught -FloorLevel 8 -Seed 9. Both follow the physical Camp passage before staging in the selected room. For the cold check use PackageG with -SourceLabel WinTrialE and a fresh label. The source bank belongs to the E package. No production save was used.

## Manual preview

Before acceptance, three .cmd files were available in GirlSavior/Saved/Floor64/Preview. Each uses a fresh isolated copy of the pre-claim admission bank from WinTrialE, WinTurnG or WinMixedG. The [launcher preparation script](../../../GirlSavior/Tests/PrepareFloor64Preview.ps1) expects these original profiles while rebuilding. The prepared launchers only need their local Templates and HiddenPit1/Win64Development/Archive directories.

An admission checkpoint can restore the hero inside the entry room while combat is still waiting for departure from the protected pocket. Walk forward along the passage until combat is active before placing a manual test pawn. Checking room membership alone left two earlier attempts waiting. [Straight](../../../GirlSavior/Saved/Floor64/Preview/Smoke1/Preview.log), [corner](../../../GirlSavior/Saved/Floor64/Preview/Smoke2/Preview.log) and [pursuit](../../../GirlSavior/Saved/Floor64/Preview/Smoke3/Preview.log) verified grounded starts with gameplay input available and the intended intact plate. Retain the launcher templates and captures before cleanup.

### Manual menu timing fix

Both player launches of I and the launch of III loaded MainMenu and began restoring the correct run before the probe sent its own Enter. The probe then exited with “bypassed MainMenu”. II happened to wait for the injected key. The isolated preview now accepts observed menu entry followed by an early transition, keeping the strict scripted check for other runs. Verify both orders whenever an interactive launcher shares an automated menu driver. Use -Floor64EarlyContinue -Floor64Smoke for the early transition and -Floor64Smoke alone for the automatic path. Check for the appropriate menu event and grounded, input-ready placement, not just a successful map load. [Rebuild](../../../GirlSavior/Saved/Preview64Fixed.log) · [I early](../../../GirlSavior/Saved/Step64Evidence/Closeout/Floor64/Preview/Checks/Check1-1-9250-25418-3157/Saved/Logs/GirlSavior.log) · [III early](../../../GirlSavior/Saved/Step64Evidence/Closeout/Floor64/Preview/Checks/Check2-3-9283-1830-17959/Saved/Logs/GirlSavior.log)

## Concealed floor revision · 17 December

The player requested ordinary expedition masonry in every room unless the design explicitly requires a different finish. [Archived finish](../../../GirlSavior/Tests/ProceduralObjects/Results/BetrayingFloor/ExposedStone/README.md) contains the original C++ recipe, shader, authoring defaults, material packages, hashes and seven WinTrialE screenshots. The archive is local and Git-ignored.

The trigger is 400 × 320 cm. The 90 cm pit and ascent have an additional flush cover. Bind the actual room floor material and primitive data after configuration, including on rotated turns. Unindexed cover vertices keep the material’s object centre aligned with the whole room. Omit the numbered interaction points, footprints and arrow tablet. A nearby boot is the remaining prop. The two boots use rounded sections, cuffs and buckles at 120% scale. Crossing or climbing now unlocks the existing manual chest without a button.

[First PIE](../../../GirlSavior/Saved/Step64Evidence/HiddenPIEA/Walk.log) and [Win64 turn](../../../GirlSavior/Saved/Step64Evidence/HiddenTurnA/Walk.log) exposed a missing ascent credit despite 313 successful automation tests. The original fixture jumped from mid-slope to the landing. A capsule can switch bases while its centre is still inside the incline. Preserve progress across that seam, check the centre on the solid landing and exercise the intermediate pose in the native test.

[Editor B](../../../GirlSavior/Saved/HiddenBuildB.log), [automation B](../../../GirlSavior/Saved/HiddenTestsB/index.json) and [Win64 B](../../../GirlSavior/Saved/HiddenPackageB.log) completed successfully. 313 tests passed, including 24 with warnings. Four visual fixtures each measured 6,806 triangles across 15 sections. [Matched PIE B](../../../GirlSavior/Saved/Step64Evidence/HiddenPIEB/Walk.log) and [turn B](../../../GirlSavior/Saved/Step64Evidence/HiddenTurnB/Walk.log) reached the automatic unlock and manual claim after climbing out. All three prepared launchers used HiddenB. Offscreen checks confirmed the correct ready floor, input and standing position at 120 FPS, including early Continue for I and III.

Use the commands above with -OutputRoot GirlSavior/Saved/Floor64/Preview/HiddenB. [Screenshots](../../../GirlSavior/Saved/Step64Evidence/HiddenPIEB/Captures/64Intact.png) show uninterrupted stone. [After the drop](../../../GirlSavior/Saved/Step64Evidence/HiddenPIEB/Captures/64Pit.png) both boots and the ramp appear. Hero occlusion can hide part of the upper boot. The actual fraction of unsuspecting players caught remains a playtest question.

[Win64 straight](../../../GirlSavior/Saved/Step64Evidence/HiddenStraightB/Walk.log) and [mixed pursuit](../../../GirlSavior/Saved/Step64Evidence/HiddenMixedB/Walk.log) also passed. All three builds of the scenario used a 120 FPS cap. The probe stages the hero at the room after physical admission. The scripts do not measure surprise probability or prove that every enemy can climb out together.


## Pit chest and opening contour

The later 17 December revision supersedes traversal credit. The shared cache is spawned at the final pit transform on reward variants, with no visibility delegate or separate trial trigger. The intact deck occludes the closed case. Manual interaction unlocks after support removal and a 0.30 s descent. The save path still stages the chest, bag and floor together. Older collapsed rows allow a claim without replaying the old task.

Previously the warning used a hand-drawn 390 × 310 cm rectangle while the two removed supports together covered 400 × 630 cm. The new local geometry supplies the complete cover, trigger, exclusion, effect contour and cache offset. A step over the concealed ascent now starts the same countdown. The effect walks the ordered edges and uses their lengths and normals. New shapes still need matching physical support and pit construction. The perimeter test includes a shifted pentagon, while production collision remains rectangular.

The former 71 cm blocks repeated at a 70 cm pitch and the cap faces met the surrounding deck at Z=0. The inset trim now ends below the floor, blocks have mortar gaps and the ramp terminates on a shared edge. The test checks for exposed horizontal overlaps, shared corners, changing dimensions, a rotated room offset, impact eligibility and legacy rows.

The [Editor](../../../GirlSavior/Saved/HiddenBuildPit1.log), [Win64 package](../../../GirlSavior/Saved/HiddenPackagePit1.log) and [313 tests](../../../GirlSavior/Saved/HiddenTestsPit1/index.json) passed, 24 with warnings. Default geometry recorded 6,114 triangles across 15 sections, the resized sample 6,226. The test validates support at the newly covered incline, the contour at a rotated offset and no claim during descent.

[PIE](../../../GirlSavior/Saved/Step64Evidence/HiddenPitPIE1/Walk.log) verified the fixed chest, [claim on the pit bottom](../../../GirlSavior/Saved/Step64Evidence/HiddenPitPIE1/Captures/64Claim.png) and ascent. [Vault II](../../../GirlSavior/Saved/Step64Evidence/PitTurn1/Walk.log) obtained the reward before leaving the pit. [Cold Continue](../../../GirlSavior/Saved/Step64Evidence/PitRestore1/Walk.log) restored the exact bag and open chest and rejected a second claim. The three manual launchers used HiddenPit1. Their isolated startup checks passed at 120 FPS, including early confirmation on I and III.

Use the earlier packaging command with -OutputRoot GirlSavior/Saved/Floor64/Preview/HiddenPit1. The updated RunPassage61.ps1 -Floor64 fixture captures five moving views along the ramp in packaged runs. Use -SourceLabel PitTurn1 with the same Vault arguments for the restored case. Replaced the previous trial overlap and route delegate with the floor phase and impact check. The cache remains owned by the route and uses the existing weak reference and verified claim path.

[Gathering I](../../../GirlSavior/Saved/Step64Evidence/PitStraight1/Walk.log) and [Liora III](../../../GirlSavior/Saved/Step64Evidence/PitMixed1/Walk.log) passed. The three five-frame sequences during ascent show stable exposed edges on the [straight](../../../GirlSavior/Saved/Step64Evidence/PitStraight1/Captures/RimReview.jpg), [turn](../../../GirlSavior/Saved/Step64Evidence/PitTurn1/Captures/RimReview.jpg) and [mixed route](../../../GirlSavior/Saved/Step64Evidence/PitMixed1/Captures/RimReview.jpg). This sampled check does not exclude transient flicker between frames. The foreground wall partially occludes the near edge in the last two turn frames. The hero proxy and high Torch exposure remain.

## Player acceptance and cleanup

On 17 December 2026 the player accepted step 64, including the final pit chest and opening revision. [Accepted scope](../Roadmap/PlayableBaseline.md#step-64). [Sticky Slime](../Roadmap/PlayableBaseline.md#step-65) follows.

Removed and verified the absence of GirlSavior/Saved/Floor64 and GirlSavior/Saved/Seamless64, including superseded and final packages, cooked and staged copies, isolated Intermediate folders, launchers, preview templates and 98 isolated test saves. Removed the inspection script and temporary thumbnails. The commands above describe past runs. Fresh admission banks must be generated before preparing new launchers. Player campaign storage was outside the cleanup roots. Retained [build hashes](../../../GirlSavior/Saved/Step64Evidence/Closeout/Builds.csv), [counts](../../../GirlSavior/Saved/Step64Evidence/Closeout/Counts.txt), logs, captures, automation reports and the archived exposed stone recipe.
