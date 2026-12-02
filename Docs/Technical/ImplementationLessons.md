# Lessons from the GirlSavior technical debt follow-up

These tips come from the 1 December 2026 follow-up implemented by Astra and reviewed by Sol. Use the sections that match the change. The implementation and storage guides describe the current project contracts. [Implementation rules](ImplementationRules.md) · [Campaign storage](SaveSystem/Storage.md)

## Moving work out of active play

The first rescue save in a loaded v4 campaign decoded the companion bank again and compacted 2,334 old reports on the game thread. With identical bank bytes and the same injected byte store, the active save went from 285.07 ms to 9.61 ms. Opening the campaign in Camp still took about 333 ms.

- Trace the first mutation against an old, large save as well as a fresh profile. Measure campaign opening, the first live write and later writes separately. Split raw I/O from decoding, hashing and validation when a total obscures the cause.
- Prepare expensive legacy conversion in private at a safe boundary. Keep the existing read view and bank generation authoritative until a verified commit publishes the candidate.
- Use identical input bytes for before-and-after timing and count the expensive operations. Label which measurements use an injected store and which use real files.

## Planning for history growth and disk cost

In v5, compact retry records still accumulated inside the 16 MiB campaign bank. The first v6 design moved them outside the bank and created 682 files while migrating a near-limit fixture. The real Win64 transfer took about 2.98 seconds. Larger bounded migration pages reduced that to 22 files and about 112 ms. Normal writes still use smaller batches. Cold loading must verify the referenced history as it grows.

- For a growing collection, identify what the game must still remember after the visible report expires. In campaign history, an old run needs its ID, request kind and canonical input digest to distinguish an exact retry from conflicting input. Keep complete receipts when a game rule still relies on them.
- Estimate maximum record count, bytes and storage operations separately. Exercise a data set near the current limit and then grow it beyond that limit. Measure migration, a normal write and cold reopen through the actual backend when physical I/O cost matters.
- Record where the remaining cost lands. A one-time migration, a synchronous Camp load and an active gameplay write have different timing requirements.

## Preserving the commit boundary during failures

Review caught two retry hazards. Page staging could fail before the code marked the attempt, letting an exact retry skip fresh bank checks. A newer bank could also regain valid history after recovery of the older bank, even though its own bytes stayed the same.

- Write down what becomes visible at each step. For a bank with separate history pages, verify the referenced copies before publishing the inactive bank. Keep the previous good bank and its required history readable until the candidate is verified.
- Once staging can touch storage, recheck both banks under the same lease before retrying. Re-evaluate a previously damaged or unavailable candidate if its validity depends on files that can reappear. Matching bank bytes prove only that those bytes are the same.
- Inject faults at the page write, page read-back, bank write and bank read-back boundaries. Verify the visible generation, rewards and exact replay after restart. Cover recovery after a page returns and keep history during reset whenever a bank survives.

## Moving C++ ownership while preserving saved assets

The audit found cycles between feature groups. The resolved file-level `#include` graph was already acyclic. The expedition session reached into the Camp draft, and saved receipts pulled in runtime loot and enemy types through an aggregate header. Four direct group dependencies were removed.

- Trace each group edge to a concrete include and the value or action it actually needs. Keep immutable shared values in a narrow header. Keep live guards, callbacks and transitions with the subsystem that already owns them.
- In a C++ move, check every caller, including Development probes. Preserve reflected class, struct and property identities used by Blueprints and saves. Exercise existing authored assets and the normal launch path, including the order of its guards.
- After adding a Blueprint default used by actors in saved maps, reopen each affected map and read the actual actor instance. A stale serialized `None` on a placed actor can override its Blueprint default. Check the instance in the authored-map test and the resolved class in the packaged route when a native fallback could hide the missing binding. [10D evidence](ExpeditionUpgrades/Acceptance.md#10d-execution-record--2026-12-02)
- When a runtime component moves to a gameplay binding, pair its creation with the existing unbind path. Trace failures that can occur after the binding is published. Inject one of those failures in Automation and assert that the component is gone when setup returns.
- When a compile error appears after moving or adding a source file, inspect the actual compile unit. A new unity grouping exposed an existing `MaterialId` shadowing collision. Fix the specific naming or include problem. The build log shows which units compiled. A run with `-DisableUnity` still logged grouped units in this project during the follow-up.

## Choosing fixtures and reading test results

An Editor-generated synthetic v4 save failed `FText` field deserialization in the baseline packaged game. Genuine v4 and v5 Win64 saves migrated to v6 successfully. The rendered W4 loadout check also needed the current test prerequisites for its weapons, route and unlocked support heroines. A missing roster first appeared as a cancel-and-focus failure.

- Record the build and execution mode that produced a legacy save. Use genuine older packaged data for packaged migration, and use large synthetic data in the environment where it was produced for boundary and fault tests. Compare the original bank bytes, generation change and the result of a repeat in a fresh process.
- Before changing a UI or gameplay rule in response to a failed test, check what the scenario assumes about the save, unlocks, map and input mode. Reproduce through the normal entry point with an isolated profile. Set prerequisites using existing fixture mechanisms so production gates retain their behavior.
- When directly ticking a viewport-free Automation world to verify gameplay timers, use a controller that does not poll the gameplay viewport. For possession checks that require the authored controller, install its local input subsystem and exercise the binding directly. Use rendered PIE for gameplay that also needs viewport ticks.
- Register test enemies with valid authored vitals. Enemy definitions require zero initial barrier, so install a barrier through the damage receiver after registration. In a world that skips actor initialization, explicitly activate the projectile's movement component before measuring travel. Verify the registration and first movement sample before using damage or expiry as evidence.
- When a probe must observe elapsed wall time while the world is paused, schedule the observation on the engine ticker. The world skips post-actor tick callbacks during pause. Assert that the production timer stays fixed across the pause and resumes with the same remaining time.
- Match the result to the claim. Use the build log to verify compile units, Automation results to verify completed tests, and packaged run markers and exit codes to verify packaged scenarios. Compare warning-bearing cases with the baseline and report any relevant check that remains open.
- Put opt-in Win64 Development probes under the feature's runtime sources and guard them with the Development build flag. UBT excludes the module-root `Tests` directory from the Game target under the project's V8 build settings. Check the Game build's compile unit and the probe's first runtime marker before running the full packaged matrix. [10D evidence](ExpeditionUpgrades/Acceptance.md#10d-execution-record--2026-12-02)
- Gate each scripted combat comparison on a valid start and ordinary input reaching the measured action. Retain setup failures as evidence. Trace the pawn position, room, protection and input when the start stalls. For mixed-support 9D this identified the protected pocket's only exit and excluded a portal replay that had activated the objective with zero weapon shots. [9D fixture evidence](MixedCombatSupport/Acceptance.md#9d-execution-record--2026-12-01)
- When a traversal fixture suppresses attacks and a scripted walk stalls, log the physical blocker, accepted input, velocity and gate state. A live enemy can pin the pawn even with the gate open. Scope any controlled clearance to the opt-in fixture and still verify physical traversal and settlement. [10D evidence](ExpeditionUpgrades/Acceptance.md#10d-execution-record--2026-12-02)

## Follow-up evidence

The local record is `Reports/Project/Report_Project_2026_12_01_15_47_TechnicalDebt.md`. Its supporting run directories under `GirlSavior/Saved/TechnicalRefactor/` include `DebtStep1PinnedRed`, `DebtStep1PinnedGreen`, `DebtStep2DiskBatched`, `DebtStep3Final` and `DebtVerifiedPackage`. These project-local artifacts record the benchmark inputs, fault checks, authored asset checks and packaged restart results.
