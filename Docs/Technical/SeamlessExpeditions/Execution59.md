# Step 59 · Terminal return and Continue

[Plan and acceptance matrix](Step59.md) · [Player acceptance of Step 58](Execution58.md#player-acceptance) · [Save playtest](../../OpenItems/GS-022-SaveProgressPlaytest.md)

Technical checks passed. Accepted after manual review. Started 16 December 2026 22:35 Moscow on f44394e4303693014550d2ad4b83008e38a4b812, dirty checkout including earlier seamless work and unrelated files. [Starting status](../../../GirlSavior/Saved/Step59Evidence/Before.txt). The player authorized cleanup of Step 58 including review profiles and implementation of Step 59. Preserve all unrelated progress and the existing epoch. Full door roster remains Step 60.

| Unit | Owner and boundary | Required check | Status |
| --- | --- | --- | --- |
| A | Primary, accepted Step 58 outputs | Scoped deletion and retained evidence | Verified |
| B | ledger59, bounded worker, campaign storage and settlement types | Retry, death and prior-deposit arithmetic | Verified |
| C | ui59, Unreal UI, Camp | Receipt, pause, abandon cancel and confirm | Verified |
| D | menu59, bounded worker, Core main menu | Preview, replacement and dispatch | Verified |
| E | Primary, sessions, encounter and world | Active restoration, terminal and death arrivals | Verified |
| F | Primary and Unreal QA after B–E | Automation, PIE and packaged interruptions | Verified for the cases below |
| G | Player after F | Signage, Continue, report and abandon | Accepted |

The primary owned builds and integration. QA owned the assigned rendered runs. Usage and cost telemetry unavailable.

## Integration checkpoint

Editor Build2 exposed a second admission from the navigation callback and a missing post-respawn receipt. Build3 restored the receipt, then found the streamed presenter had no hero when the first pause opened. Build4 bound the HUD before the pause while keeping combat held. [Active4](../../../GirlSavior/Saved/Step59Evidence/Active4/Walk.log) restored the recorded marker, paused and resumed with unchanged banks. [Full4](../../../GirlSavior/Saved/Step59Evidence/Full4/index.json) matched all 303 cases at that revision. Review also corrected the level baseline to the first admission and retained a readable failure when returning to the main menu.

Build5 and [Win64 Package3](../../../GirlSavior/Saved/Step59Evidence/Package3.log) passed the following checks on isolated E1 profiles. Editor DLL SHA-256 `F042AED54CB3ADE2204509DC93C568F50577172B71222A57F26AC9962BA28418`. Win64 Development SHA-256 `3474423E042E71D3F6BE42547C387890335D9A8580B0AD5FB63F6F32DC414A24`.

| Evidence | Observed |
| --- | --- |
| [PIE final](../../../GirlSavior/Saved/Step59Evidence/QAPIE59/Walk.log) | New Game, Gathering, 2/2, final return on foot and report. Visit 1 generation 4. The 768 × 344 viewport requires scrolling. |
| [Win64 re-entry](../../../GirlSavior/Saved/Step59Evidence/QAWin59/Walk.log) and [report](../../../GirlSavior/Saved/Step59Evidence/QAWin59/Captures/06Result.png) | Continued the saved 1/2 door on visit 2. Completed early exit with the final chest still available. Two material stacks in the earlier deposit (4 and 2) stayed separate from the four terminal credits (6, 4, 2 and 1). Generation 6. |
| [Report reboot and Esc](../../../GirlSavior/Saved/Step59Evidence/QAReport59/Walk.log), [acknowledgement](../../../GirlSavior/Saved/Step59Evidence/QAAck59/Walk.log), [closed on reboot](../../../GirlSavior/Saved/Step59Evidence/QAAckCold59/Walk.log) | Report contents matched in 1280 × 720. Enter changed one bank and no stock. Generation 7 remained unchanged on reboot. |
| [Simultaneous exit and lethal damage](../../../GirlSavior/Saved/Step59Evidence/Race59/Walk.log), [defeat](../../../GirlSavior/Saved/Step59Evidence/Defeat59/Walk.log) and [reboot](../../../GirlSavior/Saved/Step59Evidence/DeadReport59/Walk.log) | Death won. A fresh Camp pawn received one saved report. The incomplete goal granted no objective XP. |
| [Lost readback](../../../GirlSavior/Saved/Step59Evidence/Lost59/Walk.log), [fresh repeat](../../../GirlSavior/Saved/Step59Evidence/Repeat59/Walk.log) | The writer adopted the completed bank. A new departure after acknowledgement used a fresh RunId, visit 1, 0/2. |
| [Decline replacement](../../../GirlSavior/Saved/Step59Evidence/CancelNew59/Walk.log), [replace](../../../GirlSavior/Saved/Step59Evidence/New59/Walk.log) | Cancellation retained both banks. Confirmed replacement changed campaign identity and started with no visits or receipts. |

The initial [write refusal](../../../GirlSavior/Saved/Step59Evidence/Write59/Walk.log) left a verified unchanged base and a retained candidate. A second interaction generated a conflicting operation. Correction holds the exit and retries the original frozen snapshot. See the corrected run and mission checks below.

## Interruptions and recovery

[RunTerminal.ps1](../../../GirlSavior/Tests/RunTerminal.ps1) launches the saved MainMenu in a new disposable profile and records executable or DLL SHA, arguments, captures and both bank manifests. Pass `-Label <fresh>`, `-Mode <case>`, and either `-PIE` or `-PackagedExe <path>`. The packaged runner waits for a flushed boundary marker before terminating its own child. Use `-SourceTerminalLabel <previous>` to open a copy in a new process. [Probe](../../../GirlSavior/Source/GirlSavior/Expeditions/Passages/GirlSaviorTerminalProbe.cpp) uses Slate keys and Enhanced Input in the galleries. It stages cache, portal and exit interactions after admission. Each cold test compares verified campaign and gameplay state. Read-only modes compare file hashes and timestamps. The primary evidence directory for each case also contains Launch.json, BanksBefore.json and BanksAfter.json.

| Win64 interruption | Reopened result |
| --- | --- |
| [Fresh outbound](../../../GirlSavior/Saved/Step59Evidence/Fresh59/Walk.log), before entry | [Camp](../../../GirlSavior/Saved/Step59Evidence/FreshCamp59/Walk.log) at generation 1. |
| [Staged re-entry](../../../GirlSavior/Saved/Step59Evidence/Out59/Walk.log), generation 3 | [Cancellation](../../../GirlSavior/Saved/Step59Evidence/Cancel59/Walk.log) retained 1/2 and unchanged banks. [Confirmation](../../../GirlSavior/Saved/Step59Evidence/Abandon4/Walk.log) removed only that run. |
| [Just admitted](../../../GirlSavior/Saved/Step59Evidence/ActiveSeed59/Walk.log) | [Active](../../../GirlSavior/Saved/Step59Evidence/ActiveBoot59/Walk.log) generation 2 at the ward. |
| [Before terminal](../../../GirlSavior/Saved/Step59Evidence/Before59/Walk.log) | [Active](../../../GirlSavior/Saved/Step59Evidence/Resume59/Walk.log) generation 3 at ObjectiveComplete. [Exit to menu](../../../GirlSavior/Saved/Step59Evidence/PauseQuit4/Walk.log) and [Continue again](../../../GirlSavior/Saved/Step59Evidence/Retry4/Walk.log) kept the same marker and visit. |
| [After terminal](../../../GirlSavior/Saved/Step59Evidence/End4/Walk.log) and [inbound](../../../GirlSavior/Saved/Step59Evidence/Inbound59/Walk.log) | [Post-publication](../../../GirlSavior/Saved/Step59Evidence/EndReport4/Walk.log) and [mid-walk](../../../GirlSavior/Saved/Step59Evidence/Report59/Walk.log) both booted to the unread Camp report at generation 4. |
| [Before acknowledgement](../../../GirlSavior/Saved/Step59Evidence/PreAck59/Walk.log) → [after acknowledgement](../../../GirlSavior/Saved/Step59Evidence/PostAck59/Walk.log) | Generation 4 still offered the report. At generation 5 the [next boot](../../../GirlSavior/Saved/Step59Evidence/Closed59/Walk.log) stayed closed. |

The [pre-deposit](../../../GirlSavior/Saved/Step58Evidence/Before/Walk.log) and [post-deposit](../../../GirlSavior/Saved/Step58Evidence/After/Walk.log) writer checks belong to Step 58. They used stop hooks. Step 59 used forced child termination around admission, final settlement and acknowledgement.

## Restore variants

[Build6](../../../GirlSavior/Saved/Step59Evidence/Build6.log) and [Package4](../../../GirlSavior/Saved/Step59Evidence/Package4.log) corrected the failed-write path. The [Win64 retry](../../../GirlSavior/Saved/Step59Evidence/Refuse4/Walk.log) returned FailedUnchanged at generation 3 then Applied at 4 with the same operation C753F0914EA08759D4449B8810AE5C12. [Death in PIE](../../../GirlSavior/Saved/Step59Evidence/QADeath4/Walk.log) showed the projectile cause, 1/2, no objective XP, and per-stack 2 → 1 and 4 → 2. [Saved scene](../../../GirlSavior/Saved/Step59Evidence/VN4/Walk.log) resumed C01_M01_Liora_D03 without a write. [Loss preview](../../../GirlSavior/Saved/Step59Evidence/Abandon4/Captures/03Abandon.png) and [confirmation](../../../GirlSavior/Saved/Step59Evidence/Abandon4/Captures/05Abandoned.png) show the route loss and prior delivery separately. [Completed early delivery](../../../GirlSavior/Saved/Step59Evidence/QAFinal4/Walk.log) and [repeat after a previous visit](../../../GirlSavior/Saved/Step59Evidence/SaveAgain4/Walk.log) passed.

A first upgrade fixture incorrectly attached a pending choice to the waiting state in the starting ward. The corrected variant uses active combat, a spent hearth and a real three-card draw. A separate [failure before the portal](../../../GirlSavior/Saved/Step59Evidence/PrePortal7/Walk.log) exposed a genuine double binding. A new held admission needs enemy attack state for its initial capture. A restored attack binds itself from the checkpoint and rejects an existing owner. The [enemy initializer](../../../GirlSavior/Source/GirlSavior/Enemies/GirlSaviorEnemyCharacter.cpp) now distinguishes these paths. [The failing profile](../../../GirlSavior/Saved/Step59Evidence/PrePortal9/Walk.log) and [rendered PIE](../../../GirlSavior/Saved/Step59Evidence/QAPortal9/Walk.log) both resumed the same 50-room route, three enemies and portal marker at generation 4.

[Final Editor Build9](../../../GirlSavior/Saved/Step59Evidence/Build9.log), DLL SHA-256 `8536644762138838C32FA3BC3D3550C4F85771F137953CD7C79C3DE489E9261E`. [Full9 Automation](../../../GirlSavior/Saved/Step59Evidence/Full9/index.json) matched [the inventory](Inventory/CompareAutomation.py) with `--terminal`. All 305 tests succeeded, 285 clean and 20 with warnings. No failures, missing, unfinished or duplicate entries. The [save fixtures](../../../GirlSavior/Source/GirlSavior/Tests/VisitTransactionTests.cpp) check 12 deposited, 5 spent, 5 carried at death, 2 credited, 3 lost, stock 9. They also cover interleaved XP, same-door replay after delivery and verified evacuation surviving defeat. [Results projection](../../../GirlSavior/Source/GirlSavior/Tests/TerminalResultsViewTests.cpp) checks the capped level, empty final bag and completed early exit. Explicit recovery and New Game mirror retry were exercised in Automation. Weapon and rescue settlement are Development fixtures. Their ordinary doors belong to Step 60.

[Win64 Development Package5](../../../GirlSavior/Saved/Step59Evidence/Package5.log) SHA-256 `3371F66861360B0F754392F44B4CA8493103DE549B9E4B8C3F735FFACC192B61`, cook with zero errors and warnings. Built with `GirlSavior/Build/PackageGirlSaviorWin64.ps1 -OutputRoot GirlSavior/Saved/Seamless59/Package5 -Configuration Development`. Packages 1–4 are superseded in the same root.

- [Final exit](../../../GirlSavior/Saved/Step59Evidence/QAEnd5/Walk.log) and [report](../../../GirlSavior/Saved/Step59Evidence/QAEnd5/Captures/06Result.png) verified 2/2, 30 objective XP, no loss, four terminal rows and one Camp stream.
- [Spur](../../../GirlSavior/Saved/Step59Evidence/Branch5/Walk.log), [pending choice](../../../GirlSavior/Saved/Step59Evidence/Offer5/Captures/02Offer.png) and [pre-portal](../../../GirlSavior/Saved/Step59Evidence/PrePortal5/Walk.log) restored through the ordinary Continue action. Use SeedSpur → Active, SeedOffer → Offer and SeedPortal → Active. The branch variants use a disposable checkpoint built from the recorded opening. The portal uses its actual pre-activation writer. The offer IDs matched exactly before input.
- Package5 repeated [before deposit](../../../GirlSavior/Saved/Step58Evidence/S59DepositBefore/Cold/Walk.log) and [after deposit](../../../GirlSavior/Saved/Step58Evidence/S59DepositAfter/Cold/Walk.log) with the Step 58 stop hooks. The first boot found the previous active checkpoint. The second found the committed suspended campaign. The three newly generated S59Deposit profiles were consolidated under `GirlSavior/Saved/Seamless59/DepositFixtures`. For another run create a fresh label with RunSuspension.ps1 and use that label with -Source58Label.
- [Cross-run manifest](../../../GirlSavior/Saved/Step59Evidence/Verified.json) records 43 logs and 20 comparisons of the two campaign banks including timestamps. Historical failures remain in the evidence directory. Startup diagnostics before discovery and a navigation bounds warning while retiring the old shell were observed. No Shipping run. Keyboard and gameplay probes do not cover a full unassisted combat playthrough, mouse or player judgement.

## Player review

The four launchers in `GirlSavior/Saved/Seamless59` open the ordinary MainMenu with independent persistent review profiles and Gathering seed 0. PlayTerminal starts fresh, ResumeTerminal resumes at 2/2, PlaySuspended supplies the 1/2 door, and ReviewResults opens the earlier and final rewards together. Check the exit signs, walk back through the turn, press Esc in results, close explicitly, then start a new 0/2 visit. At the suspended door R opens the loss preview. Check cancellation before confirming. Retain the review tree until player acceptance. Then apply [the cleanup rule](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance) and keep Step59Evidence.

The primary handled integration, builds and evidence. Bounded workers handled the menu, ledger and visit fixtures. The Unreal UI specialist handled Camp views. Independent review identified duplicate admission, the level baseline and error presentation. Unreal QA checked both rendered modes. Roles were assigned through installed profiles. Independent usage and cost data were unavailable.

On 16 December the player requested retention for manual testing. Acceptance is deferred. Work took about 41 minutes including builds and verification. Usage and model cost measurements were unavailable.

## Player acceptance

The player verified the manual build on 16 December 2026, confirmed correct behavior and authorized cleanup. The review links above are historical.
[Retirement manifest](../../../GirlSavior/Saved/Step60Evidence/Retired59.json) verifies the isolated Step 59 tree was removed, including all five packages, 149 save files and the manual launchers. Retained Step59Evidence contains the logs, manifests and captures.
