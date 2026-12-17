# Step 62 · Integrated acceptance and retirement

[Contract](Step62.md) · [Prior player verdict](Execution61.md#player-acceptance) · [Roadmap](../DevelopmentRoadmap.md)

Started 17 December 2026, 12:01 Moscow on f44394e4303693014550d2ad4b83008e38a4b812, [existing working changes](../../../GirlSavior/Saved/Step62Evidence/Before.txt). The player authorized Step 61 cleanup and Step 62 implementation. Keep evidence separate from disposable profiles. Do not advance to Step 64 or change the prior Step 63 verdict. No commit requested.

| Area | Owner | Acceptance | State |
| --- | --- | --- | --- |
| 61 | Primary | Record review and remove temporary tree | [Verified](../../../GirlSavior/Saved/Step62Evidence/Retired61.json) |
| 62A | Primary, world62 | Saved content, production dependencies, build and test inventory | Verified for stated profiles |
| 62B | Primary, restart62, QA | Physical roster, restart witnesses and independent outcome assertions | Scripted witnesses passed, scope below |
| 62C | Primary, gallery62, QA | 100 cycles, retained gallery, separate player verdict | Accepted after manual review |

The primary owns integration, machines and builds unless explicitly handed to QA. The bounded workers own only their validation scripts or isolated test unit. Cost telemetry is unavailable. The 61 GPU incident, frame spikes and PIE import caveat remain open independently of the player verdict.

## Frozen inputs

Use the [original case inventory](Inventory/README.md), [Step 54 reset and factory evidence](Execution.md), [Step 55 visit codec](Execution55.md), [Step 56 cancellation](Execution56.md), [Step 57 live assembly](Execution57.md), [Step 58 deposit](Execution58.md), [Step 59 restart boundaries](Execution59.md), [Step 60 roster](Execution60.md) and [Step 61 measurements](Execution61.md). These are dated witnesses. Preserve the accepted [Magic Shooting Gallery](../MagicShootingGallery/Execution.md) under its current number 63. Keep [existing runner entry points](Inventory/ReleaseRunners.md) separately from the player's actual travel path.

[Saved world inspection](../../../GirlSavior/Saved/Step62Evidence/Worlds2.log) reopened the menu, persistent world, Camp and seven mission shells. It verified native Blueprint parents, floor collision, seven distinct anchors, runtime Recast generation, arrival markers, Camp catalog and 320 project dependencies. The first commandlet used an incompatible SoftObjectPath for a Python registry call. The rerun resolved the data through the Editor asset subsystem. [Validator](../../../GirlSavior/Tests/CheckSeamlessWorlds62.py) · [Config and cook checks](../../../GirlSavior/Tests/CheckSeamlessCook62.py)

## Navigation regression

[EditorSoak](../../../GirlSavior/Saved/Step62Evidence/EditorSoak/Walk.log) failed while restoring Guardroom after 39 counted cycles. The persistent bounds ended at X = 98,500 cm. After successive aligned returns the early room was at X = 94,000. The positions of the remaining linked rooms put their centres at X = 100,000 and X = 101,500. Recast could not cover both ends. The exchange correctly refused unsafe activation.

The materializer now measures each projected room footprint with a 300 cm margin and includes occupied Camp where appropriate. When the footprint outgrows the current window it moves only the persistent navigation volume in XY. It verifies the new bounds and waits for registration before testing paths. Both timing guards, camera, floor owner and checkpoint coordinates remain unchanged. The [first successful repeat](../../../GirlSavior/Saved/Step62Evidence/NavSoak/Walk.log) completed 100 cycles, including five moves of the navigation window, at a fixed 30 Hz simulation without rendering. This witness predates the independent frozen route check.

[Build4 PIE](../../../GirlSavior/Saved/Step62Evidence/QA62EdgeHunt/Walk.log) and [Package4](../../../GirlSavior/Saved/Step62Evidence/QA62FinalHunt/Walk.log) also exercised an immediate move at the start of a dash. The full window update could exceed the 10-second readiness deadline. The gate remained closed and no visit was committed. Test the first approach after a forced window move separately from a cancellation that gives the rebuild additional time.

## Admission regression

[Hunt at a fixed 30 Hz](../../../GirlSavior/Saved/Step62Evidence/WinA-Minimum-Hunt/Walk.log) caught a preplaced target falling below the arena before the room finished registering. The previous projection used its live Z relative to the shell's holding plane. Readiness checked a different point. The materializer now translates the group intact, stops the character's residual motion and places just the target at the verified capsule centre. [Measured correction](../../../GirlSavior/Saved/Step62Evidence/Hunter4/Walk.log) was from −91.34 cm to +67 cm, followed by real encounter admission and a successful deposit. The strict enemy registration rule is unchanged.

Two initial fixture assumptions were wrong. Reconnaissance and the weapon profiles can specify a single trunk. The independent graph witness now requires an alternate path exactly when the saved room budget includes a second leg. Preparing a taught or unlocked roster first could invalidate the fresh maximum-level setup. A disposable profile now establishes level before granting prerequisites. The original failures are retained under EdA and WinA. [Runner](../../../GirlSavior/Tests/RunIntegratedRoster62.ps1)

## Recovery and rewards

[Saved 50-room spur](../../../GirlSavior/Saved/Step62Evidence/WSpur/Walk.log) used seed 693317394 with 26 and 28 rooms on the legal paths, four spurs and two common hearths. The branch fixture used a real receiving opening and committed the end of spur 3 through the ordinary checkpoint writer. [Cold Continue](../../../GirlSavior/Saved/Step62Evidence/SpurActive/Walk.log) restored the unchanged active run, pause and controls. The probe stages a saved position. It does not claim that a person walked each branch. The layout witness checks every link and coverage, while live readiness checks return paths through open joins.

The player path [started from Main Menu](../../../GirlSavior/Saved/Step62Evidence/QA62MenuFresh/Walk.log) with no positional map override. [Continue](../../../GirlSavior/Saved/Step62Evidence/QA62MenuReturn/Walk.log) opened Camp at the correct door. Walking through it admitted visit 2 with the same route and reward. The [interim exit](../../../GirlSavior/Saved/Step62Evidence/QA62MenuFresh/Captures/05EarlyExit.png) committed four building materials and two shards. The [terminal report](../../../GirlSavior/Saved/Step62Evidence/QA62MenuReturn/Captures/06Result.png) accounted for those separately and showed 30 XP. [PIE reversal and exchange](../../../GirlSavior/Saved/Step62Evidence/QA62Return/Walk.log) used two banks copied from a PIE profile.

[Magic Shooting Gallery I](../../../GirlSavior/Saved/Step62Evidence/WBoard/Walk.log) occurred in the generated transit room Course.00 on Gathering seed 24 at the level cap. The test entered through the physical door, staged at the mark and fired through the gameplay component. After a partial score it left the circle, restarted, waited through curtain motion and verified a single claim. The first attempt at the claim used the initial position of a moving chest. Rechecking reach against the settled volume fixed the witness. [Re-entry](../../../GirlSavior/Saved/Step62Evidence/WBoardBack/Walk.log) retained the claimed chest. [Active claim](../../../GirlSavior/Saved/Step62Evidence/Gallery4Claim/Walk.log) and [cold Continue](../../../GirlSavior/Saved/Step62Evidence/GalleryCold4/Walk.log) separately confirmed that a paused first visit cannot claim it a second time.

## Candidate and coverage

[Editor Build5](../../../GirlSavior/Saved/Step62Evidence/Build5.log) SHA-256 `5C39B2782CCA62DD4B996446A9269825C0C2D66479BF1E679AA88895885CE428` and [Win64 Development Package5](../../../GirlSavior/Saved/Step62Evidence/Package5.log) internal executable SHA-256 `059CD3AC1921A56DF8FE66D16094C1F0A3DE10E2EAD06E7F9EBE1F808C39FD5F`. The workspace includes prior uncommitted changes. This is a local candidate. Package3 failed compilation of a new test that used implicit weak pointer conversion. Package4 uses explicit validity checks. Package5 adds the window update scheduling fix.

[Focused5](../../../GirlSavior/Saved/Step62Evidence/Focused5/index.json) passed 27/27. [Full5](../../../GirlSavior/Saved/Step62Evidence/Full5/index.json) passed 311/311 with 287 clean and 24 warning-bearing cases. The [per-case ledger](../../../GirlSavior/Saved/Step62Evidence/FinalLedger.csv) reconciles all 270 original declarations, including all nine expansions of the complex declaration, into 278 baseline leaves plus 33 additions. Zero missing, skipped, failed or unexpected leaves. The 60 case warnings include negative fixtures and transient test worlds. Startup condition messages, Recast tile allocation and the shell removal NavModifierVolume warning are separate diagnostics. No baseline registration was removed to make discovery pass. The archived conversion sources remain outside the build. Active fixed-map fixtures continue to test engine travel or compatibility. The session checks a current active visit on ordinary resume before dispatching to SeamlessWorld. Legacy dispatch still has isolated callers.

[Shipping cook](../../../GirlSavior/Saved/Step62Evidence/DefaultCook.log) contains [30 maps and 336 assets](../../../GirlSavior/Saved/Step62Evidence/CookShippingVerified.txt). [DevelopmentCook](../../../GirlSavior/Saved/Step62Evidence/Cook5Verified.txt) contains 33 and 338. The first inventory check assumed all nine additional explicit map entries were exclusive to Development. [Editor readback of all seven assembly references](../../../GirlSavior/Saved/Step62Evidence/Worlds5.log) showed why seven are also cooked by dependency. [Catalog validation](../../../GirlSavior/Source/GirlSavior/Expeditions/Rooms/GirlSaviorExpeditionAssemblyCatalog.cpp) requires these saved world references to exist. They remain E1 identifiers. The corrected validator requires each one and rejects any other extra default map. DeveloperExpeditions, SeamlessMock and SeamlessPassageProof remain outside the default cook. Shipping was built and cooked only. Win64 Development was also staged, archived and executed.

[Editor game](../../../GirlSavior/Saved/Step62Evidence/EdFinal-Roster.json) and [Win64](../../../GirlSavior/Saved/Step62Evidence/WinFinal-Roster.json) each passed 20 rendered inputs on revision 4. They matched seed, endpoints, sizes, branch, cache, puzzle and hearth counts. Independent campaign IDs and rolled loot can give different full route digests. Equality of frozen route and reward is required within a resumed run. The fresh and taught rescue cases count separately. These runs use the normal movement action with a fixed simulation step, temporary progression fixtures and staged objective interactions. The Win64 runs enter through Main Menu. Human navigation and the complete unassisted combat loop remain separate checks.

| Mode | Minimum rooms | Maximum rooms |
| --- | ---: | ---: |
| Gathering in either region | 14 | 33 |
| Liora, fresh and taught | 16 | 50 |
| Stonebreaker | 15 | 46 |
| Survey | 13 | 38 |
| Either weapon location | 13 | 42 |
| Either owned-weapon replay | 13 | 33 |

[Restart batch](../../../GirlSavior/Tests/CheckRestarts62.ps1) passed 47 cases on Package4. [Smoke 4](../../../GirlSavior/Saved/Step62Evidence/Final-Smoke-Batch/Results.json) · [Terminal 13](../../../GirlSavior/Saved/Step62Evidence/Final-Terminal-Batch/Results.json) · [Deposit 9](../../../GirlSavior/Saved/Step62Evidence/Final-Deposit-Batch/Results.json) · [Loss 11](../../../GirlSavior/Saved/Step62Evidence/Final-Loss-Batch/Results.json) · [Menu 6](../../../GirlSavior/Saved/Step62Evidence/Final-Menu-Batch/Results.json) · [Branch and upgrade 4](../../../GirlSavior/Saved/Step62Evidence/Final-Variants-Batch/Results.json). They cover faults before and after deposit, acknowledgement, active restore, refused write, lost readback, defeat priority, story resume, New Game cancellation and replacement. The 12/5 example is a [results assertion](../../../GirlSavior/Source/GirlSavior/Tests/TerminalResultsViewTests.cpp). These runs do not establish every possible power loss during replacement or every dependency repair.

On Package5 [the spending test](../../../GirlSavior/Saved/Step62Evidence/Spend62/Walk.log) used eight of nine shards, retained 73 health and moved the pistol to slot 2. The second visit checked the claimed cache and [walked into the prior room](../../../GirlSavior/Saved/Step62Evidence/Spend62/Captures/04PriorRoom.png). [Two suspensions](../../../GirlSavior/Saved/Step62Evidence/MixedHunt/Walk.log) survived [defeat on a third door](../../../GirlSavior/Saved/Step62Evidence/MixedDeath/Walk.log) and [report acknowledgement](../../../GirlSavior/Saved/Step62Evidence/MixedAck/Walk.log). They then resumed in reverse order, [Hunt](../../../GirlSavior/Saved/Step62Evidence/MixedReturnHunt/Walk.log) and [Gathering](../../../GirlSavior/Saved/Step62Evidence/MixedReturnGather/Walk.log). [Completed early delivery](../../../GirlSavior/Saved/Step62Evidence/MixedFinish/Walk.log) and [new run](../../../GirlSavior/Saved/Step62Evidence/MixedRepeat/Walk.log) followed. [Locked approach](../../../GirlSavior/Saved/Step62Evidence/Locked62/Walk.log) and [save preparation](../../../GirlSavior/Saved/Step62Evidence/Prepare62/Walk.log) each returned without a dispatch. [50-room spur](../../../GirlSavior/Saved/Step62Evidence/Taught4/Walk.log) survived [two](../../../GirlSavior/Saved/Step62Evidence/Branch62/Walk.log) [separate restores](../../../GirlSavior/Saved/Step62Evidence/Branch62Again/Walk.log).

## Final window and soak verification

The final implementation temporarily raises the queue limit to at most 256 tile jobs, within the configured maximum, while updating the persistent volume. It restores the effective UE 5.9 worker limit after the registered mesh has drained. The original 10-second readiness deadline is unchanged. With the same forced edge and dash, [PIE](../../../GirlSavior/Saved/Step62Evidence/QA62WindowPIE/Walk.log) drained 16,582 pending jobs in 1.565 seconds and [packaged Main Menu](../../../GirlSavior/Saved/Step62Evidence/QA62Window/Walk.log) drained 15,625 in 1.200 seconds. [The next process](../../../GirlSavior/Saved/Step62Evidence/QA62WindowBack/Walk.log) retained the same 15-room Hunt, accepted a controlled defeat of the target and [reported 31 XP and 4 cores](../../../GirlSavior/Saved/Step62Evidence/QA62WindowBack/Captures/06Result.png).

[Package5 repeated all 20 roster cases](../../../GirlSavior/Saved/Step62Evidence/Release-Roster.json) with the same counts, path endpoints and seeds. The final package also repeated [early deposit](../../../GirlSavior/Saved/Step62Evidence/Primer62/Walk.log), [reverse re-entry and final delivery](../../../GirlSavior/Saved/Step62Evidence/Return62/Walk.log), [rejected fit](../../../GirlSavior/Saved/Step62Evidence/Fit62/Walk.log) and [gallery victory](../../../GirlSavior/Saved/Step62Evidence/Gallery62/Walk.log) with [one-claim re-entry](../../../GirlSavior/Saved/Step62Evidence/Gallery62Back/Walk.log). The 47 restart cases and cold gallery claim remain recorded against Package4. The window change affects navigation under an outlying projection. Rechecked the affected navigation, Hunt, roster and soak gates on Package5.

[Package4 rendered soak](../../../GirlSavior/Saved/Step62Evidence/WinSoak/PostGC.csv) and [Package5 rendered soak](../../../GirlSavior/Saved/Step62Evidence/ReleaseSoak/Walk.log) each ran in one Win64 process. D3D12, 960 × 540 offscreen, fixed 30 Hz simulation without an FPS cap, isolated profile. Two warmup visits opened dormant replays at both weapon sites. Each of 25 groups then made a reversal, a 1/2 deposit, a re-entry with an empty second hand-in, a final delivery and one alternating mixed-site visit. Counting the two deposit visits as a single cycle gives 100 complete cycles and 127 actual Camp returns including warmup. No map travel or pawn replacement in the measured loop. Five window updates in the last run drained in 0.370–0.737 seconds.

[Post-collection samples](../../../GirlSavior/Saved/Step62Evidence/ReleaseSoak/PostGC.csv) taken every 10 cycles retained 160 actors, 48 persistent actors, one stream, two levels, seven entrances, six interaction IDs, five action mappings and seven active timers. Actor-owned latent actions remained at zero and the maximum anchor displacement relative to the mounted Camp stayed below 0.1 cm. This test counts actor-owned components and callbacks only. The navigation mesh had 32–45 populated tiles. UObject totals were 41,583–41,661 after collection. VRAM rose from 1.63 GiB to 2.19 GiB, with most of the increase between cycles 50 and 60 in both builds. Private memory rose from 3.05 GiB to 3.89 GiB, peaking at 4.03 GiB. Live object and timer counts do not explain this allocation change. Further memory attribution is open in [GS-043](../../OpenItems/GS-043-GraphicsPerformanceBudget.md).

[Separate native 1440p timing](../../../GirlSavior/Saved/Step62Evidence/ClockCheck.json) on the same RTX 5080 used a bidirectional dash control and the new, interim, resumed and final Hunt crossings. All four were ready before the control deadline. Maximum frame intervals were 21.68, 42.46, 36.16 and 44.11 ms respectively. The 33.33 ms frame ceiling is still exceeded. This is a targeted repeat on the available workstation. The fixed-step soak does not measure real-time performance. The four reference machines, the cause of the earlier DX12 timeout, cross-environment save portability and long-term memory behavior remain open.

## Reproduction and player review

Run PowerShell from the project root using UE 5.9 Release, VS toolchain 14.50.35739 and SDK 10.0.26100.0. Use a fresh output and label on every run. Exact input arrays and module fingerprints are also stored in each Launch.json. The production cook uses the same script with `-Configuration Shipping -Phase Cook` and a separate output directory.

```powershell
$base = "$pwd/GirlSavior/Saved/Seamless62"
$evidence = "$pwd/GirlSavior/Saved/Step62Evidence"
& ./GirlSavior/Build/PackageGirlSaviorWin64.ps1 -Configuration Development -Phase Full -OutputRoot "$base/Package5"
$exe = "$base/Package5/Win64Development/Archive/GirlSavior/Binaries/Win64/GirlSavior.exe"
& ./GirlSavior/Tests/RunIntegratedRoster62.ps1 -Prefix Release -PackagedExe $exe
& ./GirlSavior/Tests/RunPassage61.ps1 -Step62 -PackagedExe $exe -Case VaultReplay -Label ReleaseSoak -SoakGroups 25 -FixedStep -DX12 -Resolution 960x540
python -B GirlSavior/Tests/CheckPassageSoak62.py "$evidence/ReleaseSoak/Walk.log" --csv "$evidence/ReleaseSoak/PostGC.csv"
& ./GirlSavior/Tests/RunPassage61.ps1 -Step62 -PackagedExe $exe -Case Hunt -Label QA62Window -FromMenu -Capture -Edge -Fast
python -B Docs/Technical/SeamlessExpeditions/Inventory/VerifyReleaseLedger.py "$evidence/Full5/index.json" "$evidence/FinalLedger.csv"
```

Before acceptance, the Package5 review launchers in `GirlSavior/Saved/Seamless62` started the ordinary MainMenu at 1280 × 720, DX11, Russian locale, without map or automation overrides. PlaySeamless starts fresh. TwoRuns uses a verified copy of MixedAck after the loss on a third door. ResumeSpur uses a copy of the active 50-room Taught4 branch fixture. The prepared profiles contain isolated prerequisite grants.

The primary handled integration, packaging and evidence checks. Bounded workers prepared the world, restart, gallery and ledger tools and traced Hunt. The architect checked the displaced bounds and the reviewer identified missing assertion and measurement coverage. Unreal QA owned assigned PIE and Win64 sessions. The primary verified the relevant logs, hashes and captures. Work ran from 12:01 to 12:57 Moscow including failed and superseded attempts. Usage totals were unavailable.

## Player acceptance

On 17 December 2026 the player confirmed correct operation after manual play and accepted Step 62. This completes the seamless expeditions block. Step 63 retains its earlier acceptance. Performance and cross-environment diagnostics remain open independently.

[Verified cleanup](../../../GirlSavior/Saved/Step62Evidence/Retired62.json) removed the isolated Seamless62 tree, including package attempts 1–5, Shipping cook, launchers and review profiles. The 40,501 files included 508 saves and occupied 17,894,351,533 bytes. Test evidence remains in Step62Evidence.
