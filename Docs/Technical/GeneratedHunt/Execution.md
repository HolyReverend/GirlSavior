# Step 31 · Execution and evidence

## 2026-12-11 baseline

Planning baseline `c668b15`. Existing local edits affect the project descriptor and untracked Blender and Archive materials. The task covers the live Stonebreaker Hunt card, its generated execution and verification.

| Pass | Status | Evidence |
| --- | --- | --- |
| Technical plan | Complete | [Implementation plan](ImplementationPlan.md) |
| Resolver and checkpoint | Implemented | [Automation](../../../GirlSavior/Saved/GeneratedHunt/31/AutomationFinal/index.json) |
| Rooms, waves and saved assets | Authored and activated | [Saved readback](../../../GirlSavior/Saved/GeneratedHunt/31/Author03/Result.json) |
| Rendered PIE and Win64 Development | Passed | [Rendered retreat](../../../GirlSavior/Saved/GeneratedHunt/31/QA/RenderedRetreat04/Result.json) · [Final Win64 matrix](../../../GirlSavior/Saved/GeneratedHunt/31/QA/Win64Matrix02/Summary.json) |
| Player acceptance | Accepted on 2026-12-11 | [Player verdict](#player-acceptance) |

## Editor and Automation

The installed UE 5.9 Release Editor target built successfully. The first full run caught the saved-catalog fixture still expecting Authored for the Hunt card. The final run passed all 252 cases, including 14 with warnings, with zero failed or unfinished tests. The four new cases check saved wiring, geometry and wave variation, trusted admission and rejection, and exact generated layout restoration. The final seed batch submitted 128 launches across starter and advanced progression and resolved both geometries and wave sequences at each length from 9 to 12. The existing authored route test now checks the bound Stonebreaker identity against a separate actor with the same role and target tag. The checkpoint combat reader rejects a live marked target in a completed Hunt.

The shell keeps the original ward's +X exit. An earlier authoring pass applied the weapon shell's rotation to the entire ward because the original Hunt's later rooms run along +Y. The authoring readback now compares each ward actor's transform against its original offset and rotation. The eight saved plans cover 9–12 rooms, with a different turn location and a different second wave profile on the alternate shape. This uses a protected entry, ordinary approach, refuge, varied middle, quiet approach, authored target payload and gated final room.

The commandlets reused an isolated `UserDir` and an installed engine pak plus local filesystem DDC. Using the default Zen cache with autolaunch disabled left no writable backend. The first runnable authoring pass reached the saved level, then failed on an editor-only property exposed through `get_editor_property`. The corrected run and a separate policy activation succeeded.

[Build log](../../../GirlSavior/Saved/GeneratedHunt/31/EditorBuild04/Build.log) · [Final full Automation](../../../GirlSavior/Saved/GeneratedHunt/31/AutomationFinal/index.json) · [Activation](../../../GirlSavior/Saved/GeneratedHunt/31/Activate/Result.json) · [Final asset readback](../../../GirlSavior/Saved/GeneratedHunt/31/Author03/Result.json)

## Rendered PIE

The fresh profile reached the real Table through movement and mapped interaction. The Hunt card showed the Liora prerequisite and disabled preparation. The rescued profile launched through the same Table, walked out of protection, triggered the first ordinary wave, and crossed the route to the marked arena. The forward gate stayed closed while the Stonebreaker lived. Captured a Stone Wave warning with the base Torch visible. The hero walked the return path to refuge, extracted and acknowledged the 0/1 Camp result.

The first Editor startup timed out while compiling shaders in an empty local cache. The successful rendered runs used the available engine cache with isolated saves. A Gathering-specific Camp probe returned unrelated assertions about its own preparation page, so the Hunt run kept its movement and interaction witness and made separate assertions on the Hunt card. The next run reached the arena before its diagnostics needed the opt-in Hunt fixture flag.

[Locked card](../../../GirlSavior/Saved/GeneratedHunt/31/QA/RenderedLock01/Result.json) · [9-room route and retreat](../../../GirlSavior/Saved/GeneratedHunt/31/QA/RenderedRetreat04/Result.json) · [10-room route and retreat](../../../GirlSavior/Saved/GeneratedHunt/31/QA/RenderedRetreat05/Result.json) · [Stone Wave frame](../../../GirlSavior/Saved/GeneratedHunt/31/QA/RenderedRetreat04/MarkedCue.png)

## Win64 Development

`GirlSavior/Build/PackageGirlSaviorWin64.ps1 -Configuration Development -Phase Full` wrote `GirlSavior/Saved/GeneratedHunt/31/Packages01` with `31/CookDDC` as the cook cache. The test matrix used independent copied campaign profiles. The package locked the card and refused direct launch in both the fresh campaign and the support-only override.

- In retreat the closed gate physically stopped the hero. Mapped movement returned from the arena to refuge with the target alive. The squad returned at 0/1 with the two supply shards and a repeat departure began a fresh run.
- A credited ordinary Pursuer left the objective and elite reward untouched. The marked kill by mapped pistol fire opened the gate. The final cache gave one firing pin across two interactions. The Camp result credited four cores and one firing pin with 1/1 completed. Departure after acknowledgment began a fresh Hunt. The witness used an injected initial damage amount to shorten the target fight.
- Defeat before and after the kill yielded distinct 0/1 and 1/1 Camp results, with the expected loot retention and loss. A copied pre-rollout save used the authored map on two Main Menu Continue attempts and preserved its bank bytes.
- The new native cold probe matched the saved shape, run, live target, gate and awards before and after the kill. It then tried to unpause before dynamic navigation committed the launch, so both results were failures at the release assertion. The probe now waits for an active session, then checks that game time advances and input is available. The runtime restore and save schema did not change between these builds.

[Matrix](../../../GirlSavior/Saved/GeneratedHunt/31/QA/Win64Matrix01/Summary.json) · [Package fingerprints](../../../GirlSavior/Saved/GeneratedHunt/31/QA/Inventory01/Fingerprints.json)

The independent Main Menu witness opened each generated writer's save in a fresh process and continued it twice. Both cases reopened the same generated map and checkpoint, released into play and left the copied bank bytes intact. [Main Menu Continue](../../../GirlSavior/Saved/GeneratedHunt/31/QA/Win64MenuReads01/Summary.json)

The second Development build at `GirlSavior/Saved/GeneratedHunt/31/Packages02` passed all 11 cases with exit code 0. Cold Continue returned to an 11-room straight layout at 0/1 with the target alive, and to a 9-room turned layout at 1/1 with the target defeated, the gate open and four cores in the bag. Both snapshots retained their run and shape IDs and the copied bank bytes. The cooked inventory contains both Hunt worlds and their catalog and loot assets. Both builds used the same gameplay code and assets. The second build changed the Development probe's readiness wait.

Win64 physically traversed the retreat on both shape families, through the north opening of the refuge on the earlier turn and through its east opening on the later turn. The 12-room layouts passed native assembly preflight in the advanced progression test. The rendered sessions and recorded Win64 witnesses exercised lengths 9–11. The catalog contains ordinary and quiet variations around the single reserved elite. The optional-elite case checks the marked-actor contract using a same-role decoy in Automation.

[Final matrix](../../../GirlSavior/Saved/GeneratedHunt/31/QA/Win64Matrix02/Summary.json) · [Final fingerprints](../../../GirlSavior/Saved/GeneratedHunt/31/QA/Inventory02/Fingerprints.json) · [Cook inventory](../../../GirlSavior/Saved/GeneratedHunt/31/QA/Inventory02/Packages.csv) · [QA notes](../../../GirlSavior/Saved/GeneratedHunt/31/QA/Results.md)

## Player acceptance

The player accepted Step 31 on 2026-12-11 and requested removal of temporary files. The player launcher seeded a separate profile with Liora rescued and kept it across restarts. The manual checklist covered early retreat with the target alive, forward extraction after the kill and Continue from the written checkpoint.

The first launcher depended on `pwsh` being on Codex's PATH. Reproduced the failure with a Windows-only PATH, then switched the wrapper to the system Windows PowerShell path and made fixture hashing independent of PowerShell modules. The wrapper keeps errors visible. Verified the same launcher from CMD with the Windows-only PATH, the copied save hash and a responsive Win64 window at the [main menu](../../../GirlSavior/Saved/GeneratedHunt/31/PlayerAcceptance/Profile/Saved/Logs/GirlSavior.log).

## Accepted build cleanup

Removed both Step 31 Win64 Development test archives, their cook and staging copies, the isolated profiles' generated `Intermediate` directories, temporary launchers and local caches. The deleted files total 14.47 GB. Verified both executable fingerprints before removal, copied and checked 54 packaging evidence files, and confirmed that all 52 retained save files were unchanged. Rebuild a fresh package to replay the saved fixtures. [Cleanup record](../../../GirlSavior/Saved/GeneratedHunt/31/Cleanup.json) · [Retained packaging evidence](../../../GirlSavior/Saved/GeneratedHunt/31/BuildEvidence/PreservedFiles.json)
