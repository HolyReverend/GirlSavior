# Magic Mirrors · 15 December 2026

[Plan](ImplementationPlan.md) · [Checks](Verification.md)

Baseline main 010d1f9, two local commits ahead. The working tree includes step 52 code, catalogs, documentation, unrelated camera and interior work, Blender drafts, archives and Python cache. No active Editor at inspection. User authorized the plan, implementation and testing. Preserve player data and prior edits. No commit or publication.

Plan written before implementation. Primary owns integration, build, evidence and reports. The procedural specialist owns the generated recipes. Planned checks remain open. No player verdict. Usage unavailable.

## Required skills

`stage-orchestrator` for checkpoints and `ue-run-tests` for evidence review.

## Integration and first checks

The primary integrated game rules, materials and the board. The procedural objects specialist supplied MirrorArt and its tests. Two bounded workers extended the Table pools and the generated gameplay witness. The reviewer found a detent discrepancy, repeated reset bypassing dust throttling and the legacy side award issue. QA owns rendered play after handoff. Costs and actual model usage are unavailable.

[Catalog write](../../../GirlSavior/Saved/Mirrors53/Catalog1.log) added 28 rows across seven catalogs. NullRHI could not compile the finish graphs. [Rendered authoring](../../../GirlSavior/Saved/Mirrors53/Finishes2.log) succeeded with -AllowCommandletRendering. [Separate readback](../../../GirlSavior/Saved/Mirrors53/Readback1.log) verified prior rows, templates and revisions, the graphs and four instance parents with zero catalog writes. Both scripts under GirlSavior/Tests use -run=pythonscript -script=<absolute path> -WriteMirrors53. Omit the write flag for verification.

[Editor 2](../../../GirlSavior/Saved/Mirrors53/Editor2.log) and [four focused tests](../../../GirlSavior/Saved/Mirrors53/Focus1/index.json) passed after deriving normals from incident and outgoing legs. The original fixture found only III through a full departure. The I and II slot tests passed independently. The next pass uses longer missions for the rendered checks. Isolated user profiles and local evidence are under `GirlSavior/Saved/Mirrors53`. Earlier diagnostics include two startup Condition failed lines before automation discovery.

## Rendered iteration

[Editor 4](../../../GirlSavior/Saved/Mirrors53/Editor4.log) · [Test 4](../../../GirlSavior/Saved/Mirrors53/Test4/index.json) · [Launch seeds and fixture paths](../../../GirlSavior/Saved/Mirrors53/Test4.log)

An initial save export in Test3 added unrelated campaign unlocks and failed the codec round trip. Test4 uses only experience in fresh Camp banks. The actual generated choices include Gathering.Weapon level 10 seed 2 (I, transit, 33 rooms) and seed 3 (I, terminal), Rescue.Liora level 5 seed 3 (II, terminal, 23 rooms), level 10 seed 2 (III, terminal, 50 rooms) and seed 29 (III, transit). At 23 rooms II was verified in the transit candidate pool only.

[First PIE](../../../GirlSavior/Saved/Mirrors53/QA/PIE-FullIII/Verdict.json) passed the wrong pair, reset, single match, solved and claimed path. [Initial](../../../GirlSavior/Saved/Mirrors53/QA/PIE-FullIII/Captures/01-Approach.png) cropped the left lamp. [Wrong pair](../../../GirlSavior/Saved/Mirrors53/QA/PIE-FullIII/Captures/02-WrongPair.png) showed glare on reset, and the staged hero hid the active frame. [First Win64 I](../../../GirlSavior/Saved/Mirrors53/QA/Package1-FullI/Verdict.json) and [II](../../../GirlSavior/Saved/Mirrors53/QA/Package1-FullII/Verdict.json) passed. The second version puts dark enamel behind symbols, lights actual decoy hits, adds a sun ring at each latched foot, turns the reset mark about its centre and checks actions from beside the frame. The dedicated block response and the common combat reason leave the pose intact.

[Historical restore](../../../GirlSavior/Saved/Mirrors53/QA/Package1-RestoreLegacyI/Game.log) reached the saved map and entered recovery at source comparison despite process exit zero. The new reset added a third interaction to the old signed pair. During legacy binding, retain the two recorded sources. The new reset remains usable and owns no additional persistent state. Fresh routes record all actions. The original source equality check still runs. Independently, the reward test covers old musical payouts, rejection of an unrelated amount and recapture after a turn.

[Test 5](../../../GirlSavior/Saved/Mirrors53/Test5/index.json) completed 271 tests. Registering and initializing the transient world resolved the earlier teardown warnings. The final candidate requires the later binding fix and block cue.

## Final candidate

[Editor 6](../../../GirlSavior/Saved/Mirrors53/Editor6.log) SHA256 B5B13B472802DADEA855C83502472814D131AC1A69242C147EE3FAAA02008329. [Test 6](../../../GirlSavior/Saved/Mirrors53/Test6/index.json) has 271 successful entries, 20 with warnings, no failures or incomplete cases, exit 0. The four mirror tests have no warnings. [Log](../../../GirlSavior/Saved/Mirrors53/Test6.log) includes the usual UE startup diagnostics before test discovery. Build with UE 5.9 Build.bat GirlSaviorEditor Win64 Development -Project=<absolute uproject> -WaitMutex -NoHotReloadFromIDE. Use UnrealEditor-Cmd.exe with the uproject and `-unattended -NullRHI -NoSound -GirlSaviorStep39ReadLegacyBanks -ExecCmds="Automation RunTests GirlSavior." -TestExit="Automation Test Queue Empty"`, an isolated -UserDir and fresh -ReportExportPath and -abslog. To export new Camp pairs, add -GirlSaviorExportMirrors53 to the MirrorSelection test.

[Package 2](../../../GirlSavior/Saved/Mirrors53/Package2.log) SHA256 0529CEAF7E1532754139796ED3242AFAE3261F889BF0FE8040B22CD637A1688F for the inner game executable. Cook reported zero errors and warnings. From the repository root run `./GirlSavior/Build/PackageGirlSaviorWin64.ps1 -Configuration Development -OutputRoot GirlSavior/Saved/Mirrors53/Package2` with a fresh suffix on repeat. [QA runner](../../../GirlSavior/Saved/Mirrors53/QA/RunMagicMirrors.ps1) · [Win64 matrix](../../../GirlSavior/Saved/Mirrors53/QA/Package2-Matrix.json).

| Mode | Result and evidence |
| --- | --- |
| [PIE III](../../../GirlSavior/Saved/Mirrors53/QA/PIE6-FullIII/Verdict.json) | Eleven 1548 × 814 frames. [Approach](../../../GirlSavior/Saved/Mirrors53/QA/PIE6-FullIII/Captures/01-Approach.png) includes both lamps, both sockets and all frames. [Two mismatches](../../../GirlSavior/Saved/Mirrors53/QA/PIE6-FullIII/Captures/02-WrongPair.png) kept the chest hidden. Reset, A, C and [reward](../../../GirlSavior/Saved/Mirrors53/QA/PIE6-FullIII/Captures/06-RewardClosed.png) passed. The game rejected early claim on contact and at 0.356 seconds. |
| [Win64 I](../../../GirlSavior/Saved/Mirrors53/QA/Package2-FullI/Verdict.json) and [II](../../../GirlSavior/Saved/Mirrors53/QA/Package2-FullII/Verdict.json) | The transit puzzle reached the [vase](../../../GirlSavior/Saved/Mirrors53/QA/Package2-FullI/Captures/02-Vase.png) and solved on mask 3. II reached the [absorber](../../../GirlSavior/Saved/Mirrors53/QA/Package2-FullII/Captures/02-Absorber.png), linked B, wrapped to the dummy and solved on mask 6. Claims matched the frozen awards once. |
| Win64 III | [Partial](../../../GirlSavior/Saved/Mirrors53/QA/Package2-RestorePartialIII/Verdict.json), [closed](../../../GirlSavior/Saved/Mirrors53/QA/Package2-RestoreClosedIII/Verdict.json) and [claimed](../../../GirlSavior/Saved/Mirrors53/QA/Package2-RestoreClaimedIII/Verdict.json) passed fresh-process Table Continue with identical bank hashes, run, marker and generation. The [sound-enabled run](../../../GirlSavior/Saved/Mirrors53/QA/Package2-SaveClaimedIII/Game.log) loaded the output device. [Opened chest and material credit](../../../GirlSavior/Saved/Mirrors53/QA/Package2-SaveClaimedIII/Captures/07-RewardClaimed.png). |
| [Historical I](../../../GirlSavior/Saved/Mirrors53/QA/Package2-RestoreLegacyI/Verdict.json) | Same step 47 Gathering pair as the failed first candidate. Continued at generation 6 in Detour.2.End, both frames turned, solved and available to claim. Both banks remained byte-identical. |

The probe started in isolated Camp, used real Table dispatch, then moved the hero directly to inspection and interaction points and called Route.TryInteract. The 47 packaged frames cover new runs. Cold restores used state and bank assertions. Both solutions are covered by the circuit test. The rendered III solution used C, reset, A, C. The silver shows an analytic arch and changing highlight [from one side](../../../GirlSavior/Saved/Mirrors53/QA/PIE6-FullIII/Captures/06a-SolvedSilver.png) and [the other](../../../GirlSavior/Saved/Mirrors53/QA/PIE6-FullIII/Captures/06b-SolvedSilver.png). A nearby Torch can wash out the central glass. The hero can cover part of the ray. No change to global lighting or camera.

## Cost and remaining checks

The three-detent mirror measured 2,801 triangles in six sections including the independent pane, pointer and latch. The node meets the normal triangle target but exceeds the suggested section count. Keep the separately moving or independently lit sections under review. Win64 logs include 14,202 triangles / 39 sections for [I](../../../GirlSavior/Saved/Mirrors53/QA/Package2-FullI/Game.log), 15,146 / 42 for [II](../../../GirlSavior/Saved/Mirrors53/QA/Package2-FullII/Game.log) and 20,721 / 85 for [III](../../../GirlSavior/Saved/Mirrors53/QA/Package2-SaveClaimedIII/Game.log), counting inactive legs. Installation samples including loading were 10.64, 11.98 and 15.44 ms respectively. These samples do not measure frame cost. All geometry is registered on the owned actor and uses collision-free sections. Per-part handles are weak. Sections retain their materials. The board stops one-shots on silent application and EndPlay, reuses geometry and disables motion tick at rest.

No unbiased playtest, complete walk of every opening, live pursuit, listening verdict, dedicated GPU or memory profile. Keep [GS-037](../../OpenItems/GS-037-ExpeditionPuzzlesPlaytest.md) and [GS-043](../../OpenItems/GS-043-GraphicsPerformanceBudget.md) open.

## Manual entry

The temporary launcher used a new isolated profile on every start. The three PlayMirrors command files selected the fixture and seed. The first smoke harness read the game log before the process had opened it. After adding a process wait for -Smoke, all three returned 0 with matching board tiers and Manual puzzle ready. [I](../../../GirlSavior/Saved/Mirrors53/Manual/Tier1/bd17c2b48292492c93732a67eb46fb42/Manual.log) · [II](../../../GirlSavior/Saved/Mirrors53/Manual/Tier2/5d09248c713e4677bafc11b2579d3b30/Manual.log) · [III](../../../GirlSavior/Saved/Mirrors53/Manual/Tier3/5cf80d7ca4ee45ca906e1efc5f1338bd/Manual.log). The check used offscreen rendering.

## Player acceptance and cleanup

On 15 December 2026 the player accepted [step 53](../Roadmap/PlayableBaseline.md#step-53). [Magic Shooting Gallery](../Roadmap/PlayableBaseline.md#step-63) followed under the original numbering. Removed both packaged games, cook and staging copies, temporary launchers, preview files, caches and isolated Intermediate directories. Verified no game executable, pak, staging tree or Intermediate directory remains under GirlSavior/Saved/Mirrors53. Retained 50 campaign test saves, build fingerprints, logs, captures and test reports. The separate playtest and performance checks above remain open.
