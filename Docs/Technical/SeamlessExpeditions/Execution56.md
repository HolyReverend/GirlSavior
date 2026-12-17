# Step 56 · Camp and the Gathering passage

[Contract](Step56.md) · [Storage evidence](Execution55.md) · [World](World.md#step-56)

Started 16 December 2026 at 19:28 Moscow on f44394e4303693014550d2ad4b83008e38a4b812 with uncommitted Steps 54–55 and unrelated work preserved. The user paired player acceptance of Steps 55 and 56. Keep both review packages until that decision.

The primary owns integration, world and session, controllers, authoring, builds and evidence. The visual specialist owns passage geometry and presentation, the UI specialist the Table widget, bounded workers preparation storage and the walk probe. Verify independently with the Editor suite, rendered PIE and isolated Win64 Development. Keep the persistent map outside main menu travel. Only Development and Editor may supply the inert room.

| Area | State |
| --- | --- |
| Source Camp and dependencies | Inspected CampPrototype. The original floor extends 1100 cm each side on X and 800 cm on Y. Preserve the Table and site links. |
| Session, scope and recovery | Verified provisional tickets, duplicate rejection, Camp detach and retry, expired reply, cancellation and repeated trips. |
| Saved packages and physical route | Verified the saved straight route and a separate quarter-turn floor and collision test. |
| Tests, rendered and cooked walks | See below. |
| Joint player acceptance | Accepted on 16 December 2026. Temporary builds removed. |

## Delivered route

- The [authoring script](../../../GirlSavior/Tests/AuthorSeamlessWorld.py) clones CampPrototype and keeps its Camp asset, site, Table, camera bounds, fire, workshop, construction and story actors. Only the persistent map owns a playable start and mode. [Disk reopen](../../../GirlSavior/Saved/Step56Evidence/Reopen.log) checked the original links and geometry. [Daylight](../../../GirlSavior/Saved/Step56Evidence/Daylight.log) restored the missing Camp lights to the persistent owner. [Defaults](../../../GirlSavior/Saved/Step56Evidence/Defaults.log) checked all six art indices separately from placed instance values.
- The [world owner](../../../GirlSavior/Source/GirlSavior/Expeditions/GirlSaviorExpeditionTransitionSubsystem.cpp) mounts Camp before the first spawn. All later requests are asynchronous. The resident route runs along +X at Y 245 cm. Door planes are at X 1100, 3500, 5900 and 7100 cm. Each 2400 × 800 cm gallery has a clear central lane. The 1200 × 1200 cm gateway has two interlocked doors. The gateway stays supported while the remote destination changes. There is no map travel between the three areas.
- One controller switches between the effective Camp and gameplay contexts. Walking through the passage allows dash, blocks damage and fire and hides the Camp cursor. The inert arrival never installs combat input. Existing pause, preparation and prompt widgets are reused. The Camp sun fades through gallery A as the pawn's persistent light reaches the base expedition Torch setting. No encounter, combat mix or generated expedition is started.
- The [session](../../../GirlSavior/Source/GirlSavior/Expeditions/Passages/GirlSaviorPassageSession.h) binds the world, transition, campaign, generation, door, mission, region, mode, provisional RunId and visit 1. The Table writes ordered support IDs and an optional Gathering ring preference through the verified campaign banks. Equipment retains its own confirmation. A changed card cannot override the physical Gathering binding. Existing E1 saves default to empty preparation.
- Admission uses the interpolated lateral position at the plane. Checking it only after the trailing edge cleared allowed a diagonal exit near a jamb to miss the request. The [regression](../../../GirlSavior/Source/GirlSavior/Tests/SeamlessWorldTests.cpp) distinguishes lane admission from clearance. A reversal of more than 85 cm from the furthest outbound point cancels the pending destination. The inbound lock remains until the capsule leaves the approach volume. The closed midpoint guards Camp exchange. A missing destination leaves a walk-back prompt. An unready Camp handle times out and is replaced behind the locked midpoint.
- For Step 57 replace the Development-only destination in `UpdateDestination`, reuse the ticket and gate guards, and commit only at verified entry. Keep generation and content revalidation at every completion. The current mock does not start a run, write a checkpoint, pay a reward or append departure history. Additional missions, generated routes, resume, real combat and main-menu integration remain with later steps.

## Evidence and reproduction

UE 5.9.0 CL 61469031, Win64 Development. The Editor module SHA-256 is `66B551F1C59C60B6F748763B3EF778A7EDADE8D6ED1BED78523BA050C3B30A90`. The archived game binary SHA-256 is `57651A058B82776D7B4AB30FFCE1E3F3789BA87F178CBFFF1DB234883360412B`.

1. Build GirlSaviorEditor Win64 Development. Run the [authoring script](../../../GirlSavior/Tests/AuthorSeamlessWorld.py) through the Editor Python commandlet and reopen with a fresh process. Original map fixtures stay intact. The persistent map and Camp are in the standard cook list. Only the test destination needs DevelopmentCook.
2. Run `Automation RunTests GirlSavior.` with an isolated UserDir. [Full1](../../../GirlSavior/Saved/Step56Evidence/Full1/index.json) contains 297 successes including 20 with warnings. [CompareAutomation.py](Inventory/CompareAutomation.py) with `--world` matched all expected leaves with no duplicates, omissions or unfinished tests. [Focus1](../../../GirlSavior/Saved/Step56Evidence/Focus1/index.json) passed all five new tests without warnings. The quarter-turn case verifies rotated attachment, floor samples, blocked sweep, navigation modifier, targeting and projectile channels. The rendered route is straight.
3. Build with `GirlSavior/Build/PackageGirlSaviorWin64.ps1 -OutputRoot GirlSavior/Saved/Seamless56/Package1 -Configuration Development`. [Cook and archive log](../../../GirlSavior/Saved/Step56Evidence/Package1.log). On repeat use a fresh output directory and fresh walk labels. Run [RunSeamlessWorld.ps1](../../../GirlSavior/Tests/RunSeamlessWorld.ps1) with `-Label <name>` and optionally `-Prepared` or `-Faults`. For packaged play add `-PackagedExe <output>/Win64Development/Archive/GirlSavior/Binaries/Win64/GirlSavior.exe`. Each runner writes its actual arguments, hash, log and captures. Use [CheckSeamlessWorld.py](../../../GirlSavior/Tests/CheckSeamlessWorld.py) with the labels for an independent trace check.
4. [Step 55 on the new binary](../../../GirlSavior/Saved/Step55Evidence/Joint56/Verdict.json) passed all seven independent processes, including reading the preserved E1 handoff, replacement, recovery after lost acknowledgement and 7 real / 64 synthetic doors. No repeat reset or primary profile access was requested.

[Fault1](../../../GirlSavior/Saved/Step56Evidence/Fault1/Walk.log) injected a destination failure, an expired response, delayed midpoint opening and a Camp visibility timeout. In this run the hero stopped at the closed door, the remount retried and all three trips returned. [Closed midpoint](../../../GirlSavior/Saved/Step56Evidence/Fault1/Captures/13Gate.png). The first exploratory Editor run had timed out because the shared Camp pawn lacked the combat pawn's Torch reference. The mode now owns that asset explicitly. Repeated embedded engine startup diagnostics precede PIE in the logs. The scenario verdicts below require gameplay markers and a normal process exit.

## Rendered checks

| Test | Trips | Samples | Maximum change in sampled camera offset | Minimum closing clearance |
| --- | ---: | ---: | ---: | ---: |
| [PIE default](../../../GirlSavior/Saved/Step56Evidence/QA56PIEWalk/Checks.json) | 3 | 276 | 97.19 cm | 37.2 cm |
| [PIE prepared](../../../GirlSavior/Saved/Step56Evidence/QA56PIEPrep/Checks.json) | 1 | 169 | 97.51 cm | 39.8 cm |
| [Win64 default](../../../GirlSavior/Saved/Step56Evidence/QA56WinWalk/Checks.json) | 3 | 278 | 98.70 cm | 36.7 cm |
| [Win64 prepared](../../../GirlSavior/Saved/Step56Evidence/QA56WinPrep/Checks.json) | 1 | 170 | 83.61 cm | 39.6 cm |
| [PIE injected failures](../../../GirlSavior/Saved/Step56Evidence/Fault1/Checks.json) | 3 | 281 | 86.61 cm | 40.7 cm |
| [Win64 2560 × 1080 injected failures](../../../GirlSavior/Saved/Step56Evidence/Wide1/Checks.json) | 3 | 282 | 155.34 cm | 36.6 cm |
| [Win64 1920 × 1080 prepared](../../../GirlSavior/Saved/Step56Evidence/HD1/Checks.json) | 1 | 169 | 125.26 cm | 38.8 cm |

Clearance measures distance from the capsule edge to the plane. The closing guard reserves 32 cm for the panel plus 2 cm of slack. The camera metric compares offsets from the starting offset during acceleration, dash and reversal. It is not a frame-time budget. The driver checks pawn position and floor every tick and records positions at approximately 5 Hz. Each run retained the same controller, pawn, view target, camera and world. Each return ended with exactly one streamed level. The two interlocked gateway leaves were never open at once.

QA opened the Table with E and exercised the controller's actual preparation actions. The pistol moved to slot 2. That profile stayed at generation 1 throughout travel. An untouched starter stayed at generation 0 across three attempts. A fresh Shift produced a dash, held inputs did not re-trigger on admission, and Escape transferred focus to pause. PIE captured 640 × 360 despite the requested viewport. One concurrent headless Editor occupied the optional MCP listener port during PIE. Neither run depended on that listener. The packaged reference captures are [Camp](../../../GirlSavior/Saved/Step56Evidence/QA56WinWalk/Captures/01Camp.png), [Table](../../../GirlSavior/Saved/Step56Evidence/QA56WinPrep/Captures/02Table.png), [Gathering](../../../GirlSavior/Saved/Step56Evidence/QA56WinWalk/Captures/03Entrance.png), [gateway](../../../GirlSavior/Saved/Step56Evidence/QA56WinWalk/Captures/05GatewayOut.png) and [return](../../../GirlSavior/Saved/Step56Evidence/QA56WinWalk/Captures/08Returned.png). A small highlight remains above the foreground gate pocket.

Additional Win64 runs used `-Resolution 2560x1080 -Faults` and `-Resolution 1920x1080 -Prepared`. Verified PNG dimensions directly. [Ultrawide closed gate](../../../GirlSavior/Saved/Step56Evidence/Wide1/Captures/13Gate.png) · [1080p Table](../../../GirlSavior/Saved/Step56Evidence/HD1/Captures/02Table.png). The visual specialist confirmed that the lower sign, ore cart and passage remained readable after adjusting the Torch ramp.

## Joint player review

The review used PlayCampPassage.cmd, now retired. Its fixed disposable GUID and ManualCamp UserDir preserve the selected slots between launches. Walk up-left from the fire to the cart. Try turning back in each section and walking the entire route. Return to the Camp side beyond the approach to rearm the entrance. At the Table test a changed loadout, save preparation, close the panel, revisit the doorway and restart the launcher to verify the slot. The gameplay probe injects movement and can restore viewport focus. Native key remapping, physical mouse navigation, audio balance and the player's judgement of camera motion and sign readability remain manual. The user subsequently reported completing the manual check and authorized removing both builds.

Joint acceptance authorized [cleanup](../ImplementationRules.md#test-build-cleanup-after-roadmap-acceptance) to the Step 55 locations listed in [Execution55](Execution55.md#reproduction), the additional Seamless55/Joint56 profiles, and the step-specific payloads and profiles under Seamless56. Keep the two evidence directories, E1 compatibility handoff and reusable scripts.

Joint acceptance completed 16 December 2026. Removed 12,295 temporary files (14,661,368,699 bytes) under Seamless55, Seamless56 and Seamless54/ResetQA/Step55Schema21. Verified all three paths absent and retained Step55Evidence, Step56Evidence and the original E1 handoff. [Cleanup record](../../../GirlSavior/Saved/Step56Evidence/JointCleanup.json).
