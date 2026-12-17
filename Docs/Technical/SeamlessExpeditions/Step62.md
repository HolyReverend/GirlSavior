# Step 62 · Integrated acceptance and retirement

[Execution record](Execution62.md) · GDD checked 2026-12-16. [Roadmap](../Roadmap/PlayableBaseline.md#step-62) · [Block](ImplementationPlan.md) · [Previous](Step61.md) · [Retained Step 63](../Roadmap/PlayableBaseline.md#step-63)

Prove the same playable build carries the hero through Camp, expeditions and repeated visits without losing continuity, state or rewards. The release evidence must distinguish physical re-entry from [main-menu Continue](../../GameDesign/Mechanics/Expeditions/SuspendedExpeditions.md#продолжить-после-закрытия-игры). Use the [first session](../../GameDesign/FirstSession.md), [complete route criteria](../../GameDesign/Mechanics/Expeditions/ExpeditionProceduralGeneration.md#критерии-проверки) and [return rules](../../GameDesign/Mechanics/Expeditions/ExpeditionReturn.md) for the player verdict.

## 62A · Freeze a reproducible candidate

1. Collect the 54A baseline and ledger, 54B reset factory, 55 codec and failure witnesses, 56 cancellation trace, 57 canonical plans, 58 deposit sequence, 59 crash matrix, 60 door roster and 61 hardware results. Identify the last revision of each dependency. Re-run affected gates if assets, schema, cook profile, streaming or timings changed. A player observation from another build stays dated.
2. Rebuild the [Editor target](../Unreal59ReleaseVerification.md#editor-build-and-headless-automation), reopen each saved world, inspect Blueprint native parents, catalog and variant references, Camp placement, collision, nav bounds, anchor uniqueness, menu bootstrap and soft dependencies. Trace old full-map launch and resume paths from every controller, automation fixture and launcher. Compare `Config/DefaultGame.ini` and `Config/Custom/DevelopmentCook/DefaultGame.ini`. Ordinary gameplay must work outside DeveloperExpeditions. Exclude archive includes, obsolete auto-imported banks and debug-only door providers from production dependencies.
3. Run focused automated cases, then the full discovered GirlSavior suite. Reconcile the [individual case ledger](ResetAndTests.md#step-54) by name and successor assertion. Mark skipped, undiscovered, warning, crash and failed outcomes separately. Verify split/parameterized leaves actually ran. Reject unexplained lost coverage even if the remaining report is green. [Fixture lessons](../Lessons/FixturesAndEvidence.md#choosing-fixtures-and-reading-test-results)
4. Use the [project packaging script](../../../GirlSavior/Build/PackageGirlSaviorWin64.ps1) from the repository root with a fresh attempt directory. Example for the first candidate:

```powershell
./GirlSavior/Build/PackageGirlSaviorWin64.ps1 -Configuration Development -Phase Full -OutputRoot GirlSavior/Saved/SeamlessExpeditions/62/Candidate01
```

Record toolchain, cooked inventory, executable hash, paths and flags. Isolate profiles and output roots per process. Start the player path from Main Menu without a command-line map override. Allocate separate profiles to destructive, injected-fault and ordinary play. Development-only parameter overrides supply repeatable cases and must be listed beside results. A build or probe cannot substitute for rendered movement.

## 62B · Exercise the public loop

Run the [nine combinations](Step60.md#build-the-roster) at eligible minimum and maximum size. Include fresh and taught Liora separately. In Editor and packaged builds use normal Camp controls, movement, door entry, withdrawal, re-entry and results. Use the same signed input facts for comparisons. For gates that require mutually exclusive outcomes fork independent tests from one generated precondition.

| Case | Action and acceptance |
| --- | --- |
| First play and preparation | New Game, follow the signs with the default kit, approach a locked destination, change support and weapon, save, inspect another mission, close and use a different door. No automatic dispatch. Correct access, focus and kit. |
| Live walk | Reverse in A and B, stand in closing sweep, dash through an opening, cancel during a late callback and enter a different route. Continuous world, same hero and floor. No push, duplicate visits, hidden geometry, camera cut or pursuer in Camp. |
| Generated map | Check branch reaches and backs out of each spur, both leg choices, common objective, locked and unlocked gate, early and final exits, optional reward and return route. Compare source counts before departure, after remount and after a cold read. |
| Long rescue | Use the [historical seed 693317394](../RuntimeExpeditionGeneration/Execution.md#packaged-checks-after-consolidation) as a starting control. Reconfirm current level cap and input revision. At 50 rooms verify four spurs, two common hearths, both paths and their legal retreat. Record actual lengths. Restore an active spur, withdraw at the gateway and re-enter there. Verify the first and last rooms and both sides of the restored edge. |
| Resource economy | Repeat 1/2, spend, changed loadout, empty submission and 2/2. Replay the [12/5 deposit and terminal loss example](Step59.md#terminal-gateway-and-report-witness). Compare credited versus previously delivered stacks, actual remaining charges, XP subtotal, campaign health and objective status. Terminal repeat resets sources only for the new RunId. |
| Competing runs | Retain two suspended runs while losing a third. Deliver a personal item, advance a story, save a dialogue and return in reverse order. Verify a damaged binding cannot reroll its route. Confirm abandonment only consumes the selected record. |
| Termination | Compare final exit, completed early delivery, abandoned run and death with odd material counts. Force lethal damage on the confirmation frame. Check defeat priority, rescue already confirmed, lost map and weapon, retained deposits and independent report acknowledgement. |
| Interrupted writes | Run every [restart boundary](Persistence.md#step-59) in fresh processes. Include lost readback after a successful write, a restored dependency, New Game cancellation and interrupted replacement. Compare the entire generation and a second retry. Never wipe a valid new profile to recover. |
| UI and presentation | Verify an interrupted upgrade choice, verified inventory, paused cold load, held movement and cleared combat input, unavailable Continue reasons, door state after purchase and report closure at the correct Camp approach. Repeat with muted sound and reduced effects. |

For a changed seed revision record the actual route digest and an equivalent 50-room witness. The illustrated map is a topology example. Use a valid committed checkpoint inside the spur, not a transient camera location. Keep fixtures and direct damage injection separate from unassisted play.

## 62C · Soak and player acceptance

- Run at least 100 complete round trips in one process. Proposed distribution is 25 reversals, 25 deposit/re-entry cycles, 25 final deliveries and 25 mixed exits with multiple suspended doors. Count a reversal after walking back to Camp, and a deposit cycle after re-entry and a subsequent return. Use repeatable sites for the long loop. Exercise one-shot missions in independent campaigns. Restart tests remain a separate batch.
- Sample settled Camp after warmup and every ten cycles. Compare live objects by owner, handles, interaction registrations, pending callbacks, input mappings, effects, navigation data, RAM, VRAM and transform drift. Examine unexpected growth, repeat after releasing pending work and record the cause. Recheck [performance and waiting](Step61.md) with the release candidate. Keep misses and unsupported hardware visible.
- Replay [Magic Shooting Gallery](../MagicShootingGallery/Execution.md#player-acceptance-and-cleanup) after entry through an actual eligible door. Use fresh factories. Verify interruption, curtain timing, retry, victory and one claim after re-entry and cold Continue. A forced isolated variant documents coverage only for that fixture.
- Ask for an uncoached player walk from the hearth, recognition of all directions and suspended status, a turn at the midpoint, return with a partial objective, a second mission and successful homecoming. Capture whether the player recognized the same place and understood stock changes, perceived delay and any unwanted reset. Log each issue with a reproducible starting point, expected and actual state, owner and required replay. Use [GS-019](../../OpenItems/GS-019-CampInteractionPlaytest.md), [GS-022](../../OpenItems/GS-022-SaveProgressPlaytest.md) and [GS-006](../../OpenItems/GS-006-ExpeditionPacing.md).

## Exit

Record technical pass, open measurements and player verdict independently. Save failure, duplication, lost progress, unsafe movement, stale dispatch and broken recovery block release. Return issues to the owning step, replay the failing case plus adjacent transitions and rerun the affected matrices on a matching cook. Publish dated results with links to retained evidence. Update architecture from observed behavior, move accepted roadmap rows once and apply [cleanup after acceptance](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance). Keep the original Step 63 verdict. The next unimplemented feature is [Betraying Floor](../Roadmap/FurtherMechanics.md#step-64).

## Required skills

Use `ue-run-tests` and `ue-testing-debugging` for suite and failure evidence, `ue5-performance-packaging` for Win64 and soak, `girlsavior-expedition-content-validation` and `girlsavior-expedition-world-assembly` for graph and world checks, `ue-serialization-savegames` for storage and `girlsavior-visual-review` for human-visible acceptance.
