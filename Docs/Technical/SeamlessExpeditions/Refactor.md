# Expedition entry and generation after Step 62

[Architecture](../Architecture.md) · [Data asset index](../Architecture/EntryPoints.md#table-catalogs) · [Step 62](Execution62.md)

## Live path

1. Main Menu chooses a campaign destination. `SeamlessWorld` owns the pawn, camera, door collision and two galleries. The Table and entrance preparation edit the loadout. Neither sends the player into combat.
2. [Entrance roster](../../../GirlSavior/Source/GirlSavior/Expeditions/Passages/GirlSaviorEntranceRoster.h) identifies a physical mission. [Transition subsystem](../../../GirlSavior/Source/GirlSavior/Expeditions/GirlSaviorExpeditionTransitionSubsystem.cpp) verifies the crossing. [Prompt](../../../GirlSavior/Source/GirlSavior/Expeditions/GirlSaviorEntrancePrompt.inl) reads the confirmed projection. A cached label never opens a door.
3. [Passage admission](../../../GirlSavior/Source/GirlSavior/Expeditions/GirlSaviorExpeditionPassageAdmission.inl) owns the ticket. [Mission route generator](../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GirlSaviorMissionRouteGenerator.cpp) selects and fits a new plan. [Launch assembly](../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GirlSaviorExpeditionLaunchAssembly.cpp) binds it to the mission. [Materializer](../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GirlSaviorExpeditionLayoutMaterializer.cpp) places the rooms and validates walkability.
4. [Early gateway](../../../GirlSavior/Source/GirlSavior/Expeditions/GirlSaviorEarlyGateway.inl) preserves the occupied floor while the return corridor replaces its neighbours. [Terminal passage](../../../GirlSavior/Source/GirlSavior/Expeditions/GirlSaviorTerminalPassage.inl) handles Continue and defeat. A suspended visit resumes at its physical door. A committed active checkpoint resumes from Main Menu.
5. [Visit transactions](../../../GirlSavior/Source/GirlSavior/Save/GirlSaviorVisitTransactions.inl) own admission, suspension, receipt acknowledgement and re-entry writes. Maintain the original E1 catalog key in checkpoints and route digests. Resolve that key with `LoadSavedGeneration` at the asset boundary. The old object path is a stored identifier, not an instruction to reinstall the archive.

## Scope and evidence

Started 17 December 2026 at 13:54 Moscow on 4e24256fc25334707b767d4d1262a176b44b3852 with [local edits](../../../GirlSavior/Saved/ExpeditionRefactorEvidence/Before.txt). The player requested cleanup, archive, data consolidation and refactoring after accepting Step 62. Preserve campaign semantics, saved identities and test coverage. No new gameplay, reset or commit.

| Area | Owner | Check |
| --- | --- | --- |
| Dispatch | Primary and retire | Retire obsolete probes, preserve active procedural callers and named Automation tests |
| Mission assets | Primary and dataaudit | Compare every nested recipe and both route references per mission after disk reopen |
| Generation and transitions | Primary and generation | Preserve selection and state order, reduce repeated work |
| Review | Independent reviewer and Unreal QA | Verify keys, controller mask, PIE and packaged menu flows |

[Retired dispatch](../../../Archive/Expeditions/PreSeamless/RetiredDispatch/README.md) · [Prototype archive](../../../Archive/Expeditions/PreSeamless/PassagePrototypes/README.md) · [Original assembly assets](../../../Archive/Expeditions/PreSeamless/Generation/README.md)

## Volume and boundaries

Raw physical lines including comments and blank lines. Count files on disk in the same roots before and after the migration, excluding generated caches, the archive, third-party plugins and all Saved output. Source includes C++, headers, inline files and C# build rules. Tests counts external scripts, including local procedural test tools. [Before by file](../../../GirlSavior/Saved/ExpeditionRefactorEvidence/Before.json) · [After by file](../../../GirlSavior/Saved/ExpeditionRefactorEvidence/After.json)

| Scope | Files before → after | Lines before → after |
| --- | ---: | ---: |
| GirlSavior/Source | 564 → 557 | 172,353 → 167,599 |
| Expeditions subset of Source | 207 → 204 | 65,805 → 62,082 |
| GirlSavior/Tests | 175 → 169 | 32,922 → 32,397 |
| Source and external tests | 739 → 726 | 205,275 → 199,996 |
| Content packages | 383 → 375 | Binary |

Nine archived probe and stub source files account for 4,758 lines. All other Source changes combined add four lines, including compatibility and tests. The old single-door world, mock admission and parallel cold-read implementation left the production coordinator. The generation job now computes path statistics in one traversal and defers shared allocations until the plan passes. The door reuses the campaign projection and formatted prompt until the generation, campaign, selected door, uncertainty, approach or menu state changes. Opening still checks the current loadout and ticket. Mask updates keep the opposite side hidden on reversals and avoid rebuilding membership lists on a steady frame. The probe input helper is shared by the terminal and roster checks.

**Retained intentionally.** The seven generated TestMaps and seven authored fixture identities still serve catalog validation, stored routes and isolated regressions. Only the seven Passages shells stream in the public loop. `RequestIsolatedMapLaunch` requires the existing isolated campaign path. Generated, survey and gathering probes still serve procedural art experiments. Both room standards are used, the 1 m standard by live generation and the original by fixed fixtures. The E1 epoch, bank validation, route identity checks, failure handling and protection against duplicate awards are unchanged. Retain the reflected table settings type names for existing content.

## Verification

The source roster contained seven standalone assembly catalogs. The seven nested recipes retain 70 templates and 399 variants. A fresh commandlet checked all property values and 14 map owners with the standalone packages absent. [Snapshot](../../../GirlSavior/Saved/ExpeditionRefactorEvidence/LegacyRecipes.json) · [Readback](../../../GirlSavior/Saved/ExpeditionRefactorEvidence/RecipeFinal.log) · [Saved world dependency scan](../../../GirlSavior/Saved/ExpeditionRefactorEvidence/Worlds.log). The dependency closure decreased from 320 to 313 packages.

Before modifying the data, the existing Editor produced [a suspended run](../../../GirlSavior/Saved/Step62Evidence/RefactorBefore/Walk.log) and [an active spur](../../../GirlSavior/Saved/Step62Evidence/RefactorActive/Walk.log). The new module restored [the same door at 1/2 and completed it](../../../GirlSavior/Saved/Step62Evidence/RefactorResume/Walk.log) and [resumed the paused spur](../../../GirlSavior/Saved/ExpeditionRefactorEvidence/OldActive/Walk.log). [Win64 also completed the retained Step 60 fixture](../../../GirlSavior/Saved/Step62Evidence/RefactorOldWin/Walk.log) through Main Menu and the original doorway. The tests use isolated copies and preserve the original bank hashes. No user campaign was reset.

[Rendered PIE](../../../GirlSavior/Saved/Step62Evidence/RefactorQABack/Walk.log) and [Win64 Development](../../../GirlSavior/Saved/Step62Evidence/RefactorWinBack/Walk.log) passed the delayed gate, reversal, partial hand-in and final report. Win64 ran from Main Menu with no map override at 120 FPS cap. The player movement action drove the passage. Mission interactions used staged positioning. [All 20 size and mission cases](../../../GirlSavior/Saved/Step62Evidence/RefactorAll-Roster.json) passed on Package1 before the final mask allocation pass. Fixed-step roster timings are unsuitable for FPS comparisons.

The final [Editor build](../../../GirlSavior/Saved/ExpeditionRefactorEvidence/Build6.log) and [Win64 Development package](../../../GirlSavior/Saved/ExpeditionRefactorEvidence/Package2.log) succeeded after fixing unity build name collisions. [Automation](../../../GirlSavior/Saved/ExpeditionRefactorEvidence/Full2/index.json) matched the [311-case ledger](../../../GirlSavior/Saved/Step62Evidence/RefactorLedger.csv). There were 287 clean passes, 24 passes with warnings, no failures and no skipped cases. Navigation diagnostics remain. [Development cook](../../../GirlSavior/Saved/ExpeditionRefactorEvidence/Cook2.txt) verified 32 maps and 330 assets.

After the final mask change, Win64 verified [reversal and terminal delivery](../../../GirlSavior/Saved/Step62Evidence/RefactorFinalBack/Walk.log), [Hunt suspension](../../../GirlSavior/Saved/Step62Evidence/RefactorFinalHunt/Walk.log) and [the long rescue spur checkpoint](../../../GirlSavior/Saved/Step62Evidence/RefactorFinalSpur/Walk.log). The [fixed-step run without rendering](../../../GirlSavior/Saved/Step62Evidence/RefactorSoak/Walk.log) completed 100 cycles, 127 returns and 25 reversals. Two suspended visits remained. The final stationary sample had zero pending callbacks and zero drift. [Post-GC samples](../../../GirlSavior/Saved/ExpeditionRefactorEvidence/Soak.csv) showed seven timers throughout and private memory rising from 630 MiB at cycle 10 to 657 MiB at 100. This run cannot establish a memory plateau or GPU behavior. No matched before/after FPS benchmark, fresh Shipping build or human playtest was performed for this refactor. Local evidence under Saved may expire.
