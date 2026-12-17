# Step 65 execution · 17 December 2026

[Plan](ImplementationPlan.md) · [Checks](Verification.md). Baseline f1b5d922 with uncommitted step 64, roadmap, design and unrelated Blender and archive work. No running Editor observed. The user authorized planning then implementation, including delegated procedural art. Protect campaign saves and unrelated work. No publication or player acceptance implied.

Primary owns integration, builds and evidence. The procedural specialist owns mesh, authored material and response animation. Two bounded workers implemented route selection and the transaction path. Independent review covered movement, assembly and persistence. QA owns the isolated rendered PIE runs. Usage and combined cost unknown.

## Authoring and native checks

The [catalog script](../../../GirlSavior/Tests/AuthorStickySlime.py) added five rows per embedded catalog. Set GS_RETURN_MODE to Save and then Verify. [Write](../../../GirlSavior/Saved/Slime65Save.log) and [fresh readback](../../../GirlSavior/Saved/Slime65Verify.log) found seven missions each and zero further edits on verification. Use UnrealEditor-Cmd.exe with the absolute uproject and script paths, -run=pythonscript -script=<path> -unattended -nop4 -nosplash. The first material attempt used NullRHI, which cannot compile a new graph. Use -AllowCommandletRendering -RenderOffscreen and -WriteSlimeMaterial for [authoring](../../../GirlSavior/Saved/SlimeMatBWrite.log), then omit the write flag for [verification](../../../GirlSavior/Saved/SlimeMatBRead.log).

The first Editor build flagged include order in four route files. Corrected the matching headers. [B](../../../GirlSavior/Saved/SlimeBuildB.log) and [automation B](../../../GirlSavior/Saved/SlimeTestsB/index.json) passed 316 tests, 24 with warnings. Two Condition failed startup messages preceded test execution, also observed in step 64. Contact, route frame and visual tests had zero warnings. Across two seeds and three tiers, the visual test counted 15,265–17,619 triangles and 14 or 19 sections, including pooled contact effects.

Review found a dash could cross the finish and the outer cancellation threshold in one update. The trial now checks the swept finish first. The regression test crosses from 260 to 335 cm. [C](../../../GirlSavior/Saved/SlimeBuildC.log) adds explicit teleport tracking, a 0.28 s chest reveal after the sign starts filling, and the [rendered scenario](../../../GirlSavior/Source/GirlSavior/Expeditions/Passages/Slime65Witness.inl). Finishing requests the existing side challenge checkpoint at a dry seam. The separate interaction stages the claim. The world subsystem holds weak patch references. EndPlay removes membership and transform notifications, stops live cues and releases generated sections. The contact pool has five slots and audio has four voices.

## Integrated runs

The first sandboxed Editor launch stalled in module startup. The [first rendered attempt](../../../GirlSavior/Saved/Step65Evidence/SlimeC1r/Walk.log) generated the wet patch but rejected the entire scene. Disabling the hidden cache actor also disabled its query-only interaction volume. Kept the query active and preserved route eligibility, visibility and commit checks. [Focused D](../../../GirlSavior/Saved/SlimeTestsD/index.json) adds an assertion for the concealed anchor. [Gathering D](../../../GirlSavior/Saved/Step65Evidence/D1/Walk.log) completed the crossing and claim in PIE. Vault seed 49 belongs to Replay. The same seed in Search produced [no slime](../../../GirlSavior/Saved/Step65Evidence/D2/Walk.log). Seed witnesses now include the mission mode.

[PIE C pursuit](../../../GirlSavior/Saved/Step65Evidence/SlimeC3/Walk.log) recorded 247/380 cm/s and the hero's dry return. [Win64 C unmarked Hunt](../../../GirlSavior/Saved/Step65Evidence/WetC/Walk.log) passed the bypass but also showed entry carry-over at 500 cm/s on the first wet sample and zero fire deadlines. [Contact before revision](../../../GirlSavior/Saved/Step65Evidence/WetC/Captures/65Contact.png) showed severe washout and an unreadable foot sign. E clamps the final velocity of the substep entering slime, includes the hero directly in nearby contacts, projects a valid cursor for held fire in offscreen play, darkens the shader and enlarges the contact sign. [Written graph](../../../GirlSavior/Saved/SlimeMatEWrite.log) · [Reload](../../../GirlSavior/Saved/SlimeMatERead.log)

The [E Editor](../../../GirlSavior/Saved/SlimeBuildE.log) and [Win64 package](../../../GirlSavior/Saved/SlimePackageE.log) completed. The rendered PIE runs use muted sound at 60 FPS. Win64 starts at MainMenu and confirms 120 FPS in the room. Scripts traverse the physical door and galleries, then stage the hero at the admitted trap. Movement uses IA_Move, firing uses the fire component with projected aim and the chest uses TryInteract in reach. This verifies gameplay behavior separately from keyboard bindings or uncoached discovery.

| Case and seed | Observations |
| --- | --- |
| [Gathering I trial](../../../GirlSavior/Saved/Step65Evidence/E1/Walk.log), level 6, seed 1, −90° | PIE 1.841 s across vs 2.617 s around. [Win64](../../../GirlSavior/Saved/Step65Evidence/TrialE/Walk.log) 1.822 vs 2.689 s. Shared endpoints near ±365 cm, including dry approaches, acceleration and turns. Stopped, retreated, walked both ways dry, then [fired across](../../../GirlSavior/Saved/Step65Evidence/TrialE/Captures/65Middle.png) and [claimed](../../../GirlSavior/Saved/Step65Evidence/TrialE/Captures/65Claim.png). |
| [Vault Search II trial](../../../GirlSavior/Saved/Step65Evidence/E2/Walk.log), level 4, seed 19, −135° | PIE 1.838 vs 2.634 s. [Win64](../../../GirlSavior/Saved/Step65Evidence/ClosedE/Walk.log) 1.827 vs 2.677 s. Both I and II measured peaks of 325 and 500 cm/s. The E counter included the last dry deadline. The actual TrialE fire log shows eight shots at 4 Hz, four on the patch. F tracks the previous deadline on every crossing frame. |
| [Rescue III](../../../GirlSavior/Saved/Step65Evidence/E3/Walk.log), taught, level 8, seed 1, 0° | [Win64](../../../GirlSavior/Saved/Step65Evidence/MixedE/Walk.log) and PIE observed Pursuer cap 247 from 380 cm/s and hero recovery. [Wet sole](../../../GirlSavior/Saved/Step65Evidence/E3/Captures/65MixedExit.png) shows short strands. The test character is still a capsule. |
| [Dash II](../../../GirlSavior/Saved/Step65Evidence/DashE/Walk.log) | Full dash ended inside at local X=5 with cap 325. Crossed the narrow end at Y=−270 and landed dry with cap 500. A blocked dash at Y=190 stopped at X=64.99 with cap 325. The [last frame](../../../GirlSavior/Saved/Step65Evidence/DashE/Captures/65Dash48.png) exposed a hidden hero behind the column. |

[Unfinished source](../../../GirlSavior/Saved/Step65Evidence/ReadyE/Walk.log) and the two Win64 trial sources above each supplied a fresh process with a private copy of that save. Continue confirmed [ready again](../../../GirlSavior/Saved/Step65Evidence/ReadyColdE/Walk.log), [finished and closed](../../../GirlSavior/Saved/Step65Evidence/ClosedColdE/Walk.log) and [claimed](../../../GirlSavior/Saved/Step65Evidence/OpenedColdE/Walk.log). Each matched the exact loot snapshot and expected eligibility, including refusal of another claim.

## Column visibility

In the original recipe all masonry shared one mesh with the trail. The wall fade also needs primitive data slot 0, already used for the cosmetic seed here. F splits the 42 cm base and the upper stone. Test the line from camera to torso and feet against the full-height local box. Lower only the upper mesh when blocked. Keep its original bounds for subsequent checks and use separate release clearance to avoid flicker. The physical blocker remains unchanged.

[Editor F](../../../GirlSavior/Saved/SlimeBuildF.log) and [full automation F](../../../GirlSavior/Saved/SlimeTestsF/index.json) passed. 292 successes and 24 successes with warnings, zero failed, incomplete or skipped. The three dedicated tests had no warnings. Coverage includes the exact-start reversal, a 25 cm teleport across the finish, teardown, repeated appearance seeds and column retraction from a blocked line of sight. All nine departure modes drew slime in the Table sweep. At most 18,147 triangles and 21 sections in these automated fixtures. No GPU timing claim.

The matched [PIE](../../../GirlSavior/Saved/Step65Evidence/FDashPIE/Captures/65Dash48.png) and [Win64](../../../GirlSavior/Saved/Step65Evidence/DashF/Captures/65Dash48.png) frames show the hero again at the same local stop, X=64.99 and Y=190. The base covers the centre of the foot sign, with the arcs visible on both sides. [Dash log](../../../GirlSavior/Saved/Step65Evidence/DashF/Walk.log). The change kept 17,955 triangles in this room and increased the section count from 19 to 21.

## Reproduction

From the project repository in PowerShell, use fresh labels and output roots. E and F denote successive local builds. E2, E1, E3 and the F PIE checks use -PIE -Muted instead of -FromMenu -PackagedExe. For Hunt use level 1 seed 9 for an [unmarked shortcut](../../../GirlSavior/Saved/Step65Evidence/PlainE/Walk.log). For the three Continue checks use the same case and level, add -SourceLabel with the first run's label and match -SlimeState Ready, Closed or Opened. Labels and launched module hashes are stored under GirlSavior/Saved/Step65Evidence. Separate profiles live under GirlSavior/Saved/Seamless65.

```powershell
$project = (Resolve-Path GirlSavior/GirlSavior.uproject).Path
$engine = 'C:/Program Files/Epic Games/UE_5.9/Engine'
$saved = "$pwd/GirlSavior/Saved"
& "$engine/Build/BatchFiles/Build.bat" GirlSaviorEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE
& "$engine/Binaries/Win64/UnrealEditor-Cmd.exe" $project -unattended -nullrhi "-ExecCmds=Automation RunTests GirlSavior." "-TestExit=Automation Test Queue Empty" "-ReportExportPath=$saved/SlimeTestsF" "-abslog=$saved/SlimeTestsF/Tests.log"
& ./GirlSavior/Build/PackageGirlSaviorWin64.ps1 -Configuration Development -Phase Full -OutputRoot "$saved/Slime65/PackageF"
$exe = "$saved/Slime65/PackageF/Win64Development/Archive/GirlSavior/Binaries/Win64/GirlSavior.exe"
$params = @{Slime65=$true; Step62=$true; FromMenu=$true; PackagedExe=$exe}
& ./GirlSavior/Tests/RunPassage61.ps1 @params -Case Gathering -FloorLevel 6 -Seed 1 -Label StraightCheck
& ./GirlSavior/Tests/RunPassage61.ps1 @params -Case Vault -FloorLevel 4 -Seed 19 -SlimeState Dash -Label DashCheck
& ./GirlSavior/Tests/RunPassage61.ps1 @params -Case Liora -FloorLevel 8 -Seed 1 -Taught -Label PursuitCheck
```

## First review package

[Win64 Development F](../../../GirlSavior/Saved/SlimePackageF.log) has executable SHA-256 `444218A904F848B96BE386DD9032C4E5CF057309B2707D87097AF5C8075C371A`. The [pursuit check](../../../GirlSavior/Saved/Step65Evidence/MixedF/Walk.log) stops closer to the edge to show [Pursuers still slowed](../../../GirlSavior/Saved/Step65Evidence/MixedF/Captures/65MixedPursuit.png) with the hero already dry. The [PIE view](../../../GirlSavior/Saved/Step65Evidence/FMixedPIE/Captures/65MixedPursuit.png) shows the same state at a smaller viewport. Adjacent enemies can overlap the individual signs.

The [preview script](../../../GirlSavior/Tests/PrepareSlime65Preview.ps1) used ReadyE, DashE and MixedE to prepare isolated launchers. Rebuilding them after cleanup requires a fresh package and regenerated source banks.

All seven final Win64 runs passed at 120 FPS. In addition to DashF and MixedF above, [TrialF](../../../GirlSavior/Saved/Step65Evidence/TrialF/Walk.log) measured 1.822 s vs 2.671 s, 325 vs 500 cm/s and four wet shot deadlines in Vault Search. [ClaimedF](../../../GirlSavior/Saved/Step65Evidence/ClaimedF/Walk.log) restored its open chest and exact bag. The [first packaged approach](../../../GirlSavior/Saved/Step65Evidence/TrialF/Captures/65Approach.png) displays the correct dark rim. One earlier PIE approach in E2 appeared nearly white. The same view after retreat and the packaged run were clear. The cause of that isolated frame was not established.

Automatic preview checks verified dry starts with input ready on [I](../../../GirlSavior/Saved/Step65Evidence/PreviewStraightF/Walk.log), [II](../../../GirlSavior/Saved/Step65Evidence/PreviewCornerF/Walk.log) and [III](../../../GirlSavior/Saved/Step65Evidence/PreviewMixedF/Walk.log). They used the same saved banks and engine entry point as the launchers. The interactive desktop sessions were left for the player.

## Player acceptance and cleanup

On 17 December 2026 the player accepted [step 65](../Roadmap/PlayableBaseline.md#step-65), including the liquid revision below. Removed and verified the absence of GirlSavior/Saved/Slime65 and GirlSavior/Saved/Seamless65, including five packages, cook and staging copies, intermediate files, launchers, 43 profiles and 101 test saves. Removed 46 temporary console outputs. Preserved [build hashes](../../../GirlSavior/Saved/Step65Evidence/Step65Builds.csv), [counts](../../../GirlSavior/Saved/Step65Evidence/Step65Cleanup.txt), logs, tests, captures and video. Player campaign storage was untouched. [Slippery Floor](../Roadmap/FurtherMechanics.md#step-66) follows.

## Liquid revision

On 17 December the player reported a flat, easy-to-skip spill. The former 2.7 cm body, 5.1 cm lip and static bubbles provided little depth. The revised [contact contour](Contact.md) doubles X and Y in all three layouts, including the tongue. The room remains 24 m square. Insets on turns preserve both approaches, the dry bypass and checkpoint clearance. Held fire and the walking coefficient are unchanged. Trial and reward identities remain compatible with the earlier preview banks.

The G build used a nonexistent validity member on FBox2D. Switched to an empty-loop guard and the installed IsInsideOrOn query. [Automation H](../../../GirlSavior/Saved/SlimeTestsH/index.json) and [Win64 H](../../../GirlSavior/Saved/SlimePackageH.log) passed. [Turn PIE](../../../GirlSavior/Saved/Step65Evidence/TurnPIEH/Walk.log) measured 3.194 s wet vs 4.567 s dry between X=±620 cm. [Straight Win64](../../../GirlSavior/Saved/Step65Evidence/StraightH/Walk.log) measured 3.165 vs 4.599 s. [Dash H](../../../GirlSavior/Saved/Step65Evidence/DashH/Walk.log) verified a full 300 cm dash now lands inside on the main line, clears the thin end and stops at X=219.99 against the column. [Restored claim](../../../GirlSavior/Saved/Step65Evidence/RestoreH/Walk.log).

The [first motion sample](../../../GirlSavior/Saved/Step65Evidence/MotionH/Captures/Fluid0044.png) showed a dark edge and weak crests in the Torch hotspot. The last requested frame was missing on shutdown. Build I adds a pressure channel and a broader rolled lip. The capture scenario now waits for the pending screenshot before exiting. [Graph readback](../../../GirlSavior/Saved/SlimeMatIRead.log) · [Editor I](../../../GirlSavior/Saved/SlimeBuildI.log) · [Automation I](../../../GirlSavior/Saved/SlimeTestsI/index.json) · [Win64 I](../../../GirlSavior/Saved/SlimePackageI.log). Both suites returned 316 successes including 24 with warnings. The three dedicated tests were warning-free. The largest tested recipe had 22,209 triangles and 22 sections including all five foot effects.

[Six-second capture](../../../GirlSavior/Saved/Step65Evidence/MotionI/StickySlime.mp4) from [MotionI](../../../GirlSavior/Saved/Step65Evidence/MotionI/Walk.log) contains 180 native 1280 × 720 game frames at 30 Hz without audio. Use PackageI and the Gathering arguments above with -SlimeState Motion -SourceLabel ReadyE. The isolated test advances by 1/30 s per capture after staging and retains the 120 FPS cap. This capture does not measure frame cost. Compare [contact](../../../GirlSavior/Saved/Step65Evidence/MotionI/Captures/Fluid0029.png), [bubble](../../../GirlSavior/Saved/Step65Evidence/MotionI/Captures/Fluid0044.png), [burst](../../../GirlSavior/Saved/Step65Evidence/MotionI/Captures/Fluid0047.png) and [trailing wake](../../../GirlSavior/Saved/Step65Evidence/MotionI/Captures/Fluid0109.png).

Both [PIE](../../../GirlSavior/Saved/Step65Evidence/CrowdPIEI/Walk.log) and [packaged pursuit](../../../GirlSavior/Saved/Step65Evidence/MixedI/Walk.log) verified active pressure for the hero and a live Pursuer at 247/380 cm/s. [After exit](../../../GirlSavior/Saved/Step65Evidence/MixedI/Captures/65MixedPursuit.png), the hero is dry and the group continues to disturb the liquid. Nearby crests can merge in a crowd. Some highlights blend into the bright centre of the Torch.

All seven Win64 I runs passed. [Vault](../../../GirlSavior/Saved/Step65Evidence/VaultI/Walk.log) measured 3.168 s across vs 4.589 s dry, seven wet shot intervals and one verified claim. [Continue](../../../GirlSavior/Saved/Step65Evidence/RestoreI/Walk.log) matched the bag and refused a repeat. Rebuilt the manual launchers for PackageI. [Straight](../../../GirlSavior/Saved/Step65Evidence/PreviewStraightI/Walk.log), [corner](../../../GirlSavior/Saved/Step65Evidence/PreviewCornerI/Walk.log) and [pursuit](../../../GirlSavior/Saved/Step65Evidence/PreviewMixedI/Walk.log) restored the earlier profiles to dry, input-ready starts. The clip is silent. Subjective listening and GPU timing remain separate checks.

## Required skills

Use `stage-orchestrator` for checkpoints and `ue-run-tests` for results.
